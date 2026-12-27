#pragma once

#include <chrono>

#include "process/fixture.h"

namespace motedeck::diagnostics::test {
class Sandbox;
}

namespace motedeck::process::test {

using Clock = std::chrono::steady_clock;

enum class LaunchStatus {
    Prepared, Started, Exited, InvalidPath, SetupFailed, SpawnFailed, JobFailed, CaptureFailed, TimedOut
};
enum class InvalidDescription { None, StopIsSemaphore, ForeignRoot, InvalidPrefix };

struct StreamEvidence {
    std::size_t bytes = 0;
    bool eof = false;
    bool overflow = false;
    bool exact = false;
    bool containsSynthetic = false;
};

struct ChildRun {
    LaunchStatus status = LaunchStatus::Prepared;
    DWORD exitCode = STILL_ACTIVE;
    bool jobEmpty = false;
    std::array<StreamEvidence, 2> streams{};
    FixtureResult evidence;
};

ChildRun runChild(ProcessRole role, Image image, const diagnostics::test::Sandbox& sandbox,
                  Clock::time_point deadline, ExitScenario exitScenario = ExitScenario::Idle,
                  InvalidDescription invalid = InvalidDescription::None,
                  TranslationScenario translationScenario = TranslationScenario::Normal);

} // namespace motedeck::process::test
