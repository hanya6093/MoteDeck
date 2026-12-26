#pragma once

#include <array>
#include <string_view>

namespace motedeck::buttons {

using OrdinaryButtonIds = std::array<std::string_view, 14>;

const OrdinaryButtonIds& ordinaryButtonIds() noexcept;

} // namespace motedeck::buttons
