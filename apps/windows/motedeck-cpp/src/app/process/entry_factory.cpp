#include "app/process/entry.h"

#include "common/diagnostics/log_platform.h"
#include "platform/windows/diagnostics/log_platform.h"

namespace motedeck::app {
namespace {

class IdleOwner final : public EntryOwner {
public:
    std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() override { return windows::makeLogPlatform(); }
    EntryContext context() const noexcept override { return EntryContext::Idle; }
};

} // namespace

bool enterProcessBoundary(ProcessRole) noexcept
{
    return true;
}

int leaveProcessBoundary(ProcessRole, const EntryResult& result) noexcept
{
    return result.exitCode();
}

std::unique_ptr<EntryOwner> makeEntryDependencies(ProcessRole)
{
    return std::make_unique<IdleOwner>();
}

} // namespace motedeck::app
