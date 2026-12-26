#include "process/launch.h"

#include <gtest/gtest.h>

#include <QFileInfo>

#include "app/process/bridge_confirmation.h"
#include "diagnostics/fixtures.h"

namespace motedeck::process::test {
namespace log = diagnostics;
using app::EntryPhase;
namespace {

void expectCaptured(ProcessRole role, const ChildRun& child)
{
    for (const auto stream : {Stream::Output, Stream::Error}) {
        SCOPED_TRACE(stream == Stream::Output ? "stdout" : "stderr");
        const auto index = static_cast<std::size_t>(stream);
        const auto& capture = child.streams[index];
        const auto expectedBytes = streamMarker(role, stream, WritePath::System).size()
            + streamMarker(role, stream, WritePath::Crt).size();
        EXPECT_EQ(child.evidence.writes[index][0], 1u);
        EXPECT_EQ(child.evidence.writes[index][1], 1u);
        EXPECT_EQ(capture.bytes, expectedBytes);
        EXPECT_TRUE(capture.eof);
        EXPECT_FALSE(capture.overflow);
        EXPECT_TRUE(capture.exact);
        EXPECT_FALSE(capture.containsSynthetic);
    }
}

void expectEntered(ProcessRole role, Image image, const ChildRun& child)
{
    ASSERT_EQ(child.status, LaunchStatus::Exited);
    EXPECT_EQ(child.exitCode, 0u);
    EXPECT_TRUE(child.jobEmpty);
    EXPECT_EQ(child.evidence.version, kVersion);
    EXPECT_EQ(child.evidence.role, role);
    EXPECT_EQ(child.evidence.image, image);
    EXPECT_TRUE(child.evidence.descriptorVerified);
    EXPECT_TRUE(child.evidence.applicationVerified);
    EXPECT_TRUE(child.evidence.applicationGone);
    EXPECT_TRUE(child.evidence.exit.guardInstalled);
    EXPECT_TRUE(child.evidence.exit.guardRestored);
    EXPECT_EQ(child.evidence.exit.startup, app::StageResult::Succeeded);
    EXPECT_EQ(child.evidence.exit.cleanup, app::StageResult::Succeeded);
    EXPECT_EQ(child.evidence.exit.communication, app::CommunicationResult::NotOpened);
    EXPECT_EQ(child.evidence.exit.writerStart, log::StartResult::Started);
    EXPECT_EQ(child.evidence.exit.log, app::LogResult::Complete);
    EXPECT_EQ(child.evidence.exit.applicationExitCode, 0);
}

void expectOrderedPhases(const FixtureResult& result)
{
    ASSERT_NE(result.mainThread, 0u);
    const DWORD manager = result.phases[static_cast<std::size_t>(EntryPhase::WriterStarted)].thread;
    ASSERT_NE(manager, 0u);
    EXPECT_NE(manager, result.mainThread);
    for (std::size_t index = 0; index < result.phases.size(); ++index) {
        SCOPED_TRACE(index);
        const auto phase = static_cast<EntryPhase>(index);
        const auto& seen = result.phases[index];
        const bool main = phase == EntryPhase::ApplicationCreated || phase == EntryPhase::RoleInitialized
            || phase == EntryPhase::RoleReleased;
        EXPECT_EQ(seen.count, 1u);
        const bool afterWindowDestruction = result.role == ProcessRole::Widget && phase >= EntryPhase::RoleReleased;
        EXPECT_EQ(seen.sequence, index + (afterWindowDestruction ? 2u : 1u));
        EXPECT_EQ(seen.thread, main ? result.mainThread : manager);
    }
    if (result.role == ProcessRole::Widget) {
        const auto release = static_cast<std::size_t>(EntryPhase::RoleReleased);
        EXPECT_EQ(result.windowDestroyed.count, 1u);
        EXPECT_EQ(result.windowDestroyed.sequence, release + 1u);
        EXPECT_EQ(result.windowDestroyed.thread, result.mainThread);
    } else {
        EXPECT_EQ(result.windowDestroyed.count, 0u);
    }
}

void expectWindow(ProcessRole role, const FixtureResult& result)
{
    if (role != ProcessRole::Widget) {
        EXPECT_EQ(result.windows, 0u);
        return;
    }
    EXPECT_EQ(result.windows, 1u);
    EXPECT_EQ(result.window.width, 880);
    EXPECT_EQ(result.window.height, 660);
    EXPECT_TRUE(result.window.hidden);
    EXPECT_TRUE(result.window.frameless);
    EXPECT_TRUE(result.offscreen);
    EXPECT_TRUE(result.pluginVerified);
}

void expectLogs(ProcessRole role, const log::test::Sandbox& sandbox)
{
    const auto current = sandbox.slot(role, log::LogSlot::Current);
    const auto backup = sandbox.slot(role, log::LogSlot::Backup);
    const auto content = log::test::contents(current);
    ASSERT_FALSE(content.isEmpty());
    EXPECT_FALSE(containsMarker({content.constData(), static_cast<std::size_t>(content.size())}));
    if (QFileInfo::exists(backup)) {
        const auto previous = log::test::contents(backup);
        EXPECT_FALSE(containsMarker({previous.constData(), static_cast<std::size_t>(previous.size())}));
    }
    EXPECT_FALSE(QFileInfo::exists(backup));

    constexpr std::array expectedKinds{
        log::EventKind::ProcessStart, log::EventKind::QtWarning, log::EventKind::ProcessReady,
        log::EventKind::ProcessStop, log::EventKind::ProcessCleanup, log::EventKind::ProcessExit
    };
    constexpr std::array expectedResults{
        log::Result::Begin, log::Result::Degraded, log::Result::Ok,
        log::Result::Begin, log::Result::Ok, log::Result::Stopped
    };
    std::string_view pending(content.constData(), static_cast<std::size_t>(content.size()));
    std::uint64_t run = 0;
    for (std::size_t index = 0; index < expectedKinds.size(); ++index) {
        SCOPED_TRACE(index);
        const auto newline = pending.find('\n');
        ASSERT_NE(newline, std::string_view::npos);
        const auto record = log::detail::decodeRecord(pending.substr(0, newline + 1), role);
        ASSERT_TRUE(record.has_value());
        if (index == 0) {
            run = record->position.runId;
            EXPECT_NE(run, 0u);
        }
        EXPECT_EQ(record->position.runId, run);
        EXPECT_EQ(record->position.sequence, index + 1);
        EXPECT_EQ(record->event.kind, expectedKinds[index]);
        EXPECT_EQ(record->event.result, expectedResults[index]);
        if (record->event.kind == log::EventKind::QtWarning) {
            EXPECT_TRUE(record->event.reason == log::Reason::Unknown);
        }
        if (record->event.kind == log::EventKind::ProcessCleanup) {
            EXPECT_TRUE(record->event.stage == log::Stage::Cleanup);
        }
        pending.remove_prefix(newline + 1);
    }
    EXPECT_TRUE(pending.empty());

    const auto file = current.toStdWString();
    Handle exclusive{::CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    EXPECT_TRUE(static_cast<bool>(exclusive));
    exclusive.reset();
    auto platform = sandbox.platform();
    ASSERT_TRUE(platform);
    EXPECT_EQ(platform->writerState(role), log::WriterState::Offline);
    EXPECT_FALSE(platform->openWriter(role).has_value());
    platform->closeWriter();
}

void expectDebugReceiver(const DebugEvidence& debug)
{
    EXPECT_TRUE(debug.positiveSample);
    EXPECT_FALSE(debug.invalid);
    EXPECT_EQ(debug.attempts, 0u);
    EXPECT_EQ(debug.bytes, 0u);
}

TEST(EntryLifecycle, IdleRoles)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    for (const auto role : log::kProcessRoles) {
        SCOPED_TRACE(std::string(processRoleName(role)));
        const log::test::Sandbox sandbox;
        const auto child = runChild(role, Image::Regular, sandbox, deadline);
        ASSERT_NO_FATAL_FAILURE(expectEntered(role, Image::Regular, child));
        expectWindow(role, child.evidence);
        expectOrderedPhases(child.evidence);
        expectLogs(role, sandbox);
    }
}

TEST(EntryLifecycle, CallbackOrder)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    for (const auto role : log::kProcessRoles) {
        SCOPED_TRACE(std::string(processRoleName(role)));
        const log::test::Sandbox sandbox;
        const auto child = runChild(role, Image::Regular, sandbox, deadline);
        ASSERT_NO_FATAL_FAILURE(expectEntered(role, Image::Regular, child));
        expectOrderedPhases(child.evidence);
        expectLogs(role, sandbox);
        expectCaptured(role, child);
    }
}

TEST(EntryLifecycle, RepeatedExternalExit)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    const log::test::Sandbox sandbox;
    const auto child = runChild(ProcessRole::Widget, Image::Regular, sandbox, deadline, ExitScenario::RepeatedExit);
    ASSERT_NO_FATAL_FAILURE(expectEntered(ProcessRole::Widget, Image::Regular, child));
    EXPECT_EQ(child.evidence.externalExits, 3u);
    expectOrderedPhases(child.evidence);
    expectCaptured(ProcessRole::Widget, child);
    expectLogs(ProcessRole::Widget, sandbox);
}

TEST(EntryLifecycle, BridgeConfirmationDeadline)
{
    using Confirmation = app::BridgeConfirmation;
    using State = Confirmation::State;
    using namespace std::chrono_literals;
    const auto deadline = Confirmation::Clock::time_point{} + 5s;
    const auto early = [deadline] { return deadline - 1ms; };
    const auto expired = [deadline] { return deadline + 1ms; };

    Confirmation installed;
    installed.setDeadline(deadline);
    EXPECT_EQ(installed.decision(early), State::Pending);
    installed.publish(true, early);
    EXPECT_EQ(installed.decision(expired), State::Bound);

    Confirmation failed;
    failed.setDeadline(deadline);
    failed.publish(false, early);
    EXPECT_EQ(failed.decision(expired), State::Failed);

    Confirmation timedOut;
    timedOut.setDeadline(deadline);
    EXPECT_EQ(timedOut.decision([deadline] { return deadline; }), State::TimedOut);
    timedOut.publish(true, expired);
    EXPECT_EQ(timedOut.decision(expired), State::TimedOut);

    for (const bool bridgeInstalled : {true, false}) {
        SCOPED_TRACE(bridgeInstalled);
        Confirmation delayedPublication;
        delayedPublication.setDeadline(deadline);
        auto logicalTime = early();
        const auto clock = [&logicalTime] { return logicalTime; };
        const auto beforePublication = clock();
        ASSERT_LT(beforePublication, deadline);

        // The manager resumes after the deadline. The GUI has not yet read the result or claimed a timeout.
        logicalTime = expired();
        delayedPublication.publish(bridgeInstalled, clock);
        EXPECT_EQ(delayedPublication.decision(clock), State::TimedOut);
    }

    Confirmation concurrentlyObserved;
    concurrentlyObserved.setDeadline(deadline);
    concurrentlyObserved.publish(true, [&] {
        // A timely GUI observation must already see the offer, even if the publisher's own clock read is delayed.
        EXPECT_EQ(concurrentlyObserved.decision(early), State::Bound);
        return expired();
    });
    EXPECT_EQ(concurrentlyObserved.decision(expired), State::Bound);

    Confirmation publishedDuringGuiCheck;
    publishedDuringGuiCheck.setDeadline(deadline);
    EXPECT_EQ(publishedDuringGuiCheck.decision([&] {
        publishedDuringGuiCheck.publish(true, early);
        return expired();
    }), State::Bound);
}

TEST(EntryLifecycle, LateBridgeIsDrained)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    const auto role = ProcessRole::Widget;
    const log::test::Sandbox sandbox;
    const auto child = runChild(role, Image::Regular, sandbox, deadline, ExitScenario::LateBridge);
    ASSERT_EQ(child.status, LaunchStatus::Exited);
    EXPECT_NE(child.exitCode, 0u);
    EXPECT_TRUE(child.jobEmpty);
    EXPECT_TRUE(child.evidence.descriptorVerified);
    EXPECT_TRUE(child.evidence.lateBridgeReleased);
    EXPECT_TRUE(child.evidence.applicationGone);
    EXPECT_TRUE(child.evidence.exit.guardRestored);
    EXPECT_EQ(child.evidence.exit.startup, app::StageResult::Unconfirmed);
    EXPECT_EQ(child.evidence.exit.cleanup, app::StageResult::NotApplicable);
    EXPECT_EQ(child.evidence.exit.log, app::LogResult::Complete);
    EXPECT_EQ(child.evidence.windows, 0u);
    const auto& phases = child.evidence.phases;
    EXPECT_EQ(phases[static_cast<std::size_t>(EntryPhase::RoleInitialized)].count, 0u);
    EXPECT_EQ(phases[static_cast<std::size_t>(EntryPhase::RoleReleased)].count, 1u);
    EXPECT_EQ(phases[static_cast<std::size_t>(EntryPhase::BridgeBound)].count, 1u);
    EXPECT_EQ(phases[static_cast<std::size_t>(EntryPhase::BridgeUnbound)].count, 1u);
    EXPECT_EQ(phases[static_cast<std::size_t>(EntryPhase::WriterClosed)].count, 1u);
    expectCaptured(role, child);

    const auto content = log::test::contents(sandbox.slot(role, log::LogSlot::Current));
    ASSERT_FALSE(content.isEmpty());
    std::string_view pending(content.constData(), static_cast<std::size_t>(content.size()));
    unsigned failures = 0;
    while (!pending.empty()) {
        const auto newline = pending.find('\n');
        ASSERT_NE(newline, std::string_view::npos);
        const auto record = log::detail::decodeRecord(pending.substr(0, newline + 1), role);
        ASSERT_TRUE(record.has_value());
        EXPECT_NE(record->event.kind, log::EventKind::ProcessReady);
        if (record->event.kind == log::EventKind::ProcessStart && record->event.result == log::Result::Failed) {
            EXPECT_TRUE(record->event.reason == log::Reason::Unavailable);
            ++failures;
        }
        pending.remove_prefix(newline + 1);
    }
    EXPECT_EQ(failures, 1u);
}

TEST(ProcessPrivacy, RejectInvalidLaunchDescription)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    for (const auto invalid : {InvalidDescription::StopIsSemaphore, InvalidDescription::ForeignRoot,
                               InvalidDescription::InvalidPrefix}) {
        SCOPED_TRACE(static_cast<int>(invalid));
        const log::test::Sandbox sandbox;
        const auto role = ProcessRole::Receiver;
        const auto child = runChild(role, Image::Guard, sandbox, deadline, ExitScenario::Idle, invalid);
        ASSERT_EQ(child.status, LaunchStatus::Exited);
        EXPECT_NE(child.exitCode, 0u);
        EXPECT_TRUE(child.jobEmpty);
        EXPECT_EQ(child.evidence.version, kVersion);
        EXPECT_EQ(child.evidence.role, role);
        EXPECT_FALSE(child.evidence.descriptorVerified);
        EXPECT_EQ(child.evidence.phases[static_cast<std::size_t>(EntryPhase::WriterStarted)].count, 0u);
        EXPECT_TRUE(child.evidence.exit.guardRestored);
        EXPECT_FALSE(QFileInfo::exists(sandbox.slot(role, log::LogSlot::Current)));
        expectCaptured(role, child);
    }
}

TEST(ProcessPrivacy, QtBoundary)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    for (const auto role : log::kProcessRoles) {
        SCOPED_TRACE(std::string(processRoleName(role)));
        const log::test::Sandbox sandbox;
        const auto child = runChild(role, Image::Guard, sandbox, deadline);
        ASSERT_NO_FATAL_FAILURE(expectEntered(role, Image::Guard, child));
        expectOrderedPhases(child.evidence);
        expectCaptured(role, child);
        expectLogs(role, sandbox);
        EXPECT_EQ(child.evidence.silentHits[0], 1u);
        EXPECT_EQ(child.evidence.silentHits[1], 0u);
        EXPECT_EQ(child.evidence.silentHits[2], 1u);
        EXPECT_EQ(child.evidence.previousHits, 0u);
        EXPECT_TRUE(child.evidence.previousRestored);
        EXPECT_EQ(child.evidence.protectedCrtHits[0], 0u);
        EXPECT_EQ(child.evidence.protectedCrtHits[1], 0u);
#ifdef _DEBUG
        EXPECT_EQ(child.evidence.restoredCrtHits[0], 1u);
        EXPECT_EQ(child.evidence.restoredCrtHits[1], 1u);
#else
        EXPECT_EQ(child.evidence.restoredCrtHits[0], 0u);
        EXPECT_EQ(child.evidence.restoredCrtHits[1], 0u);
#endif
        EXPECT_TRUE(child.evidence.crtObserversRestored);
    }
}

TEST(ProcessPrivacy, CaptureEvidence)
{
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    for (const auto image : {Image::Regular, Image::Guard}) {
        SCOPED_TRACE(image == Image::Regular ? "regular" : "guard");
        for (const auto role : log::kProcessRoles) {
            SCOPED_TRACE(std::string(processRoleName(role)));
            const log::test::Sandbox sandbox;
            const auto child = runChild(role, image, sandbox, deadline);
            ASSERT_NO_FATAL_FAILURE(expectEntered(role, image, child));
            expectCaptured(role, child);
            expectDebugReceiver(child.evidence.debug);
            expectLogs(role, sandbox);
        }
    }
}

} // namespace
} // namespace motedeck::process::test
