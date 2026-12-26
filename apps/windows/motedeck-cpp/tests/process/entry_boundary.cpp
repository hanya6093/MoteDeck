#include "process/fixture.h"

namespace motedeck::process::test {

Image fixtureImage() noexcept
{
    return Image::Regular;
}

void observeQtPhase(app::EntryPhase phase) noexcept
{
    if (phase == app::EntryPhase::BridgeBound) {
        syntheticWarning();
    }
}

} // namespace motedeck::process::test

namespace motedeck::app {

bool enterProcessBoundary(ProcessRole) noexcept
{
    return true;
}

int leaveProcessBoundary(ProcessRole, const EntryResult& result) noexcept
{
    return process::test::finishFixture(result);
}

} // namespace motedeck::app
