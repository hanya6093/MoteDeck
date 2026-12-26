#include "buttons/ordinary_buttons.h"

namespace motedeck::buttons {

const OrdinaryButtonIds& ordinaryButtonIds() noexcept
{
    static constexpr OrdinaryButtonIds buttonIds{
        "up",
        "left",
        "ok",
        "right",
        "down",
        "back",
        "home",
        "volume_mute",
        "youtube",
        "netflix",
        "power",
        "input_source",
        "volume_up",
        "volume_down",
    };

    return buttonIds;
}

} // namespace motedeck::buttons
