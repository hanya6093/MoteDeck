#pragma once

#include "device/discovery/failure.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

namespace motedeck::device {

class QueryControl;

namespace hid_detail {

struct HardwareModel {
    std::uint16_t vid;
    std::uint16_t pid;
    std::uint16_t revision;
};

inline bool operator==(const HardwareModel& left, const HardwareModel& right) noexcept
{
    return left.vid == right.vid && left.pid == right.pid && left.revision == right.revision;
}

// A valid but unsupported node has no model to offer.
using HardwareResult = std::variant<std::optional<HardwareModel>, Failure>;

HardwareResult inspectHardwareIds(std::wstring_view ids, const QueryControl& control) noexcept;

} // namespace hid_detail
} // namespace motedeck::device
