#include "app/process/entry.h"

#include <cstdlib>

#include <QCoreApplication>
#include <QString>

#include "app/process/entry_host.h"
#include "common/diagnostics/qt_log_bridge.h"
#include "platform/windows/process_identity.h"

namespace motedeck::app {
namespace {

class CoreResources final : public RoleResources {
public:
    explicit CoreResources(RoleCheck check) noexcept : check_(check) {}

    RoleInitialization initialize() override { return {!check_ || check_()}; }
    bool release() noexcept override { return true; }

private:
    RoleCheck check_;
};

EntryResult runCoreApplication(int& argc, char** argv, ProcessRole role, RoleCheck check)
{
    QCoreApplication application(argc, argv);
    CoreResources resources(check);
    return runApplication(application, role, resources, QCoreApplication::exec);
}

bool failed(StageResult stage) noexcept
{
    return stage == StageResult::Failed || stage == StageResult::Unconfirmed;
}

} // namespace

int EntryResult::exitCode() const noexcept
{
    if (!guardInstalled || !guardRestored || failed(startup) || failed(cleanup)
        || communication == CommunicationResult::Waiting) {
        return EXIT_FAILURE;
    }
    return applicationExitCode;
}

int runEntry(int argc, char** argv, ProcessRole role, ApplicationEntry createApplication, RoleCheck check) noexcept
{
    if (processRoleName(role).empty() || windows::currentProcessId() == 0) {
        return EXIT_FAILURE;
    }

    EntryResult result;
    if (enterProcessBoundary(role)) {
        diagnostics::QtMessageGuard guard;
        const bool installed = guard.installed();
        if (installed) {
            try {
                result = createApplication(argc, argv, role, check);
            } catch (...) {
                // The application scope has unwound while the process filter is still installed.
            }
            result.guardInstalled = true;
            result.guardRestored = guard.restore();
            if (!result.guardRestored) {
                result.cleanup = StageResult::Failed;
            }
        }
    }
    return leaveProcessBoundary(role, result);
}

int runCoreEntry(int argc, char** argv, ProcessRole role, RoleCheck check) noexcept
{
    return runEntry(argc, argv, role, runCoreApplication, check);
}

EntryResult runApplication(QCoreApplication& application, ProcessRole role, RoleResources& resources,
                           ApplicationLoop exec)
{
    const auto name = processRoleName(role);
    application.setApplicationName(QString::fromLatin1(name.data(), static_cast<int>(name.size())));
    auto owner = makeEntryDependencies(role);
    if (!owner) {
        return {};
    }
    owner->observe(EntryPhase::ApplicationCreated);

    EntryHost host{application, role, resources, *owner};
    if (!host.start()) {
        return {};
    }
    const int code = exec();
    return host.takeResult(code);
}

} // namespace motedeck::app
