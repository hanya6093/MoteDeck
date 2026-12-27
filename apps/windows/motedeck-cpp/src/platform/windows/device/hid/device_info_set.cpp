#include "platform/windows/device/hid/device_info_set.h"

#include <cfg.h>

#include <cstddef>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

namespace motedeck::device::hid_detail {
namespace {

constexpr DWORD maximumEntries = 4096;
constexpr DWORD maximumBytes = 1048576;
constexpr std::size_t maximumPathUnits = 4194304;
constexpr DWORD pathOffset = offsetof(SP_DEVICE_INTERFACE_DETAIL_DATA_W, DevicePath);

static_assert(sizeof(wchar_t) == 2 && sizeof(GUID) == 16);
static_assert(alignof(SP_DEVICE_INTERFACE_DETAIL_DATA_W) <= alignof(std::max_align_t));
static_assert(maximumPathUnits <= std::numeric_limits<int>::max());

std::optional<SystemError> win32Code(DWORD code) noexcept
{
    if (code == ERROR_SUCCESS) {
        return std::nullopt;
    }
    return SystemError{ErrorDomain::Win32, code};
}

Failure win32Failure(Step step, DWORD code) noexcept
{
    const bool property = step == Step::Container || step == Step::Hardware;
    if (property && code == ERROR_NOT_FOUND) {
        return {step, Reason::Unconfirmed, win32Code(code)};
    }
    return {step, code == ERROR_ACCESS_DENIED ? Reason::Access : Reason::System, win32Code(code)};
}

struct FreeBuffer {
    void operator()(BYTE* bytes) const noexcept { ::operator delete(bytes); }
};

struct DataBuffer {
    std::unique_ptr<BYTE, FreeBuffer> bytes;
    DWORD count;
};

using BufferResult = std::variant<DataBuffer, Failure>;

template<class Read>
BufferResult readBuffer(Read& read, Step step, DWORD minimumBytes, const QueryControl& control) noexcept
{
    try {
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (const auto stopped = control.interruption()) {
                return *stopped;
            }
            DWORD required = 0;
            const auto probe = read(nullptr, 0, required);
            if (const auto stopped = control.interruption()) {
                return *stopped;
            }
            if (probe && *probe != ERROR_INSUFFICIENT_BUFFER) {
                return win32Failure(step, *probe);
            }
            if (required > maximumBytes) {
                return Failure{step, Reason::Capacity};
            }
            if (!probe || required < minimumBytes) {
                return Failure{step, Reason::Malformed};
            }
            const DWORD capacity = required;
            DataBuffer data{std::unique_ptr<BYTE, FreeBuffer>(static_cast<BYTE*>(::operator new(capacity))), 0};
            std::memset(data.bytes.get(), 0xff, capacity);
            if (const auto stopped = control.interruption()) {
                return *stopped;
            }
            required = 0;
            const auto error = read(data.bytes.get(), capacity, required);
            if (const auto stopped = control.interruption()) {
                return *stopped;
            }
            if (error && *error != ERROR_INSUFFICIENT_BUFFER) {
                return win32Failure(step, *error);
            }
            if (required > maximumBytes) {
                return Failure{step, Reason::Capacity};
            }
            if (!error) {
                if (required < minimumBytes || required > capacity) {
                    return Failure{step, Reason::Malformed};
                }
                data.count = required;
                return data;
            }
        }
        return win32Failure(step, ERROR_INSUFFICIENT_BUFFER);
    } catch (const std::bad_alloc&) {
        return Failure{step, Reason::Capacity};
    } catch (...) {
        return Failure{step, Reason::Unexpected};
    }
}

struct ReadDetail {
    HidInventoryApi& api;
    HDEVINFO set;
    SP_DEVICE_INTERFACE_DATA& interfaceData;
    SP_DEVINFO_DATA node{};

    std::optional<DWORD> operator()(BYTE* data, DWORD bytes, DWORD& required) noexcept
    {
        if (!data) {
            return api.detail(set, interfaceData, nullptr, 0, required, nullptr);
        }
        auto* detail = ::new (data) SP_DEVICE_INTERFACE_DETAIL_DATA_W;
        detail->cbSize = sizeof(*detail);
        node = {};
        node.cbSize = sizeof(node);
        return api.detail(set, interfaceData, detail, bytes, required, &node);
    }
};

struct ReadProperty {
    HidInventoryApi& api;
    HDEVINFO set;
    SP_DEVINFO_DATA& node;
    NodeProperty property;
    DEVPROPTYPE type = DEVPROP_TYPE_EMPTY;

    std::optional<DWORD> operator()(BYTE* data, DWORD bytes, DWORD& required) noexcept
    {
        type = DEVPROP_TYPE_EMPTY;
        return api.property(set, node, property, type, data, bytes, required);
    }
};

wchar_t unitAt(const BYTE* bytes, std::size_t index) noexcept
{
    wchar_t unit;
    std::memcpy(&unit, bytes + index * sizeof(unit), sizeof(unit));
    return unit;
}

DetailResult decodePath(const DataBuffer& data, const SP_DEVINFO_DATA& node, std::size_t& pathUnits)
{
    const auto bytes = data.count - pathOffset;
    if (bytes % sizeof(wchar_t) != 0 || node.cbSize != sizeof(node)) {
        return Failure{Step::Interface, Reason::Malformed};
    }
    const auto* path = data.bytes.get() + pathOffset;
    const auto units = bytes / sizeof(wchar_t);
    std::size_t length = 0;
    while (length < units && unitAt(path, length) != L'\0') {
        ++length;
    }
    if (length == 0 || length == units) {
        return Failure{Step::Interface, Reason::Malformed};
    }
    for (auto suffix = length + 1; suffix < units; ++suffix) {
        if (unitAt(path, suffix) != L'\0') {
            return Failure{Step::Interface, Reason::Malformed};
        }
    }
    if (length > maximumPathUnits - pathUnits) {
        return Failure{Step::Interface, Reason::Capacity};
    }
    auto value = std::make_unique<std::wstring>(length, L'\0');
    std::memcpy(value->data(), path, length * sizeof(wchar_t));
    pathUnits += length;
    return InterfaceDetail{std::move(value), node};
}

} // namespace

DeviceInfoSet::DeviceInfoSet(HidInventoryApi& api, const QueryControl& control) noexcept
    : m_api(api), m_control(control), m_creationFailure(create())
{
}

DeviceInfoSet::~DeviceInfoSet()
{
    close();
}

std::optional<Failure> DeviceInfoSet::create() noexcept
{
    if (const auto stopped = m_control.interruption()) {
        return stopped;
    }
    m_deviceClass = m_api.hidClass();
    if (const auto stopped = m_control.interruption()) {
        return stopped;
    }
    DWORD error = ERROR_SUCCESS;
    m_set = m_api.createSet(m_deviceClass, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE, error);
    if (const auto stopped = m_control.interruption()) {
        return stopped;
    }
    if (m_set == INVALID_HANDLE_VALUE) {
        return win32Failure(Step::EnumerateHid, error);
    }
    return std::nullopt;
}

InterfaceEntry DeviceInfoSet::enumerate(DWORD index) noexcept
{
    if (const auto stopped = m_control.interruption()) {
        return *stopped;
    }
    SP_DEVICE_INTERFACE_DATA data{};
    data.cbSize = sizeof(data);
    const auto error = m_api.enumerate(m_set, m_deviceClass, index, data);
    if (const auto stopped = m_control.interruption()) {
        return *stopped;
    }
    if (error) {
        if (*error == ERROR_NO_MORE_ITEMS) {
            return std::monostate{};
        }
        return win32Failure(Step::EnumerateHid, *error);
    }
    if (index >= maximumEntries) {
        return Failure{Step::EnumerateHid, Reason::Capacity};
    }
    return data;
}

DetailResult DeviceInfoSet::readDetail(SP_DEVICE_INTERFACE_DATA& interfaceData) noexcept
{
    ReadDetail read{m_api, m_set, interfaceData};
    const auto data = readBuffer(read, Step::Interface, sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W), m_control);
    if (const auto* failure = std::get_if<Failure>(&data)) {
        return *failure;
    }
    try {
        return decodePath(std::get<DataBuffer>(data), read.node, m_pathUnits);
    } catch (const std::bad_alloc&) {
        return Failure{Step::Interface, Reason::Capacity};
    } catch (...) {
        return Failure{Step::Interface, Reason::Unexpected};
    }
}

ContainerResult DeviceInfoSet::readContainer(SP_DEVINFO_DATA& node) noexcept
{
    ReadProperty read{m_api, m_set, node, NodeProperty::Container};
    const auto data = readBuffer(read, Step::Container, 1, m_control);
    if (const auto* failure = std::get_if<Failure>(&data)) {
        return *failure;
    }
    const auto& buffer = std::get<DataBuffer>(data);
    if (read.type != DEVPROP_TYPE_GUID || buffer.count != sizeof(GUID)) {
        return Failure{Step::Container, Reason::Malformed};
    }
    GUID guid{};
    std::memcpy(&guid, buffer.bytes.get(), sizeof(guid));
    return guid;
}

HardwareResult DeviceInfoSet::readModel(SP_DEVINFO_DATA& node) noexcept
{
    ReadProperty read{m_api, m_set, node, NodeProperty::HardwareIds};
    const auto data = readBuffer(read, Step::Hardware, 1, m_control);
    if (const auto* failure = std::get_if<Failure>(&data)) {
        return *failure;
    }
    const auto& buffer = std::get<DataBuffer>(data);
    if (read.type != DEVPROP_TYPE_STRING_LIST || buffer.count % sizeof(wchar_t) != 0) {
        return Failure{Step::Hardware, Reason::Malformed};
    }
    try {
        std::wstring ids(buffer.count / sizeof(wchar_t), L'\0');
        std::memcpy(ids.data(), buffer.bytes.get(), buffer.count);
        return inspectHardwareIds(ids, m_control);
    } catch (const std::bad_alloc&) {
        return Failure{Step::Hardware, Reason::Capacity};
    } catch (...) {
        return Failure{Step::Hardware, Reason::Unexpected};
    }
}

std::optional<Failure> DeviceInfoSet::requireStarted(DEVINST node) noexcept
{
    if (const auto stopped = m_control.interruption()) {
        return stopped;
    }
    ULONG flags = 0;
    const auto result = m_api.nodeStatus(node, flags);
    if (const auto stopped = m_control.interruption()) {
        return stopped;
    }
    if (result != CR_SUCCESS) {
        return Failure{Step::Node, result == CR_ACCESS_DENIED ? Reason::Access : Reason::System,
                       SystemError{ErrorDomain::ConfigRet, result}};
    }
    if ((flags & DN_STARTED) == 0 || (flags & DN_HAS_PROBLEM) != 0) {
        return Failure{Step::Node, Reason::Unconfirmed};
    }
    return std::nullopt;
}

PathComparison DeviceInfoSet::samePath(std::wstring_view left, std::wstring_view right) noexcept
{
    if (const auto stopped = m_control.interruption()) {
        return *stopped;
    }
    DWORD error = ERROR_SUCCESS;
    const auto result = m_api.comparePaths(left, right, error);
    if (const auto stopped = m_control.interruption()) {
        return *stopped;
    }
    if (result == CSTR_EQUAL) {
        return true;
    }
    if (result == CSTR_LESS_THAN || result == CSTR_GREATER_THAN) {
        return false;
    }
    return Failure{Step::Interface, Reason::System, win32Code(error)};
}

std::optional<Failure> DeviceInfoSet::close() noexcept
{
    const auto owned = std::exchange(m_set, INVALID_HANDLE_VALUE);
    if (owned != INVALID_HANDLE_VALUE) {
        if (const auto error = m_api.destroySet(owned)) {
            const auto system = win32Code(*error);
            m_control.reportCleanupFailure(system);
            return Failure{Step::Cleanup, Reason::CleanupFailed, system};
        }
    }
    return std::nullopt;
}

bool isActive(const SP_DEVICE_INTERFACE_DATA& data) noexcept
{
    return (data.Flags & SPINT_ACTIVE) != 0 && (data.Flags & SPINT_REMOVED) == 0;
}

} // namespace motedeck::device::hid_detail
