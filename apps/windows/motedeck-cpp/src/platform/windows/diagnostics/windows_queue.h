#pragma once

#include <memory>

namespace motedeck::diagnostics {
class LogQueue;
}

namespace motedeck::windows::diagnostics_detail {

std::unique_ptr<diagnostics::LogQueue> makeQueue();

} // namespace motedeck::windows::diagnostics_detail
