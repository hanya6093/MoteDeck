#pragma once

#include "device/discovery/selected_match_p.h"
#include "platform/windows/device/hid/selected_interfaces.h"

namespace motedeck::device::hid_detail {

std::optional<Failure> checkOwner(const detail::ContainerOwners& index, std::string_view key,
                                  const detail::ContainerBytes& container) noexcept;

// For a local adapter within the current observation. Views expire with the observation.
class LocalInterfaceAccess {
public:
    static std::optional<std::wstring_view> pathAt(const LocalInterfaces& interfaces,
                                                   std::size_t node, std::size_t path) noexcept;
};

} // namespace motedeck::device::hid_detail
