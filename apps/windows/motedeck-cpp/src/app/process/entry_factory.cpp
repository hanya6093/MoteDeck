#include "app/process/role_runtime.h"
#include "app/process/entry.h"

#include "common/diagnostics/log_platform.h"
#include "platform/windows/diagnostics/log_platform.h"

namespace motedeck::app {
namespace {

class IdleOwner final : public EntryOwner, public RuntimeOwner {
public:
    std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() override { return windows::makeLogPlatform(); }
    EntryContext context() const noexcept override { return EntryContext::Idle; }
    RuntimeOwner* runtimeOwner() noexcept override { return this; }

    std::optional<ipc::WindowsIpc> makeEndpoint(ProcessRole role, ipc::Channel channel, ipc::EndpointSide side) override
    {
        return ipc::makeWindowsIpc(role, channel, side);
    }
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
