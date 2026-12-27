#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cfgmgr32.h>
#include <setupapi.h>

#include <memory>
#include <optional>
#include <string_view>

namespace motedeck::device::hid_detail {

enum class NodeProperty { Container, HardwareIds };

class HidInventoryApi {
public:
    virtual ~HidInventoryApi() = default;

    virtual GUID hidClass() noexcept = 0;
    virtual HDEVINFO createSet(const GUID& deviceClass, DWORD flags, DWORD& error) noexcept = 0;
    virtual std::optional<DWORD> destroySet(HDEVINFO set) noexcept = 0;
    virtual std::optional<DWORD> enumerate(HDEVINFO set, const GUID& deviceClass, DWORD index,
                                           SP_DEVICE_INTERFACE_DATA& interfaceData) noexcept = 0;
    virtual std::optional<DWORD> detail(HDEVINFO set, SP_DEVICE_INTERFACE_DATA& interfaceData,
                                        SP_DEVICE_INTERFACE_DETAIL_DATA_W* buffer, DWORD bytes,
                                        DWORD& required, SP_DEVINFO_DATA* node) noexcept = 0;
    virtual std::optional<DWORD> property(HDEVINFO set, SP_DEVINFO_DATA& node, NodeProperty property,
                                          DEVPROPTYPE& type, BYTE* buffer, DWORD bytes,
                                          DWORD& required) noexcept = 0;
    virtual CONFIGRET nodeStatus(DEVINST node, ULONG& status) noexcept = 0;
    virtual int comparePaths(std::wstring_view left, std::wstring_view right, DWORD& error) noexcept = 0;
};

std::unique_ptr<HidInventoryApi> makeWindowsHidInventoryApi();

} // namespace motedeck::device::hid_detail
