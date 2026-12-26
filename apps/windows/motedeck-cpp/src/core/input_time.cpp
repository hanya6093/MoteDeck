#include "core/input_time.h"

#include <limits>

namespace motedeck {

InputTime checkInputTime(CaptureTicks capturedAt, std::optional<CaptureTicks> previousCapture,
                         CaptureTicks now, CaptureTicks limitTicks) noexcept
{
    constexpr auto max = static_cast<CaptureTicks>(std::numeric_limits<std::int64_t>::max());
    if (capturedAt > max || now > max || limitTicks == 0 || limitTicks > max
        || (previousCapture && *previousCapture > max)) {
        return InputTime::InvalidClock;
    }
    if (previousCapture && capturedAt < *previousCapture) {
        return InputTime::Regressed;
    }
    if (capturedAt > now) {
        return capturedAt - now == 1 ? InputTime::Valid : InputTime::Future;
    }
    return now - capturedAt <= limitTicks ? InputTime::Valid : InputTime::Expired;
}

} // namespace motedeck
