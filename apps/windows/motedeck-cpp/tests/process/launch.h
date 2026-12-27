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

class ChannelChild {
public:
    ChannelChild();
    ~ChannelChild();

    HANDLE process() const noexcept;
    void releaseProcess() noexcept;
    bool start(LaunchDescription fields, HANDLE result, HANDLE stop, HANDLE job = nullptr);
    bool finish(ProcessRole role, Clock::time_point deadline, std::array<StreamEvidence, 2>& streams) noexcept;

private:
    struct State;
    std::unique_ptr<State> state_;
};

struct ChannelRun {
    bool finished = false;
    bool jobEmpty = false;
    bool namesReusable = false;
    std::array<ChildRun, 3> children{};
    unsigned checkpoint{};
};

ChannelRun runChannels(ChannelScenario scenario, const diagnostics::test::Sandbox& sandbox,
                       Clock::time_point deadline = Clock::now() + std::chrono::seconds{40});

ChildRun runChild(ProcessRole role, Image image, const diagnostics::test::Sandbox& sandbox,
                  Clock::time_point deadline, ExitScenario exitScenario = ExitScenario::Idle,
                  InvalidDescription invalid = InvalidDescription::None,
                  TranslationScenario translationScenario = TranslationScenario::Normal);

} // namespace motedeck::process::test
