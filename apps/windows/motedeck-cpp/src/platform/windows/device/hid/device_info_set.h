#pragma once

#include "device/discovery/query_control.h"
#include "platform/windows/device/hid/hardware_ids.h"
#include "platform/windows/device/hid/hid_api.h"

#include <string>

namespace motedeck::device::hid_detail {

struct InterfaceDetail {
    std::unique_ptr<std::wstring> path;
    SP_DEVINFO_DATA node;
};

using InterfaceEntry = std::variant<std::monostate, SP_DEVICE_INTERFACE_DATA, Failure>;
using DetailResult = std::variant<InterfaceDetail, Failure>;
using ContainerResult = std::variant<GUID, Failure>;
using PathComparison = std::variant<bool, Failure>;

class DeviceInfoSet {
public:
    DeviceInfoSet(HidInventoryApi& api, const QueryControl& control) noexcept;
    ~DeviceInfoSet();

    DeviceInfoSet(const DeviceInfoSet&) = delete;
    DeviceInfoSet& operator=(const DeviceInfoSet&) = delete;

    std::optional<Failure> creationFailure() const noexcept { return m_creationFailure; }
    InterfaceEntry enumerate(DWORD index) noexcept;
    DetailResult readDetail(SP_DEVICE_INTERFACE_DATA& interfaceData) noexcept;
    ContainerResult readContainer(SP_DEVINFO_DATA& node) noexcept;
    HardwareResult readModel(SP_DEVINFO_DATA& node) noexcept;
    std::optional<Failure> requireStarted(DEVINST node) noexcept;
    PathComparison samePath(std::wstring_view left, std::wstring_view right) noexcept;
    std::optional<Failure> close() noexcept;

private:
    std::optional<Failure> create() noexcept;

    HidInventoryApi& m_api;
    const QueryControl& m_control;
    GUID m_deviceClass{};
    HDEVINFO m_set = INVALID_HANDLE_VALUE;
    std::size_t m_pathUnits = 0;
    std::optional<Failure> m_creationFailure;
};

bool isActive(const SP_DEVICE_INTERFACE_DATA& data) noexcept;

} // namespace motedeck::device::hid_detail
