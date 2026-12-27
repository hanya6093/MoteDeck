#pragma once

#include "../discovery/fixtures.h"
#include "platform/windows/device/paired/ble_api.h"

namespace motedeck::device::test {

namespace ble = paired_detail;

inline constexpr std::uint32_t denied = 0x80070005U;
inline constexpr std::uint32_t failed = 0x80004005U;
inline constexpr std::uint32_t wrongThread = 0x8001010EU;
inline constexpr auto sdkText = R"(Synthetic SDK exception <B>&"detail")";
inline constexpr auto wideA = L"11111111-1111-4111-8111-111111111111";
inline constexpr auto wideB = L"22222222-2222-4222-8222-222222222222";
inline constexpr ble::GuidFields guidVector{0x00112233, 0x4455, 0x6677,
    {0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff}};

enum class Call {
    Init, Selector, FindAll, ReleaseSelector, Status, Wait, DrainWait, Cancel, ErrorCode,
    Results, Size, Item, Paired, Container, Connected, Type, Guid, Text, Boolean, Name, Id,
    ReleaseProperty, ReleaseItem, ReleaseResults, Close, ReleaseOperation, Uninit, Count
};

struct Property {
    bool present = true;
    ble::PropertyType type = ble::PropertyType::Text;
    std::wstring text = wideA;
    ble::GuidFields guid{};
    bool boolean = true;
    std::optional<std::size_t> declaredSize;
};

struct Row {
    std::optional<bool> paired = true;
    Property container;
    Property connected{true, ble::PropertyType::Boolean, {}, {}, true, {}};
    std::wstring name = L"Chromecast Remote";
    std::wstring id = L"BluetoothLE#synthetic-first";
};

struct MarkedSdkError : ble::SdkError {
    std::string_view errorBody;
};

struct Script {
    void note(Call call) noexcept
    {
        ++counts[static_cast<std::size_t>(call)];
        if (historySize != history.size()) {
            history[historySize++] = call;
        }
    }

    void perform(Call call)
    {
        note(call);
        const auto index = static_cast<std::size_t>(call);
        const auto code = faults[index];
        if (code != 0 && (failureCalls[index] == 0 || calls(call) == failureCalls[index])) {
            throw MarkedSdkError{{code}, sdkText};
        }
    }

    unsigned calls(Call call) const noexcept { return counts[static_cast<std::size_t>(call)]; }
    void error(Call call, std::uint32_t code, unsigned onCall = 0) noexcept
    {
        const auto index = static_cast<std::size_t>(call);
        faults[index] = code;
        failureCalls[index] = onCall;
    }

    bool order(std::initializer_list<Call> sequence) const noexcept
    {
        return sequence.size() == historySize && std::equal(sequence.begin(), sequence.end(), history.begin());
    }

    bool ends(std::initializer_list<Call> sequence) const noexcept
    {
        return sequence.size() <= historySize
            && std::equal(sequence.begin(), sequence.end(), history.begin() + historySize - sequence.size());
    }

    void resetHistory() noexcept
    {
        counts.fill(0);
        historySize = 0;
        statusIndex = 0;
    }

    std::vector<Row> rows{Row{}};
    std::vector<ble::AsyncStatus> statuses{ble::AsyncStatus::Completed};
    std::size_t statusIndex = 0;
    std::uint32_t operationError = 0;
    std::optional<std::size_t> rowCount;
    std::function<void(MonotonicDuration, bool)> onWait;
    std::function<void(const ble::PropertyNames&)> prepareProperties;
    bool selectorPaired = false;
    bool expectedProperties = false;
    bool expectedPropertyLookups = true;
    bool waits25ms = true;

private:
    std::array<Call, 65536> history{};
    std::size_t historySize = 0;
    std::array<unsigned, static_cast<std::size_t>(Call::Count)> counts{};
    std::array<std::uint32_t, static_cast<std::size_t>(Call::Count)> faults{};
    std::array<unsigned, static_cast<std::size_t>(Call::Count)> failureCalls{};
};

class FakeProperty final : public ble::BleProperty {
public:
    FakeProperty(Script& script, const Property& value) noexcept : m_script(script), m_value(value) {}
    ~FakeProperty() override { m_script.note(Call::ReleaseProperty); }

    ble::PropertyType type() override
    {
        m_script.perform(Call::Type);
        return m_value.type;
    }

    ble::GuidFields guid() override
    {
        m_script.perform(Call::Guid);
        return m_value.guid;
    }

    ble::TextView text() override
    {
        m_script.perform(Call::Text);
        if (m_value.declaredSize) {
            return {nullptr, *m_value.declaredSize};
        }
        return {m_value.text.data(), m_value.text.size()};
    }

    bool boolean() override
    {
        m_script.perform(Call::Boolean);
        return m_value.boolean;
    }

private:
    Script& m_script;
    const Property& m_value;
};

class FakeItem final : public ble::BleItem {
public:
    FakeItem(Script& script, const Row& row) noexcept : m_script(script), m_row(row) {}
    ~FakeItem() override { m_script.note(Call::ReleaseItem); }

    std::optional<bool> isPaired() override
    {
        m_script.perform(Call::Paired);
        return m_row.paired;
    }

    std::unique_ptr<ble::BleProperty> property(std::wstring_view name) override
    {
        const bool container = name == L"System.Devices.Aep.ContainerId";
        m_script.expectedPropertyLookups &= container || name == L"System.Devices.Aep.IsConnected";
        m_script.perform(container ? Call::Container : Call::Connected);
        const auto& property = container ? m_row.container : m_row.connected;
        return property.present ? std::make_unique<FakeProperty>(m_script, property) : nullptr;
    }

    ble::TextView name() override
    {
        m_script.perform(Call::Name);
        return {m_row.name.data(), m_row.name.size()};
    }

    ble::TextView id() override
    {
        m_script.perform(Call::Id);
        return {m_row.id.data(), m_row.id.size()};
    }

private:
    Script& m_script;
    const Row& m_row;
};

class FakeResults final : public ble::BleResults {
public:
    explicit FakeResults(Script& script) noexcept : m_script(script) {}
    ~FakeResults() override { m_script.note(Call::ReleaseResults); }

    std::size_t size() override
    {
        m_script.perform(Call::Size);
        return m_script.rowCount.value_or(m_script.rows.size());
    }

    std::unique_ptr<ble::BleItem> item(std::size_t index) override
    {
        m_script.perform(Call::Item);
        return std::make_unique<FakeItem>(m_script, m_script.rows.at(index % m_script.rows.size()));
    }

private:
    Script& m_script;
};

class FakeOperation final : public ble::BleOperation {
public:
    explicit FakeOperation(Script& script) noexcept : m_script(script) {}
    ~FakeOperation() override { m_script.note(Call::ReleaseOperation); }

    ble::AsyncStatus status() override
    {
        m_script.perform(Call::Status);
        const auto index = (std::min)(m_script.statusIndex++, m_script.statuses.size() - 1);
        return m_script.statuses[index];
    }

    std::uint32_t errorCode() override
    {
        m_script.perform(Call::ErrorCode);
        return m_script.operationError;
    }

    std::unique_ptr<ble::BleResults> results() override
    {
        m_script.perform(Call::Results);
        return std::make_unique<FakeResults>(m_script);
    }

    void cancel() override { m_script.perform(Call::Cancel); }
    void close() override { m_script.perform(Call::Close); }

private:
    Script& m_script;
};

class FakeSelector final : public ble::BleSelector {
public:
    explicit FakeSelector(Script& script) noexcept : m_script(script) {}
    ~FakeSelector() override { m_script.note(Call::ReleaseSelector); }

    std::unique_ptr<ble::BleOperation> findAll(const ble::PropertyNames& properties) override
    {
        m_script.expectedProperties = properties == ble::PropertyNames{
            L"System.Devices.Aep.ContainerId", L"System.Devices.Aep.IsConnected"};
        if (m_script.prepareProperties) {
            m_script.prepareProperties(properties);
        }
        m_script.perform(Call::FindAll);
        return std::make_unique<FakeOperation>(m_script);
    }

private:
    Script& m_script;
};

class FakeApartment final : public ble::BleApartment {
public:
    explicit FakeApartment(Script& script) noexcept : m_script(script) {}
    ~FakeApartment() override { m_script.note(Call::Uninit); }

    std::unique_ptr<ble::BleSelector> pairingSelector(bool paired) override
    {
        m_script.selectorPaired = paired;
        m_script.perform(Call::Selector);
        return std::make_unique<FakeSelector>(m_script);
    }

private:
    Script& m_script;
};

class FakeBleApi final : public ble::BleApi {
public:
    explicit FakeBleApi(std::shared_ptr<Script> script) noexcept : m_script(std::move(script)) {}

    std::unique_ptr<ble::BleApartment> openMta() override
    {
        m_script->perform(Call::Init);
        return std::make_unique<FakeApartment>(*m_script);
    }

    void wait(const QueryControl&, MonotonicDuration interval, bool draining) noexcept override
    {
        m_script->note(draining ? Call::DrainWait : Call::Wait);
        m_script->waits25ms &= interval == std::chrono::milliseconds(25);
        if (m_script->onWait) {
            m_script->onWait(interval, draining);
        }
    }

private:
    std::shared_ptr<Script> m_script;
};

inline std::shared_ptr<PairedSource> fakePairedSource(const std::shared_ptr<Script>& script)
{
    return ble::makePairedSource(std::make_unique<FakeBleApi>(script));
}

class RawQuery {
public:
    RawQuery() : RawQuery(std::make_unique<ManualClock>(), std::make_unique<ManualWorker>()) {}

    StartResult start(std::optional<MonotonicTime> deadline = {})
    {
        // The task holds the complete source between acceptance and worker completion.
        return slot.start(profile, nullptr, deadline, [this] { return Read{source}; }, [] {});
    }

    PollResult<PairedBatch> run()
    {
        const auto result = start();
        if (result.failure) {
            return {PollStatus::Failure, {}, result.failure, result.cleanup};
        }
        worker.complete();
        return slot.poll();
    }

    std::shared_ptr<Script> script = std::make_shared<Script>();
    std::shared_ptr<PairedSource> source = fakePairedSource(script);
    ManualClock& clock;
    ManualWorker& worker;
    QuerySlot<PairedBatch> slot;

private:
    struct Read {
        std::shared_ptr<PairedSource> source;
        PairedRead operator()(const QueryControl& control) { return source->read(control); }
    };

    RawQuery(std::unique_ptr<ManualClock> fakeClock, std::unique_ptr<ManualWorker> fakeWorker)
        : clock(*fakeClock), worker(*fakeWorker), slot(std::move(fakeClock), std::move(fakeWorker))
    {
    }
};

inline SystemError hresult(std::uint32_t code) noexcept { return {ErrorDomain::HResult, code}; }

} // namespace motedeck::device::test
