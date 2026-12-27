#pragma once

#include <cstdint>
#include <optional>

namespace motedeck {

using CaptureTicks = std::uint64_t;

enum class InputTime {
    Valid,
    Expired,
    Future,
    Regressed,
    InvalidClock,
};

InputTime checkInputTime(CaptureTicks capturedAt, std::optional<CaptureTicks> previousCapture,
                         CaptureTicks now, CaptureTicks limitTicks) noexcept;

} // namespace motedeck
