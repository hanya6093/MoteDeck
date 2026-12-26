#pragma once

#include <string_view>

namespace motedeck::diagnostics::detail {

bool hasLocalPathSyntax(std::wstring_view path) noexcept;
bool hasZipDestinationSyntax(std::wstring_view path) noexcept;

} // namespace motedeck::diagnostics::detail
