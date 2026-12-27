#include "app/process/entry.h"
#include "watchdog/service_presence.h"

#include <QCoreApplication>

namespace {

class WatchdogResources final : public motedeck::app::RoleResources {
public:
    motedeck::app::RoleInitialization initialize() override
    {
        return {true, nullptr, {}, motedeck::app::makeWatchdogPresence};
    }

    bool release() noexcept override { return true; }
};

motedeck::app::EntryResult runWatchdog(int& argc, char** argv, motedeck::ProcessRole role, motedeck::app::RoleCheck)
{
    QCoreApplication application(argc, argv);
    WatchdogResources resources;
    return motedeck::app::runApplication(application, role, resources, QCoreApplication::exec);
}

} // namespace

int main(int argc, char** argv)
{
    return motedeck::app::runEntry(argc, argv, motedeck::ProcessRole::Watchdog, runWatchdog);
}
