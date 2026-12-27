#include "platform/windows/device/hid/hid_api.h"

#include <initguid.h>
#include <devpkey.h>

extern "C" {
#include <hidsdi.h>
}

namespace motedeck::device::hid_detail {
namespace {

std::optional<DWORD> win32Result(BOOL status) noexcept
{
    if (!status) {
        return ::GetLastError();
    }
    return std::nullopt;
}

class WindowsHidInventoryApi final : public HidInventoryApi {
public:
    GUID hidClass() noexcept override
    {
        GUID result{};
        ::HidD_GetHidGuid(&result);
        return result;
    }

    HDEVINFO createSet(const GUID& deviceClass, DWORD flags, DWORD& error) noexcept override
    {
        const auto set = ::SetupDiGetClassDevsW(&deviceClass, nullptr, nullptr, flags);
        if (set == INVALID_HANDLE_VALUE) {
            error = ::GetLastError();
        }
        return set;
    }

    std::optional<DWORD> destroySet(HDEVINFO set) noexcept override
    {
        return win32Result(::SetupDiDestroyDeviceInfoList(set));
    }

    std::optional<DWORD> enumerate(HDEVINFO set, const GUID& deviceClass, DWORD index,
                                   SP_DEVICE_INTERFACE_DATA& interfaceData) noexcept override
    {
        return win32Result(::SetupDiEnumDeviceInterfaces(set, nullptr, &deviceClass, index, &interfaceData));
    }

    std::optional<DWORD> detail(HDEVINFO set, SP_DEVICE_INTERFACE_DATA& interfaceData,
                                SP_DEVICE_INTERFACE_DETAIL_DATA_W* buffer, DWORD bytes,
                                DWORD& required, SP_DEVINFO_DATA* node) noexcept override
    {
        return win32Result(::SetupDiGetDeviceInterfaceDetailW(set, &interfaceData, buffer, bytes, &required, node));
    }

    std::optional<DWORD> property(HDEVINFO set, SP_DEVINFO_DATA& node, NodeProperty property,
                                  DEVPROPTYPE& type, BYTE* buffer, DWORD bytes,
                                  DWORD& required) noexcept override
    {
        const auto& key = property == NodeProperty::Container ? DEVPKEY_Device_ContainerId : DEVPKEY_Device_HardwareIds;
        return win32Result(::SetupDiGetDevicePropertyW(set, &node, &key, &type, buffer, bytes, &required, 0));
    }

    CONFIGRET nodeStatus(DEVINST node, ULONG& status) noexcept override
    {
        ULONG problem = 0;
        return ::CM_Get_DevNode_Status(&status, &problem, node, 0);
    }

    int comparePaths(std::wstring_view left, std::wstring_view right, DWORD& error) noexcept override
    {
        const auto result = ::CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
                                                  right.data(), static_cast<int>(right.size()), TRUE);
        if (result == 0) {
            error = ::GetLastError();
        }
        return result;
    }
};

} // namespace

std::unique_ptr<HidInventoryApi> makeWindowsHidInventoryApi()
{
    return std::make_unique<WindowsHidInventoryApi>();
}

} // namespace motedeck::device::hid_detail
