#pragma once

#include "platform/windows/diagnostics/windows_session.h"

namespace motedeck::windows::diagnostics_detail {

std::unique_ptr<diagnostics::LogPlatform> makeWindowsLogPlatform(std::unique_ptr<LogEnvironment> environment);

} // namespace motedeck::windows::diagnostics_detail
