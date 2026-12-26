#include "core/process_role.h"

namespace motedeck {

std::string_view processRoleName(ProcessRole role) noexcept
{
    switch (role) {
    case ProcessRole::Widget:
        return "Widget";
    case ProcessRole::Service:
        return "Service";
    case ProcessRole::Receiver:
        return "Receiver";
    case ProcessRole::Watchdog:
        return "Watchdog";
    }

    return {};
}

} // namespace motedeck
