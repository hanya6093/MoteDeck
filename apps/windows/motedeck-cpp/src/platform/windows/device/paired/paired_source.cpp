#include "platform/windows/device/paired/ble_api.h"
#include "platform/windows/device/paired/paired_work_p.h"

#include <winrt/base.h>

#include <algorithm>
#include <limits>
#include <map>
#include <new>
#include <thread>
#include <tuple>

namespace motedeck::device::paired_detail {
namespace {

constexpr auto pollInterval = std::chrono::milliseconds(25);
constexpr std::size_t rowLimit = 4096;
constexpr std::size_t fieldLimit = 32768;
constexpr std::size_t endpointLimit = 4 * 1024 * 1024;
static_assert(endpointLimit <= (std::numeric_limits<std::size_t>::max)() / sizeof(wchar_t));
static_assert(fieldLimit <= (std::numeric_limits<std::size_t>::max)() / sizeof(char16_t));

std::optional<SystemError> failureCode(std::uint32_t code) noexcept
{
    return (code & 0x80000000U) ? std::optional<SystemError>{{ErrorDomain::HResult, code}} : std::nullopt;
}

Failure sdkFailure(Step step, std::uint32_t code) noexcept
{
    const auto system = failureCode(code);
    if (!system) {
        return {step, Reason::Malformed};
    }
    return {step, code == 0x80070005U ? Reason::Access : Reason::System, system};
}

template<class Work>
auto withFailure(const Step& step, Work&& work) noexcept -> decltype(work())
{
    try {
        return work();
    } catch (const Failure& failure) {
        return failure;
    } catch (const SdkError& error) {
        return sdkFailure(step, error.code);
    } catch (const winrt::hresult_error& error) {
        return sdkFailure(step, static_cast<std::uint32_t>(error.code().value));
    } catch (const std::bad_alloc&) {
        return Failure{step, Reason::Capacity};
    } catch (...) {
        return Failure{step, Reason::Unexpected};
    }
}

void checkInterruption(const QueryControl& control)
{
    if (const auto stopped = control.interruption()) {
        throw *stopped;
    }
}

class OperationLifetime {
public:
    OperationLifetime(std::unique_ptr<BleOperation> operation, const QueryControl& control) noexcept
        : m_operation(std::move(operation)), m_control(control)
    {
    }

    ~OperationLifetime()
    {
        if (m_operation && !m_terminal) {
            cancel();
            m_control.reportCleanupFailure();
        }
        finish();
    }

    using StatusResult = std::variant<AsyncStatus, Failure>;

    StatusResult waitUntilTerminal(BleApi& api) noexcept
    {
        for (;;) {
            const auto result = withFailure(Step::EnumeratePaired, [this] { return readStatus(); });
            if (const auto* failure = std::get_if<Failure>(&result)) {
                m_control.reportCleanupFailure(failure->system);
                cancel();
                m_operation.reset();
                return *failure;
            }
            const auto status = std::get<AsyncStatus>(result);
            if (status != AsyncStatus::Started) {
                m_terminal = true;
                return status;
            }
            if (!m_cancelAttempted && !m_control.interruption()) {
                api.wait(m_control, pollInterval, false);
            }
            if (m_control.interruption()) {
                cancel();
            }
            if (m_cancelAttempted) {
                api.wait(m_control, pollInterval, true);
            }
        }
    }

    BleOperation& operation() noexcept { return *m_operation; }

    std::optional<Failure> finish() noexcept
    {
        std::optional<Failure> failed;
        if (m_operation && m_terminal) {
            const auto result = withFailure(Step::Cleanup, [this]() -> std::optional<Failure> {
                m_operation->close();
                return std::nullopt;
            });
            if (result) {
                m_control.reportCleanupFailure(result->system);
                failed = Failure{Step::Cleanup, Reason::CleanupFailed, result->system};
            }
        }
        m_operation.reset();
        return failed;
    }

private:
    StatusResult readStatus()
    {
        const auto status = m_operation->status();
        switch (status) {
        case AsyncStatus::Started:
        case AsyncStatus::Completed:
        case AsyncStatus::Error:
        case AsyncStatus::Canceled:
            return status;
        default:
            return Failure{Step::EnumeratePaired, Reason::Malformed};
        }
    }

    void cancel() noexcept
    {
        if (m_cancelAttempted) {
            return;
        }
        m_cancelAttempted = true;
        const auto result = withFailure(Step::Cleanup, [this]() -> std::optional<Failure> {
            m_operation->cancel();
            return std::nullopt;
        });
        if (result) {
            m_control.reportCleanupFailure(result->system);
        }
    }

    std::unique_ptr<BleOperation> m_operation;
    const QueryControl& m_control;
    bool m_terminal = false;
    bool m_cancelAttempted = false;
};

struct ContainerText {
    std::array<char, 38> data{};
    std::size_t size = 0;

    std::string_view view() const noexcept { return {data.data(), size}; }

    void append(char character) noexcept { data[size++] = character; }

    void appendHex(std::uint32_t value, unsigned digits) noexcept
    {
        constexpr auto hex = "0123456789abcdef";
        for (unsigned index = digits; index > 0; --index) {
            append(hex[(value >> ((index - 1) * 4)) & 15]);
        }
    }
};

ContainerText formatGuid(const GuidFields& guid) noexcept
{
    ContainerText text;
    text.appendHex(guid.data1, 8);
    text.append('-');
    text.appendHex(guid.data2, 4);
    text.append('-');
    text.appendHex(guid.data3, 4);
    text.append('-');
    for (std::size_t index = 0; index < guid.data4.size(); ++index) {
        if (index == 2) {
            text.append('-');
        }
        text.appendHex(guid.data4[index], 2);
    }
    return text;
}

ContainerText copyUuid(TextView text) noexcept
{
    if (text.size != 32 && text.size != 34 && text.size != 36 && text.size != 38) {
        return {};
    }
    if (!text.data) {
        return {};
    }
    ContainerText result;
    for (const auto character : std::wstring_view(text.data, text.size)) {
        if (character == 0 || character > 127) {
            return {};
        }
        result.append(static_cast<char>(character));
    }
    return result;
}

ContainerText checkedContainer(ContainerText text)
{
    if (text.size != 0) {
        const auto parsed = config::entityKeyFromContainer(text.view());
        if (const auto* issue = std::get_if<config::Issue>(&parsed)) {
            if (issue->reason == config::Reason::Capacity) {
                throw Failure{Step::Match, Reason::Capacity};
            }
            text.size = 0;
        }
    }
    return text;
}

ContainerText readContainer(BleItem& item, const QueryControl& control)
{
    const auto property = item.property(containerName);
    checkInterruption(control);
    if (!property) {
        return {};
    }
    const auto type = property->type();
    checkInterruption(control);
    if (type == PropertyType::Guid) {
        const auto guid = property->guid();
        checkInterruption(control);
        return checkedContainer(formatGuid(guid));
    }
    if (type == PropertyType::Text) {
        const auto text = property->text();
        checkInterruption(control);
        return checkedContainer(copyUuid(text));
    }
    return {};
}

Link readLink(BleItem& item, const QueryControl& control)
{
    const auto property = item.property(connectedName);
    checkInterruption(control);
    if (!property) {
        return Link::Unknown;
    }
    const auto type = property->type();
    checkInterruption(control);
    if (type != PropertyType::Boolean) {
        return Link::Unknown;
    }
    const auto connected = property->boolean();
    checkInterruption(control);
    return connected ? Link::Connected : Link::Disconnected;
}

std::wstring_view boundedField(TextView text)
{
    if (text.size > fieldLimit) {
        throw Failure{Step::ReadPaired, Reason::Capacity};
    }
    if (text.size == 0) {
        return {};
    }
    if (!text.data) {
        throw Failure{Step::ReadPaired, Reason::Malformed};
    }
    return {text.data, text.size};
}

NameClassification projectName(TextView text)
{
    const auto name = boundedField(text);
    if (name.empty()) {
        return classifyName({});
    }
    // wchar_t and char16_t are distinct types even when both hold UTF-16 code units.
    return classifyName(std::u16string(name.begin(), name.end()));
}

bool isBle(std::wstring_view id) noexcept
{
    constexpr std::wstring_view prefix = L"bluetoothle#";
    if (id.size() < prefix.size()) {
        return false;
    }
    for (std::size_t index = 0; index < prefix.size(); ++index) {
        auto character = id[index];
        if (character >= L'A' && character <= L'Z') {
            character += L'a' - L'A';
        }
        if (character != prefix[index]) {
            return false;
        }
    }
    return true;
}

class EndpointIndex {
public:
    std::uint32_t group(std::wstring_view id)
    {
        if (id.empty() || id.find(L'\0') != std::wstring_view::npos) {
            return 0;
        }
        const auto found = m_groups.find(id);
        if (found != m_groups.end()) {
            return found->second;
        }
        if (id.size() > endpointLimit - m_units) {
            throw Failure{Step::ReadPaired, Reason::Capacity};
        }
        const auto group = static_cast<std::uint32_t>(m_groups.size() + 1);
        m_groups.emplace(std::piecewise_construct, std::forward_as_tuple(id), std::forward_as_tuple(group));
        m_units += id.size();
        return group;
    }

private:
    std::map<std::wstring, std::uint32_t, std::less<>> m_groups;
    std::size_t m_units = 0;
};

void appendRow(PairedBatch& batch, BleItem& item, EndpointIndex& endpoints, const QueryControl& control)
{
    const auto paired = item.isPaired();
    checkInterruption(control);
    if (!paired) {
        throw Failure{Step::ReadPaired, Reason::Malformed};
    }
    if (!*paired) {
        return;
    }
    const auto container = readContainer(item, control);
    if (container.size == 0) {
        return;
    }
    checkInterruption(control);
    const auto nameText = item.name();
    checkInterruption(control);
    const auto name = projectName(nameText);
    checkInterruption(control);
    const auto idText = item.id();
    checkInterruption(control);
    const auto id = boundedField(idText);
    const auto endpoint = endpoints.group(id);
    const auto ble = endpoint != 0 && isBle(id);
    checkInterruption(control);
    const auto link = readLink(item, control);
    checkInterruption(control);

    auto& row = batch.emplace_back();
    row.paired = true;
    row.container.emplace(container.data.data(), container.size);
    row.name = name;
    row.endpoint = endpoint;
    row.ble = ble;
    row.link = link;
}

PairedRead collectRows(BleResults& results, const QueryControl& control)
{
    const auto count = results.size();
    checkInterruption(control);
    if (count > rowLimit) {
        return Failure{Step::ReadPaired, Reason::Capacity};
    }
    // MSVC's Debug default vector constructor can allocate inside noexcept.
    auto batch = std::make_shared<PairedBatch>(std::size_t{0});
    batch->reserve(count);
    EndpointIndex endpoints;
    for (std::size_t index = 0; index < count; ++index) {
        checkInterruption(control);
        const auto item = results.item(index);
        checkInterruption(control);
        if (!item) {
            return Failure{Step::ReadPaired, Reason::Malformed};
        }
        appendRow(*batch, *item, endpoints, control);
    }
    checkInterruption(control);
    return std::shared_ptr<const PairedBatch>(std::move(batch));
}

PairedRead collectOperation(BleOperation& operation, AsyncStatus status, const QueryControl& control, Step& step)
{
    checkInterruption(control);
    if (status == AsyncStatus::Canceled) {
        return Failure{step, Reason::Interrupted};
    }
    if (status == AsyncStatus::Error) {
        const auto failure = sdkFailure(step, operation.errorCode());
        checkInterruption(control);
        return failure;
    }
    const auto results = operation.results();
    checkInterruption(control);
    if (!results) {
        return Failure{step, Reason::Malformed};
    }
    step = Step::ReadPaired;
    return collectRows(*results, control);
}

class PairedSourceImpl final : public PairedSource {
public:
    explicit PairedSourceImpl(std::unique_ptr<BleApi> api) noexcept : m_api(std::move(api)) {}

    PairedRead read(const QueryControl& control) noexcept override
    {
        Step step = Step::Apartment;
        return withFailure(step, [this, &control, &step] { return readOnce(control, step); });
    }

private:
    PairedRead readOnce(const QueryControl& control, Step& step)
    {
        checkInterruption(control);
        const auto apartment = m_api->openMta();
        checkInterruption(control);
        if (!apartment) {
            return Failure{step, Reason::Malformed};
        }
        step = Step::EnumeratePaired;
        auto selector = apartment->pairingSelector(true);
        checkInterruption(control);
        if (!selector) {
            return Failure{step, Reason::Malformed};
        }
        constexpr PropertyNames properties{containerName, connectedName};
        auto operation = selector->findAll(properties);
        selector.reset();
        if (!operation) {
            checkInterruption(control);
            return Failure{step, Reason::Malformed};
        }

        OperationLifetime lifetime(std::move(operation), control);
        const auto status = lifetime.waitUntilTerminal(*m_api);
        if (const auto* failure = std::get_if<Failure>(&status)) {
            return *failure;
        }
        auto& operationRef = lifetime.operation();
        const auto result = withFailure(step, [&operationRef, &status, &control, &step] {
            return collectOperation(operationRef, std::get<AsyncStatus>(status), control, step);
        });
        const auto closeFailure = lifetime.finish();
        if (closeFailure && std::holds_alternative<std::shared_ptr<const PairedBatch>>(result)) {
            return *closeFailure;
        }
        return result;
    }

    std::unique_ptr<BleApi> m_api;
};

} // namespace

GuidProjection projectGuid(const GuidFields& guid) noexcept
{
    const auto text = formatGuid(guid);
    GuidProjection result{};
    std::copy_n(text.data.begin(), result.text.size(), result.text.begin());
    result.bytes[0] = static_cast<std::uint8_t>(guid.data1 >> 24);
    result.bytes[1] = static_cast<std::uint8_t>(guid.data1 >> 16);
    result.bytes[2] = static_cast<std::uint8_t>(guid.data1 >> 8);
    result.bytes[3] = static_cast<std::uint8_t>(guid.data1);
    result.bytes[4] = static_cast<std::uint8_t>(guid.data2 >> 8);
    result.bytes[5] = static_cast<std::uint8_t>(guid.data2);
    result.bytes[6] = static_cast<std::uint8_t>(guid.data3 >> 8);
    result.bytes[7] = static_cast<std::uint8_t>(guid.data3);
    std::copy(guid.data4.begin(), guid.data4.end(), result.bytes.begin() + 8);
    return result;
}

void BleApi::wait(const QueryControl& control, MonotonicDuration interval, bool draining) noexcept
{
    if (draining) {
        std::this_thread::sleep_for(interval);
    } else {
        control.waitFor(interval);
    }
}

std::shared_ptr<PairedSource> makePairedSource(std::unique_ptr<BleApi> api)
{
    return std::make_shared<PairedSourceImpl>(std::move(api));
}

} // namespace motedeck::device::paired_detail
