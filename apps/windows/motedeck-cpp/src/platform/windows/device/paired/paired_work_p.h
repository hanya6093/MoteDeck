#pragma once

#include "device/discovery/selected_match_p.h"
#include "platform/windows/device/paired/ble_api.h"

namespace motedeck::device::paired_detail {

struct GuidProjection {
    std::array<char, 36> text;
    detail::ContainerBytes bytes;
};

GuidProjection projectGuid(const GuidFields& guid) noexcept;

detail::MatchResult readSelected(PairedSource* source, const config::EntityKey& target,
                                 std::optional<NameClass> requiredUniqueName, const QueryControl& control,
                                 detail::SelectionScope scope) noexcept;

} // namespace motedeck::device::paired_detail
