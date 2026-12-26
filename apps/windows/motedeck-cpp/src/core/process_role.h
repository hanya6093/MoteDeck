#pragma once

#include <cstdint>
#include <string_view>

namespace motedeck {

enum class ProcessRole : std::uint8_t {
    Widget,
    Service,
    Receiver,
    Watchdog,
};

std::string_view processRoleName(ProcessRole role) noexcept;

} // namespace motedeck
