#pragma once

#include <memory>

namespace motedeck::diagnostics {
class LogPlatform;
}

namespace motedeck::windows {

std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() noexcept;

} // namespace motedeck::windows
