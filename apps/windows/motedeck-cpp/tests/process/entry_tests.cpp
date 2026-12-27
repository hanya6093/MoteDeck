#include "process/launch.h"

#include <gtest/gtest.h>

#include <QFileInfo>

#include "app/process/bridge_confirmation.h"
#include "app/process/translation_preparation.h"
#include "diagnostics/fixtures.h"

namespace motedeck::process::test {
namespace log = diagnostics;
using app::EntryPhase;
namespace {

using app::CatalogWorkPhase;
using resources::ResourceError;
using resources::ResourceKind;
using resources::ResourceResult;
using resources::TranslationLanguage;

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
    constexpr std::array phases{EntryPhase::ApplicationCreated, EntryPhase::WriterStarted, EntryPhase::BridgeBound,
        EntryPhase::RoleInitialized, EntryPhase::ReleaseRequested, EntryPhase::RoleReleased, EntryPhase::ExitRecorded,
        EntryPhase::BridgeUnbound, EntryPhase::WriterClosed};
    unsigned previous = 0;
    for (const auto phase : phases) {
        const auto index = static_cast<std::size_t>(phase);
        SCOPED_TRACE(index);
        const auto& seen = result.phases[index];
        const bool main = phase == EntryPhase::ApplicationCreated || phase == EntryPhase::RoleInitialized
            || phase == EntryPhase::RoleReleased;
        EXPECT_EQ(seen.count, 1u);
        EXPECT_GT(seen.sequence, previous);
        previous = seen.sequence;
        EXPECT_EQ(seen.thread, main ? result.mainThread : manager);
    }
    if (result.role == ProcessRole::Widget) {
        const auto release = static_cast<std::size_t>(EntryPhase::RoleReleased);
        EXPECT_EQ(result.windowDestroyed.count, 1u);
        EXPECT_LT(result.phases[static_cast<std::size_t>(EntryPhase::ReleaseRequested)].sequence,
                  result.windowDestroyed.sequence);
        EXPECT_LT(result.windowDestroyed.sequence, result.phases[release].sequence);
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

constexpr std::array translatedRoles{ProcessRole::Widget, ProcessRole::Service};

bool isChineseBuild() noexcept
{
    return std::string_view(MOTEDECK_TEST_LANGUAGE) == "zh_CN";
}

const PhaseEvidence& phase(const FixtureResult& result, EntryPhase item)
{
    return result.phases[static_cast<std::size_t>(item)];
}

const PhaseEvidence& phase(const FixtureResult& result, TranslationPhase item)
{
    return result.translation.phases[static_cast<std::size_t>(item)];
}

const PhaseEvidence& phase(const FixtureResult& result, CatalogWorkPhase item)
{
    return result.translation.work[static_cast<std::size_t>(item)];
}

void expectBefore(const PhaseEvidence& first, const PhaseEvidence& second)
{
    EXPECT_EQ(first.count, 1u);
    EXPECT_EQ(second.count, 1u);
    EXPECT_LT(first.sequence, second.sequence);
}

void expectNotice(const FixtureResult& result, unsigned index, ResourceKind kind, ResourceResult outcome,
                  std::optional<ResourceError> error = std::nullopt)
{
    ASSERT_LT(index, result.translation.noticeCount);
    ASSERT_LT(index, result.translation.notices.size());
    const auto& notice = result.translation.notices[index];
    EXPECT_EQ(notice.kind, static_cast<unsigned>(kind));
    EXPECT_EQ(notice.result, static_cast<unsigned>(outcome));
    EXPECT_EQ(notice.error, error ? static_cast<unsigned>(*error) : 0u);
    EXPECT_EQ(notice.thread, result.mainThread);
}

void expectResourceNotices(const FixtureResult& result, ResourceResult outcome,
                           std::optional<ResourceError> error = std::nullopt,
                           ResourceResult qtOutcome = ResourceResult::Ok,
                           std::optional<ResourceError> qtError = std::nullopt)
{
    if (!isChineseBuild()) {
        EXPECT_EQ(result.translation.noticeCount, outcome == ResourceResult::Skipped ? 0u : 1u);
        if (outcome != ResourceResult::Skipped) {
            expectNotice(result, 0, ResourceKind::EnglishSource, ResourceResult::Ok);
        }
        return;
    }
    if (result.role == ProcessRole::Service) {
        EXPECT_EQ(result.translation.noticeCount, 2u);
        expectNotice(result, 0, ResourceKind::ApplicationZh, ResourceResult::Begin);
        expectNotice(result, 1, ResourceKind::ApplicationZh, outcome, error);
        return;
    }
    EXPECT_EQ(result.translation.noticeCount, 4u);
    expectNotice(result, 0, ResourceKind::QtWidgetsZh, ResourceResult::Begin);
    expectNotice(result, 1, ResourceKind::ApplicationZh, ResourceResult::Begin);
    expectNotice(result, 2, ResourceKind::QtWidgetsZh, qtOutcome, qtError);
    expectNotice(result, 3, ResourceKind::ApplicationZh, outcome, error);
}

void expectWork(const FixtureResult& result, bool submitted, bool readValue, bool doThrowOnRead = false,
                bool failDelivery = false)
{
    const auto& launch = phase(result, CatalogWorkPhase::Launch);
    const auto& get = phase(result, CatalogWorkPhase::Get);
    const auto& reclaimed = phase(result, EntryPhase::StartupWorkReclaimed);
    const auto& accepted = phase(result, EntryPhase::StartupWorkAccepted);
    const auto& running = phase(result, EntryPhase::StartupWorkRunning);
    const auto& delivery = phase(result, failDelivery ? CatalogWorkPhase::DeliveryFailed : CatalogWorkPhase::Delivered);
    const auto& released = phase(result, CatalogWorkPhase::PromiseReleased);
    const auto& published = phase(result, failDelivery ? EntryPhase::StartupWorkDeliveryFailed : EntryPhase::StartupWorkDelivered);
    EXPECT_EQ(accepted.count, submitted ? 1u : 0u);
    EXPECT_EQ(get.count, readValue ? 1u : 0u);
    EXPECT_EQ(phase(result, CatalogWorkPhase::GetFailed).count, doThrowOnRead ? 1u : 0u);
    EXPECT_EQ(phase(result, CatalogWorkPhase::GetReturned).count, readValue && !doThrowOnRead ? 1u : 0u);
    EXPECT_EQ(phase(result, TranslationPhase::DeferredExecuted).count, 0u);
    if (!submitted) {
        EXPECT_EQ(running.count, 0u);
        EXPECT_EQ(launch.count, 0u);
        EXPECT_EQ(released.count, 0u);
        EXPECT_EQ(reclaimed.count, 0u);
        EXPECT_EQ(published.count, 0u);
        return;
    }
    EXPECT_EQ(phase(result, failDelivery ? CatalogWorkPhase::Delivered : CatalogWorkPhase::DeliveryFailed).count, 0u);
    expectBefore(accepted, running);
    expectBefore(running, launch);
    if (readValue) {
        expectBefore(launch, get);
        expectBefore(get, phase(result, doThrowOnRead ? CatalogWorkPhase::GetFailed : CatalogWorkPhase::GetReturned));
        expectBefore(phase(result, doThrowOnRead ? CatalogWorkPhase::GetFailed : CatalogWorkPhase::GetReturned), delivery);
    }
    expectBefore(delivery, released);
    expectBefore(released, published);
    expectBefore(published, reclaimed);
    expectBefore(reclaimed, phase(result, TranslationPhase::Destroyed));
    EXPECT_EQ(reclaimed.thread, result.mainThread);
    const auto manager = phase(result, EntryPhase::WriterStarted).thread;
    EXPECT_NE(manager, result.mainThread);
    for (const auto* observed : {&running, &launch, &delivery, &released, &published}) {
        EXPECT_EQ(observed->thread, manager);
    }
    if (readValue) {
        EXPECT_EQ(get.thread, manager);
    }
}

void expectSession(const FixtureResult& result)
{
    expectBefore(phase(result, EntryPhase::BridgeBound), phase(result, TranslationPhase::Started));
    expectBefore(phase(result, TranslationPhase::Cancelled), phase(result, TranslationPhase::Destroyed));
    expectBefore(phase(result, TranslationPhase::Stopped), phase(result, TranslationPhase::Destroyed));
    expectBefore(phase(result, TranslationPhase::Destroyed), phase(result, EntryPhase::RoleReleased));
    expectBefore(phase(result, EntryPhase::RoleReleased), phase(result, EntryPhase::BridgeUnbound));
    expectBefore(phase(result, EntryPhase::BridgeUnbound), phase(result, EntryPhase::WriterClosed));
    EXPECT_EQ(phase(result, TranslationPhase::Started).thread, result.mainThread);
    EXPECT_EQ(phase(result, TranslationPhase::Stopped).thread, result.mainThread);
    EXPECT_EQ(phase(result, TranslationPhase::Destroyed).thread, result.mainThread);
    EXPECT_TRUE(result.translation.sourceRestored);
    EXPECT_FALSE(result.translation.admittedEarly);
    EXPECT_EQ(result.translation.gateTimeouts, 0u);
}

void expectAdmission(const FixtureResult& result)
{
    const auto& initialized = phase(result, EntryPhase::RoleInitializing);
    expectBefore(phase(result, TranslationPhase::Ready), phase(result, TranslationPhase::Forwarded));
    expectBefore(phase(result, TranslationPhase::Forwarded), initialized);
    expectBefore(initialized, phase(result, EntryPhase::RoleInitialized));
    expectBefore(phase(result, EntryPhase::RoleInitialized), phase(result, EntryPhase::ContextAccepted));
    if (phase(result, EntryPhase::StartupWorkAccepted).count != 0) {
        expectBefore(phase(result, EntryPhase::StartupWorkReclaimed), initialized);
    }
    EXPECT_EQ(initialized.thread, result.mainThread);
    EXPECT_EQ(phase(result, TranslationPhase::Ready).thread, result.mainThread);
    EXPECT_EQ(phase(result, TranslationPhase::Forwarded).thread, result.mainThread);
    EXPECT_TRUE(result.translation.textVerified);
    for (std::size_t id = 0; id < result.translation.installed.size(); ++id) {
        const auto& installed = result.translation.installed[id];
        if (installed.count != 0) {
            const auto& removed = result.translation.removed[id];
            expectBefore(installed, phase(result, TranslationPhase::Ready));
            expectBefore(installed, removed);
            expectBefore(removed, phase(result, TranslationPhase::Destroyed));
            EXPECT_EQ(installed.thread, result.mainThread);
            EXPECT_EQ(removed.thread, result.mainThread);
            if (result.role == ProcessRole::Widget && removed.sequence > initialized.sequence) {
                expectBefore(result.windowDestroyed, removed);
            }
        }
    }
}

void expectNoAdmission(const FixtureResult& result)
{
    EXPECT_EQ(result.windows, 0u);
    EXPECT_EQ(result.windowDestroyed.count, 0u);
    EXPECT_EQ(phase(result, EntryPhase::RoleInitializing).count, 0u);
    EXPECT_EQ(phase(result, EntryPhase::RoleInitialized).count, 0u);
    EXPECT_EQ(phase(result, EntryPhase::ContextAccepted).count, 0u);
}

void expectAdmissionDeferred(const FixtureResult& result)
{
    const auto& checked = phase(result, EntryPhase::RoleWaitingForStartupWork);
    const auto& releaseGate = phase(result, TranslationPhase::Checkpoint);
    expectBefore(phase(result, TranslationPhase::Forwarded), checked);
    expectBefore(checked, releaseGate);
    expectBefore(releaseGate, phase(result, EntryPhase::StartupWorkReclaimed));
    EXPECT_EQ(checked.thread, result.mainThread);
    EXPECT_FALSE(result.translation.admittedEarly);
}

void expectReadSources(const FixtureResult& result)
{
    const bool chineseBuild = isChineseBuild();
    const auto& reads = result.translation.reads;
    EXPECT_EQ(reads[0].count, chineseBuild && result.role == ProcessRole::Widget ? 1u : 0u);
    EXPECT_EQ(reads[1].count, chineseBuild ? 1u : 0u);
    if (chineseBuild) {
        EXPECT_NE(reads[1].thread, result.mainThread);
        EXPECT_NE(reads[1].thread, phase(result, EntryPhase::WriterStarted).thread);
        if (result.role == ProcessRole::Widget) {
            expectBefore(reads[0], reads[1]);
            EXPECT_EQ(reads[0].thread, reads[1].thread);
        }
    }
}

void expectLanguage(const FixtureResult& result, TranslationLanguage language)
{
    EXPECT_EQ(result.translation.language, static_cast<unsigned>(language) + 1u);
}

void expectStoppedLogs(ProcessRole role, const log::test::Sandbox& sandbox, bool startupFailed, bool cleanupFailed)
{
    const auto current = sandbox.slot(role, log::LogSlot::Current);
    const auto bytes = log::test::contents(current);
    EXPECT_FALSE(containsMarker({bytes.constData(), static_cast<std::size_t>(bytes.size())}));
    EXPECT_FALSE(QFileInfo::exists(sandbox.slot(role, log::LogSlot::Backup)));
    unsigned start = 0;
    unsigned stop = 0;
    unsigned cleanup = 0;
    unsigned exit = 0;
    unsigned ready = 0;
    std::uint64_t sequence = 0;
    for (const auto& line : bytes.trimmed().split('\n')) {
        const auto recordLine = line + '\n';
        const auto decoded = log::detail::decodeRecord(
            {recordLine.constData(), static_cast<std::size_t>(recordLine.size())}, role);
        ASSERT_TRUE(decoded.has_value());
        EXPECT_EQ(decoded->position.sequence, ++sequence);
        const auto& event = decoded->event;
        switch (event.kind) {
        case log::EventKind::ProcessStart:
            if (event.result == log::Result::Stopped) {
                ++start;
            }
            break;
        case log::EventKind::ProcessReady:
            EXPECT_EQ(event.result, log::Result::Failed);
            ++ready;
            break;
        case log::EventKind::ProcessStop:
            EXPECT_EQ(event.result, log::Result::Begin);
            ++stop;
            break;
        case log::EventKind::ProcessCleanup:
            EXPECT_EQ(event.result, cleanupFailed ? log::Result::Failed : log::Result::Ok);
            EXPECT_EQ(event.stage, log::Stage::Cleanup);
            if (cleanupFailed) {
                EXPECT_EQ(event.reason, log::Reason::Unavailable);
            }
            ++cleanup;
            break;
        case log::EventKind::ProcessExit:
            EXPECT_EQ(event.result, cleanupFailed ? log::Result::Failed : log::Result::Stopped);
            ++exit;
            break;
        default:
            break;
        }
    }
    EXPECT_EQ(start, startupFailed ? 0u : 1u);
    EXPECT_EQ(ready, startupFailed ? 1u : 0u);
    EXPECT_EQ(stop, 1u);
    EXPECT_EQ(cleanup, 1u);
    EXPECT_EQ(exit, 1u);
    const auto file = current.toStdWString();
    Handle exclusive{::CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    EXPECT_TRUE(static_cast<bool>(exclusive));
}

ChildRun runTranslation(ProcessRole role, Image image, const log::test::Sandbox& sandbox, TranslationScenario scenario)
{
    return runChild(role, image, sandbox, Clock::now() + std::chrono::seconds{12}, ExitScenario::Idle,
                    InvalidDescription::None, scenario);
}

void expectStopped(ProcessRole role, const ChildRun& child, const log::test::Sandbox& sandbox,
                   bool startupFailed = false, bool cleanupFailed = false)
{
    ASSERT_EQ(child.status, LaunchStatus::Exited);
    EXPECT_EQ(child.exitCode, cleanupFailed ? 1u : 0u);
    EXPECT_TRUE(child.jobEmpty);
    const auto& result = child.evidence;
    EXPECT_TRUE(result.applicationGone);
    EXPECT_TRUE(result.exit.guardInstalled);
    EXPECT_TRUE(result.exit.guardRestored);
    EXPECT_EQ(result.exit.startup, startupFailed ? app::StageResult::Failed : app::StageResult::NotApplicable);
    EXPECT_EQ(result.exit.cleanup, cleanupFailed ? app::StageResult::Failed : app::StageResult::Succeeded);
    EXPECT_EQ(result.exit.communication, app::CommunicationResult::NotOpened);
    EXPECT_EQ(result.exit.writerStart, log::StartResult::Started);
    EXPECT_EQ(result.exit.log, app::LogResult::Complete);
    EXPECT_EQ(result.exit.applicationExitCode, 0);
    expectNoAdmission(result);
    expectSession(result);
    expectCaptured(role, child);
    expectStoppedLogs(role, sandbox, startupFailed, cleanupFailed);
}

TEST(EntryResources, SharedStartup)
{
    const bool chineseBuild = isChineseBuild();
    constexpr std::array orders{TranslationScenario::Normal, TranslationScenario::ReadyFirst, TranslationScenario::ReclaimFirst};
    for (const auto role : translatedRoles) {
        for (const auto image : {Image::Regular, Image::Guard}) {
            for (const auto scenario : orders) {
                if (!chineseBuild && scenario != TranslationScenario::Normal) {
                    continue;
                }
                SCOPED_TRACE(::testing::Message() << processRoleName(role) << '/' << static_cast<unsigned>(image)
                    << '/' << static_cast<unsigned>(scenario));
                const log::test::Sandbox sandbox;
                const auto child = runTranslation(role, image, sandbox, scenario);
                ASSERT_NO_FATAL_FAILURE(expectEntered(role, image, child));
                const auto& result = child.evidence;
                expectReadSources(result);
                expectWork(result, chineseBuild, chineseBuild);
                expectResourceNotices(result, ResourceResult::Ok);
                expectLanguage(result, chineseBuild ? TranslationLanguage::Chinese : TranslationLanguage::EnglishBuild);
                expectSession(result);
                expectAdmission(result);
                expectWindow(role, result);
                expectCaptured(role, child);
                expectLogs(role, sandbox);
                if (image == Image::Guard) {
                    EXPECT_TRUE(result.previousRestored);
                    EXPECT_EQ(result.silentHits, (std::array<std::uint64_t, 3>{1, 0, 1}));
                }
                if (scenario == TranslationScenario::ReadyFirst) {
                    expectAdmissionDeferred(result);
                } else if (scenario == TranslationScenario::ReclaimFirst) {
                    expectBefore(phase(result, EntryPhase::StartupWorkReclaimed), phase(result, TranslationPhase::Checkpoint));
                    expectBefore(phase(result, TranslationPhase::Checkpoint), phase(result, TranslationPhase::Forwarded));
                }
            }
        }
    }
    for (const auto role : {ProcessRole::Receiver, ProcessRole::Watchdog}) {
        const log::test::Sandbox sandbox;
        const auto child = runTranslation(role, Image::Regular, sandbox, TranslationScenario::Normal);
        ASSERT_NO_FATAL_FAILURE(expectEntered(role, Image::Regular, child));
        EXPECT_EQ(phase(child.evidence, TranslationPhase::Started).count, 0u);
        expectWork(child.evidence, false, false);
    }
}

TEST(EntryResources, EarlyStop)
{
    const bool chineseBuild = isChineseBuild();
    constexpr std::array cases{TranslationScenario::StopBeforeLaunch, TranslationScenario::ExitBeforeLaunch,
        TranslationScenario::StopDuringRead, TranslationScenario::ExitDuringRead, TranslationScenario::ExitAtHandoff,
        TranslationScenario::StopBeforeDelivery, TranslationScenario::StopAfterReclaim, TranslationScenario::StopAfterReady,
        TranslationScenario::StopInInstall, TranslationScenario::StopAfterStart};
    for (const auto role : translatedRoles) {
        for (const auto scenario : cases) {
            if (chineseBuild == (scenario == TranslationScenario::StopAfterStart)) {
                continue;
            }
            SCOPED_TRACE(::testing::Message() << processRoleName(role) << '/' << static_cast<unsigned>(scenario));
            const log::test::Sandbox sandbox;
            const auto child = runTranslation(role, Image::Regular, sandbox, scenario);
            ASSERT_NO_FATAL_FAILURE(expectStopped(role, child, sandbox));
            const auto& result = child.evidence;
            expectWork(result, chineseBuild, chineseBuild);
            expectReadSources(result);
            expectBefore(phase(result, TranslationPhase::Checkpoint), phase(result, TranslationPhase::Stopped));
            const bool reachedReady = scenario == TranslationScenario::StopAfterReclaim || scenario == TranslationScenario::StopAfterReady;
            EXPECT_EQ(phase(result, TranslationPhase::Ready).count, reachedReady ? 1u : 0u);
            EXPECT_EQ(phase(result, TranslationPhase::Forwarded).count, scenario == TranslationScenario::StopAfterReady ? 1u : 0u);
            if (reachedReady) {
                expectResourceNotices(result, ResourceResult::Ok);
                expectLanguage(result, TranslationLanguage::Chinese);
                EXPECT_TRUE(result.translation.textVerified);
            } else {
                expectResourceNotices(result, ResourceResult::Skipped, ResourceError::Cancelled,
                    ResourceResult::Skipped, ResourceError::Cancelled);
            }
            if (scenario == TranslationScenario::StopInInstall) {
                const auto index = role == ProcessRole::Widget ? 0u : 1u;
                expectBefore(phase(result, TranslationPhase::Stopped), result.translation.installed[index]);
                expectBefore(result.translation.installed[index], result.translation.removed[index]);
                expectBefore(result.translation.removed[index], phase(result, TranslationPhase::Destroyed));
            } else if (!reachedReady) {
                EXPECT_EQ(result.translation.installed[0].count + result.translation.installed[1].count, 0u);
            }
            if (scenario == TranslationScenario::ExitBeforeLaunch || scenario == TranslationScenario::ExitDuringRead
                || scenario == TranslationScenario::ExitAtHandoff) {
                expectBefore(phase(result, TranslationPhase::Stopped), phase(result, EntryPhase::FinishingLoop));
                if (scenario != TranslationScenario::ExitAtHandoff) {
                    expectBefore(phase(result, EntryPhase::FinishingLoop), phase(result, TranslationPhase::Responsiveness));
                    expectBefore(phase(result, TranslationPhase::Responsiveness), phase(result, EntryPhase::StartupWorkReclaimed));
                }
            } else {
                EXPECT_EQ(phase(result, EntryPhase::FinishingLoop).count, 0u);
            }
            if (scenario == TranslationScenario::StopBeforeLaunch || scenario == TranslationScenario::StopDuringRead
                || scenario == TranslationScenario::StopBeforeDelivery || scenario == TranslationScenario::StopAfterReady) {
                expectBefore(phase(result, TranslationPhase::Stopped), phase(result, TranslationPhase::Responsiveness));
                expectBefore(phase(result, TranslationPhase::Responsiveness), phase(result, EntryPhase::StartupWorkReclaimed));
            }
            if (scenario == TranslationScenario::StopBeforeLaunch || scenario == TranslationScenario::ExitBeforeLaunch) {
                expectBefore(phase(result, EntryPhase::StartupWorkAccepted), phase(result, TranslationPhase::Stopped));
                expectBefore(phase(result, TranslationPhase::Stopped), phase(result, CatalogWorkPhase::Launch));
            }
        }
    }
}

TEST(EntryResources, LoaderOutcomes)
{
    constexpr std::array recoverable{TranslationScenario::RejectPromise, TranslationScenario::ThrowLaunch,
        TranslationScenario::InvalidFuture, TranslationScenario::DeferredFuture, TranslationScenario::ThrowGet,
        TranslationScenario::MissingStandard, TranslationScenario::MissingApplication, TranslationScenario::KeysFull,
        TranslationScenario::KeysNoAction, TranslationScenario::KeysNoDefault, TranslationScenario::KeysNoFirst};
    constexpr std::array failed{TranslationScenario::FailedReadyFirst, TranslationScenario::FailedReclaimFirst,
        TranslationScenario::FailedStopReading, TranslationScenario::FailedStopBeforeReclaim};
    for (const auto role : translatedRoles) {
        if (!isChineseBuild()) {
            const log::test::Sandbox sandbox;
            const auto child = runTranslation(role, Image::Regular, sandbox, TranslationScenario::RejectPromise);
            ASSERT_NO_FATAL_FAILURE(expectEntered(role, Image::Regular, child));
            expectAdmission(child.evidence);
            expectWork(child.evidence, false, false);
            expectResourceNotices(child.evidence, ResourceResult::Ok);
            expectLanguage(child.evidence, TranslationLanguage::EnglishBuild);
            continue;
        }
        for (const auto scenario : recoverable) {
            if ((role == ProcessRole::Widget && scenario >= TranslationScenario::KeysFull)
                || (role == ProcessRole::Service && scenario == TranslationScenario::MissingStandard)) {
                continue;
            }
            SCOPED_TRACE(::testing::Message() << processRoleName(role) << '/' << static_cast<unsigned>(scenario));
            const log::test::Sandbox sandbox;
            const auto child = runTranslation(role, Image::Regular, sandbox, scenario);
            ASSERT_NO_FATAL_FAILURE(expectEntered(role, Image::Regular, child));
            const auto& result = child.evidence;
            expectWork(result, scenario != TranslationScenario::RejectPromise, scenario >= TranslationScenario::ThrowGet,
                       scenario == TranslationScenario::ThrowGet);
            const auto& launchFailed = phase(result, CatalogWorkPhase::LaunchFailed);
            EXPECT_EQ(launchFailed.count, scenario == TranslationScenario::ThrowLaunch ? 1u : 0u);
            if (scenario <= TranslationScenario::DeferredFuture) {
                expectLanguage(result, TranslationLanguage::EnglishFallback);
                expectResourceNotices(result, ResourceResult::Degraded, ResourceError::WorkerStart,
                    ResourceResult::Degraded, ResourceError::WorkerStart);
            } else if (scenario == TranslationScenario::ThrowGet) {
                expectLanguage(result, TranslationLanguage::EnglishFallback);
                expectResourceNotices(result, ResourceResult::Degraded, ResourceError::ReadException,
                    ResourceResult::Degraded, ResourceError::ReadException);
            } else if (scenario == TranslationScenario::MissingStandard) {
                expectLanguage(result, TranslationLanguage::ChineseWithoutQt);
                expectResourceNotices(result, ResourceResult::Ok, {}, ResourceResult::Degraded, ResourceError::Missing);
            } else if (scenario == TranslationScenario::MissingApplication) {
                expectLanguage(result, TranslationLanguage::EnglishFallback);
                expectResourceNotices(result, ResourceResult::Degraded, ResourceError::Missing,
                    ResourceResult::Skipped, ResourceError::AppRollback);
            } else if (scenario == TranslationScenario::KeysNoFirst) {
                expectLanguage(result, TranslationLanguage::Chinese);
                expectResourceNotices(result, ResourceResult::Degraded, ResourceError::BadEntry);
            } else {
                expectLanguage(result, TranslationLanguage::Chinese);
                expectResourceNotices(result, ResourceResult::Ok);
            }
            expectSession(result);
            expectAdmission(result);
            expectWindow(role, result);
            expectLogs(role, sandbox);
        }
        for (const auto scenario : failed) {
            SCOPED_TRACE(::testing::Message() << processRoleName(role) << '/' << static_cast<unsigned>(scenario));
            const log::test::Sandbox sandbox;
            const auto child = runTranslation(role, Image::Regular, sandbox, scenario);
            const bool startupFailed = scenario == TranslationScenario::FailedReadyFirst || scenario == TranslationScenario::FailedReclaimFirst;
            ASSERT_NO_FATAL_FAILURE(expectStopped(role, child, sandbox, startupFailed, true));
            const auto& result = child.evidence;
            expectWork(result, true, true, false, true);
            EXPECT_EQ(result.translation.installed[0].count + result.translation.installed[1].count, 0u);
            const bool reachedReady = phase(result, TranslationPhase::Ready).count != 0;
            if (reachedReady) {
                expectLanguage(result, TranslationLanguage::EnglishFallback);
                expectResourceNotices(result, ResourceResult::Degraded, ResourceError::ReadException,
                    ResourceResult::Degraded, ResourceError::ReadException);
            } else {
                expectResourceNotices(result, ResourceResult::Skipped, ResourceError::Cancelled,
                    ResourceResult::Skipped, ResourceError::Cancelled);
            }
            if (scenario == TranslationScenario::FailedReadyFirst || scenario == TranslationScenario::FailedStopBeforeReclaim) {
                expectBefore(phase(result, TranslationPhase::Forwarded), phase(result, EntryPhase::StartupWorkReclaimed));
                EXPECT_TRUE(reachedReady);
            } else {
                EXPECT_EQ(phase(result, TranslationPhase::Forwarded).count, 0u);
            }
            if (scenario == TranslationScenario::FailedReadyFirst) {
                expectAdmissionDeferred(result);
            }
            if (scenario == TranslationScenario::FailedReclaimFirst) {
                EXPECT_TRUE(reachedReady);
                const auto& attempt = phase(result, TranslationPhase::LateForwardAttempt);
                expectBefore(phase(result, TranslationPhase::Ready), phase(result, TranslationPhase::Checkpoint));
                expectBefore(phase(result, TranslationPhase::Checkpoint), phase(result, EntryPhase::StartupWorkReclaimed));
                expectBefore(phase(result, EntryPhase::StartupWorkReclaimed), phase(result, TranslationPhase::Cancelled));
                expectBefore(phase(result, TranslationPhase::Cancelled), phase(result, TranslationPhase::Stopped));
                expectBefore(phase(result, TranslationPhase::Stopped), attempt);
                expectBefore(attempt, phase(result, TranslationPhase::Destroyed));
                EXPECT_EQ(attempt.thread, result.mainThread);
            }
            if (!startupFailed) {
                expectBefore(phase(result, TranslationPhase::Stopped), phase(result, EntryPhase::StartupWorkReclaimed));
            }
            if (scenario == TranslationScenario::FailedStopReading) {
                EXPECT_FALSE(reachedReady);
                expectBefore(phase(result, TranslationPhase::Stopped), phase(result, CatalogWorkPhase::GetReturned));
            }
        }
    }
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
