#include "app/process/role_runtime.h"
#include "process/launch.h"

#include <algorithm>
#include <set>

#include <QJsonDocument>
#include <QJsonObject>
#include <gtest/gtest.h>

#include "diagnostics/fixtures.h"

namespace motedeck::process::test {
namespace {

namespace log = diagnostics;
using log::test::Sandbox;
using log::LogSlot;

constexpr std::array roles{ProcessRole::Widget, ProcessRole::Service, ProcessRole::Watchdog};

void expectEndpoint(const ChannelRun& run, std::size_t role, std::size_t channel, bool present)
{
    for (const auto count : run.children[role].evidence.channels.endpoints[channel]) {
        EXPECT_EQ(count, present ? 1u : 0u);
    }
}

void expectRun(const ChannelRun& run, const Sandbox& sandbox, bool absent = false)
{
    ASSERT_TRUE(run.finished) << "Checkpoint " << run.checkpoint;
    ASSERT_TRUE(run.jobEmpty);
    ASSERT_TRUE(run.namesReusable);
    auto platform = sandbox.platform();
    ASSERT_TRUE(platform);
    for (std::size_t index = 0; index < roles.size(); ++index) {
        const auto& child = run.children[index];
        if (absent && index == 1) {
            EXPECT_EQ(child.evidence.version, 0u);
            EXPECT_EQ(platform->inspectSlot(roles[index], LogSlot::Current).status, log::SlotStatus::Missing);
            continue;
        }
        SCOPED_TRACE(processRoleName(roles[index]));
        ASSERT_EQ(child.exitCode, 0u);
        ASSERT_EQ(child.evidence.version, kVersion);
        ASSERT_EQ(child.evidence.role, roles[index]);
        ASSERT_TRUE(child.evidence.descriptorVerified);
        EXPECT_TRUE(child.evidence.debug.positiveSample);
        EXPECT_FALSE(child.evidence.debug.invalid);
        EXPECT_TRUE(child.evidence.applicationVerified);
        EXPECT_TRUE(child.evidence.applicationGone);
        EXPECT_TRUE(child.evidence.exit.guardRestored);
        EXPECT_EQ(child.evidence.exit.communication, app::CommunicationResult::Drained);
        EXPECT_EQ(child.evidence.exit.log, app::LogResult::Complete);
        EXPECT_EQ(child.evidence.exit.ipcDiagnosticLosses, 0u);
        EXPECT_TRUE(child.evidence.channels.resourcesReturned);
        EXPECT_TRUE(child.evidence.channels.localWitness);
        EXPECT_FALSE(child.evidence.channels.invalid);
        for (const auto& writes : child.evidence.writes) {
            EXPECT_EQ(writes, (std::array<unsigned, 2>{1, 1}));
        }
        if (index != 1) {
            EXPECT_EQ(child.status, LaunchStatus::Exited);
            for (const auto& stream : child.streams) {
                EXPECT_TRUE(stream.eof);
                EXPECT_TRUE(stream.exact);
                EXPECT_FALSE(stream.overflow);
                EXPECT_FALSE(stream.containsSynthetic);
            }
        }
        EXPECT_EQ(platform->writerState(roles[index]), log::WriterState::Offline);
        const auto name = sandbox.slot(roles[index], LogSlot::Current).toStdWString();
        Handle exclusive{::CreateFileW(name.c_str(), FILE_READ_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr)};
        EXPECT_TRUE(exclusive);
        exclusive.reset();
        const auto current = log::test::contents(sandbox.slot(roles[index], LogSlot::Current));
        const auto backups = log::test::contents(sandbox.slot(roles[index], LogSlot::Backup));
        EXPECT_FALSE(current.isEmpty());
        EXPECT_FALSE(containsMarker(std::string_view(current.constData(), current.size())));
        EXPECT_FALSE(containsMarker(std::string_view(backups.constData(), backups.size())));
    }
    EXPECT_TRUE(run.children[0].evidence.offscreen);
    EXPECT_TRUE(run.children[0].evidence.pluginVerified);
    const auto& host = run.children[2].evidence.channels;
    EXPECT_EQ(host.serviceStarts, absent ? 0u : 1u);
    EXPECT_EQ(host.serviceStreamsExact, !absent);
    expectEndpoint(run, 0, 0, true);
    expectEndpoint(run, 2, 0, true);
    expectEndpoint(run, 0, 1, false);
    expectEndpoint(run, 2, 2, false);
    expectEndpoint(run, 0, 2, !absent);
    expectEndpoint(run, 1, 0, false);
    expectEndpoint(run, 1, 1, !absent);
    expectEndpoint(run, 1, 2, !absent);
    expectEndpoint(run, 2, 1, !absent);
}

void expectQuery(const ChannelRun& run, unsigned index, app::QueryStep step, int present, int receiving)
{
    const auto& view = run.children[0].evidence.channels.rounds[index];
    EXPECT_EQ(view.round, index + 1);
    EXPECT_EQ(view.step, static_cast<unsigned>(step));
    EXPECT_EQ(view.present, present);
    EXPECT_EQ(view.receiving, receiving);
}

QByteArray logBytes(const Sandbox& sandbox, ProcessRole role)
{
    return log::test::contents(sandbox.slot(role, LogSlot::Backup))
        + log::test::contents(sandbox.slot(role, LogSlot::Current));
}

struct LogEvidence {
    unsigned starts{};
    unsigned opened{};
    unsigned closed{};
    unsigned rejects{};
    unsigned formatRejects{};
    unsigned unconfirmedRejects{};
    unsigned failedDisconnects{};
    unsigned pairs{};
    unsigned detailProbe{};
    std::array<unsigned, 3> counts{};
    bool valid = true;
};

bool traceField(const QString& trace) noexcept
{
    return trace.size() == 32 && trace != QString(32, QLatin1Char('0'))
        && std::all_of(trace.begin(), trace.end(), [](QChar character) {
            const auto code = character.unicode();
            return (code >= '0' && code <= '9') || (code >= 'a' && code <= 'f');
        });
}

LogEvidence examineLog(const Sandbox& sandbox, ProcessRole role)
{
    LogEvidence result;
    const auto data = logBytes(sandbox, role);
    result.valid = !data.isEmpty() && data.endsWith('\n')
        && !containsMarker(std::string_view(data.constData(), static_cast<std::size_t>(data.size())));
    std::set<std::tuple<QString, QString, QString, QString>> spans;
    const auto rows = data.split('\n');
    for (const auto& row : rows) {
        if (row.isEmpty()) {
            continue;
        }
        const auto object = QJsonDocument::fromJson(row).object();
        const auto module = object.value(QStringLiteral("module")).toString();
        const auto event = object.value(QStringLiteral("event")).toString();
        const auto outcome = object.value(QStringLiteral("result")).toString();
        if (object.isEmpty() || (module == QStringLiteral("diagnostics")
            && (event == QStringLiteral("dropped") || event == QStringLiteral("rejected") || event == QStringLiteral("storage")))) {
            result.valid = false;
        }
        if (module == QStringLiteral("ipc")) {
            result.starts += event == QStringLiteral("connect") && outcome == QStringLiteral("begin");
            result.opened += event == QStringLiteral("connect") && outcome == QStringLiteral("ok");
            result.closed += event == QStringLiteral("disconnect")
                && (outcome == QStringLiteral("stopped") || outcome == QStringLiteral("failed"));
            result.rejects += event == QStringLiteral("reject") && outcome == QStringLiteral("rejected");
            result.formatRejects += event == QStringLiteral("reject")
                && object.value(QStringLiteral("reason")) == QStringLiteral("format");
            result.unconfirmedRejects += event == QStringLiteral("reject")
                && object.value(QStringLiteral("reason")) == QStringLiteral("unconfirmed");
            result.failedDisconnects += event == QStringLiteral("disconnect") && outcome == QStringLiteral("failed");
        }
        if (event == QStringLiteral("request") || event == QStringLiteral("reply")) {
            const auto channel = object.value(QStringLiteral("channel")).toString();
            const auto initiator = object.value(QStringLiteral("initiator")).toString();
            const auto request = object.value(QStringLiteral("requestId")).toString();
            const auto span = object.value(QStringLiteral("span")).toString();
            const auto trace = object.value(QStringLiteral("traceId")).toString();
            const auto key = std::make_tuple(channel, request, span, trace);
            result.valid &= module == QStringLiteral("ipc") && outcome == QStringLiteral("ok")
                && (channel == QStringLiteral("Management") || channel == QStringLiteral("Settings"))
                && initiator == QStringLiteral("Widget") && request.toULongLong() > 0 && span.toULongLong() > 0
                && traceField(trace);
            if (event == QStringLiteral("request")) {
                result.valid &= spans.insert(key).second;
            } else {
                result.valid &= spans.erase(key) == 1;
            }
            ++result.pairs;
        } else {
            result.valid &= !object.contains(QStringLiteral("requestId")) && !object.contains(QStringLiteral("traceId"));
        }
        if (module == QStringLiteral("diagnostics.qt") && event == QStringLiteral("info")) {
            result.detailProbe += object.value(QStringLiteral("count")).toInt();
        }
        if (module == QStringLiteral("detail")) {
            constexpr std::array names{"frames", "heartbeats", "mappings"};
            for (std::size_t index = 0; index < names.size(); ++index) {
                if (event == QLatin1String(names[index])) {
                    result.counts[index] += object.value(QStringLiteral("count")).toInt();
                    result.valid &= !object.contains(QStringLiteral("span"));
                }
            }
        }
    }
    return result;
}

log::FaultReport reportFor(const Sandbox& sandbox)
{
    log::LogReader reader(sandbox.platform());
    return reader.faultReport(log::RoleSet::all());
}

const log::RequestGroup* settingsGroup(const log::FaultReport& report)
{
    const auto result = std::find_if(report.requests.begin(), report.requests.end(), [](const log::RequestGroup& group) {
        return group.channel == log::ChannelTag::Settings;
    });
    return result == report.requests.end() ? nullptr : &*result;
}

void expectPairs(const Sandbox& sandbox)
{
    const auto report = reportFor(sandbox);
    ASSERT_EQ(report.status, log::ReadStatus::Ready);
    ASSERT_FALSE(report.incomplete);
    ASSERT_EQ(report.requests.size(), 2u);
    std::set<log::TraceId> traces;
    std::set<std::uint64_t> widgetSpans;
    for (const auto& group : report.requests) {
        ASSERT_TRUE(group.confirmed);
        ASSERT_EQ(group.segments.size(), 2u);
        ASSERT_TRUE(group.segments.front().records.front().event.request);
        const auto trace = group.segments.front().records.front().event.request->traceId;
        EXPECT_TRUE(trace != log::TraceId{});
        EXPECT_TRUE(traces.insert(trace).second);
        for (const auto& segment : group.segments) {
            if (segment.role == ProcessRole::Widget) {
                EXPECT_TRUE(widgetSpans.insert(segment.span).second);
            }
            ASSERT_EQ(segment.records.size(), 2u);
            EXPECT_LT(segment.records[0].sequence, segment.records[1].sequence);
            EXPECT_EQ(segment.records[0].event.kind, log::EventKind::IpcRequest);
            EXPECT_EQ(segment.records[1].event.kind, log::EventKind::IpcReply);
            for (const auto& row : segment.records) {
                ASSERT_TRUE(row.event.request);
                EXPECT_TRUE(row.event.request->traceId == trace);
                EXPECT_EQ(row.event.request->span, segment.span);
                EXPECT_EQ(row.event.request->requestId, group.requestId);
            }
        }
    }
    constexpr std::array expectedRows{4u, 2u, 2u};
    constexpr std::array expectedConnections{2u, 2u, 2u};
    for (std::size_t index = 0; index < roles.size(); ++index) {
        const auto rows = examineLog(sandbox, roles[index]);
        EXPECT_TRUE(rows.valid);
        EXPECT_EQ(rows.pairs, expectedRows[index]);
        EXPECT_EQ(rows.starts, expectedConnections[index]);
        EXPECT_EQ(rows.opened, expectedConnections[index]);
        EXPECT_EQ(rows.closed, expectedConnections[index]);
    }
}

bool writeLog(const Sandbox& destination, ProcessRole role, const QByteArray& bytes)
{
    return log::test::writeContents(destination.slot(role, LogSlot::Current), bytes);
}

enum class Damage { MissingReply, DoubleReply, ExtraRun, ReusedTrace, MissingTrace, ZeroTrace };

QByteArray damageService(QByteArray service, Damage damage)
{
    auto rows = service.split('\n');
    QByteArray replacement;
    QByteArray requestRow;
    QByteArray replyRow;
    QString extraSequence;
    for (const auto& line : rows) {
        if (line.isEmpty()) {
            continue;
        }
        auto row = QJsonDocument::fromJson(line).object();
        extraSequence = QString::number(row.value(QStringLiteral("seq")).toString().toULongLong() + 1);
        if (row.value(QStringLiteral("channel")) == QStringLiteral("Settings")) {
            if (row.value(QStringLiteral("event")) == QStringLiteral("request")) {
                requestRow = line;
            } else {
                replyRow = line;
                if (damage == Damage::MissingReply) {
                    continue;
                }
                if (damage == Damage::ZeroTrace) {
                    row.insert(QStringLiteral("traceId"), QString(32, QLatin1Char('0')));
                }
                if (damage == Damage::MissingTrace) {
                    row.remove(QStringLiteral("traceId"));
                }
            }
        }
        replacement += QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
    }
    if (damage == Damage::DoubleReply) {
        auto repeated = QJsonDocument::fromJson(replyRow).object();
        repeated.insert(QStringLiteral("seq"), extraSequence);
        replacement += QJsonDocument(repeated).toJson(QJsonDocument::Compact) + '\n';
    } else if (damage == Damage::ExtraRun || damage == Damage::ReusedTrace) {
        for (const auto& original : {requestRow, replyRow}) {
            auto copied = QJsonDocument::fromJson(original).object();
            const auto run = copied.value(QStringLiteral("runId")).toString().toULongLong();
            copied.insert(QStringLiteral("runId"), run == 1 ? QStringLiteral("2") : QStringLiteral("1"));
            if (damage == Damage::ReusedTrace) {
                const auto id = copied.value(QStringLiteral("requestId")).toString().toULongLong();
                copied.insert(QStringLiteral("requestId"), QString::number(id + 1));
            }
            replacement += QJsonDocument(copied).toJson(QJsonDocument::Compact) + '\n';
        }
    }
    return replacement;
}

TEST(ProcessChannels, BackgroundQueries)
{
    Sandbox sandbox;
    const auto run = runChannels(ChannelScenario::Normal, sandbox);
    ASSERT_NO_FATAL_FAILURE(expectRun(run, sandbox));
    expectQuery(run, 0, app::QueryStep::Complete, 1, 0);
    const auto& widget = run.children[0].evidence.channels;
    EXPECT_EQ(widget.completedQueries, 1u);
    EXPECT_EQ(widget.submittedQueries, 1u);
    EXPECT_EQ(widget.pulses, 1u);
    EXPECT_TRUE(widget.pulseOnMain);
    EXPECT_EQ(widget.requests[0], (std::array<unsigned, 3>{1, 0, 0}));
    EXPECT_EQ(widget.requests[2], (std::array<unsigned, 3>{1, 0, 0}));
}

TEST(ProcessChannels, StopBeforeOpen)
{
    constexpr std::array cases{ChannelScenario::ProcessStopFirst, ChannelScenario::RuntimeStopFirst,
                               ChannelScenario::ProcessStopAfterHealth, ChannelScenario::RuntimeStopAfterHealth,
                               ChannelScenario::StopAfterAdmission};
    const auto deadline = Clock::now() + std::chrono::seconds{40};
    for (const auto scenario : cases) {
        SCOPED_TRACE(static_cast<unsigned>(scenario));
        Sandbox sandbox;
        const auto run = runChannels(scenario, sandbox, deadline);
        ASSERT_TRUE(run.finished) << "Checkpoint " << run.checkpoint;
        ASSERT_TRUE(run.jobEmpty);
        EXPECT_TRUE(run.namesReusable);
        const auto& watchdog = run.children[2];
        ASSERT_EQ(watchdog.exitCode, DWORD{0});
        EXPECT_TRUE(watchdog.evidence.descriptorVerified);
        EXPECT_TRUE(watchdog.evidence.exit.guardRestored);
        EXPECT_TRUE(watchdog.evidence.channels.resourcesReturned);
        EXPECT_FALSE(watchdog.evidence.channels.invalid);
        for (const auto& stream : watchdog.streams) {
            EXPECT_TRUE(stream.eof && stream.exact);
        }
        const auto& probe = watchdog.evidence.channels.stopOpen;
        EXPECT_TRUE(probe.completed);
        EXPECT_EQ(probe.identityChecks, 1u);
        EXPECT_EQ(probe.queries, 0u);
        const auto runtimeStop = scenario == ChannelScenario::RuntimeStopFirst || scenario == ChannelScenario::RuntimeStopAfterHealth;
        EXPECT_EQ(probe.runtimeStopOnly, runtimeStop);
        EXPECT_EQ(probe.processStopOnly, !runtimeStop);

        const auto earlierHealth = stopProbeHasHealth(scenario);
        const std::array<unsigned, 4> health = earlierHealth ? std::array<unsigned, 4>{1, 1, 1, 1}
                                                           : std::array<unsigned, 4>{};
        EXPECT_EQ(probe.health, health);
        EXPECT_EQ(probe.availability, earlierHealth ? 1u : 0u);
        EXPECT_EQ(watchdog.evidence.channels.serviceStarts, earlierHealth ? 1u : 0u);
        if (earlierHealth) {
            EXPECT_EQ(run.children[1].exitCode, DWORD{0});
            EXPECT_TRUE(watchdog.evidence.channels.serviceStreamsExact);
        }
        if (scenario == ChannelScenario::StopAfterAdmission) {
            EXPECT_EQ(probe.submitResult, static_cast<unsigned>(ipc::SubmitResult::Queued));
            EXPECT_EQ(probe.management, (std::array<unsigned, 4>{1, 0, 1, 1}));
        } else {
            EXPECT_EQ(probe.submitResult, static_cast<unsigned>(ipc::SubmitResult::Closing));
            EXPECT_EQ(probe.nativeOpens, 0u);
            EXPECT_EQ(probe.management, (std::array<unsigned, 4>{}));
        }
    }
}

TEST(ProcessChannels, ConfirmedAbsent)
{
    Sandbox sandbox;
    const auto run = runChannels(ChannelScenario::Absent, sandbox);
    ASSERT_NO_FATAL_FAILURE(expectRun(run, sandbox, true));
    expectQuery(run, 0, app::QueryStep::Complete, 0, -1);
    const auto& widget = run.children[0].evidence.channels;
    EXPECT_EQ(widget.completedQueries, 1u);
    EXPECT_EQ(widget.submittedQueries, 1u);
    EXPECT_EQ(widget.pulses, 0u);
    EXPECT_EQ(widget.requests[0], (std::array<unsigned, 3>{1, 0, 0}));
    EXPECT_EQ(widget.requests[2], (std::array<unsigned, 3>{0, 0, 0}));
}

TEST(ProcessChannels, BusinessState)
{
    Sandbox sandbox;
    const auto run = runChannels(ChannelScenario::Business, sandbox);
    ASSERT_NO_FATAL_FAILURE(expectRun(run, sandbox));
    expectQuery(run, 0, app::QueryStep::Complete, 1, 0);
    expectQuery(run, 1, app::QueryStep::Complete, 1, 1);
    expectQuery(run, 2, app::QueryStep::Complete, 1, 0);
    const auto& widget = run.children[0].evidence.channels;
    EXPECT_EQ(widget.completedQueries, 3u);
    EXPECT_EQ(widget.submittedQueries, 3u);
    EXPECT_EQ(widget.requests[0], (std::array<unsigned, 3>{3, 0, 0}));
    EXPECT_EQ(widget.requests[2], (std::array<unsigned, 3>{3, 0, 0}));
    EXPECT_EQ(run.children[1].evidence.channels.stateChanges, 2u);
}

TEST(ProcessPrivacy, RequestPairs)
{
    Sandbox sandbox;
    const auto run = runChannels(ChannelScenario::Normal, sandbox);
    ASSERT_NO_FATAL_FAILURE(expectRun(run, sandbox));
    ASSERT_NO_FATAL_FAILURE(expectPairs(sandbox));
    constexpr std::array cases{Damage::MissingReply, Damage::DoubleReply, Damage::ExtraRun,
                               Damage::ReusedTrace, Damage::MissingTrace, Damage::ZeroTrace};
    for (const auto damage : cases) {
        SCOPED_TRACE(static_cast<unsigned>(damage));
        Sandbox copy;
        ASSERT_TRUE(writeLog(copy, ProcessRole::Widget, logBytes(sandbox, ProcessRole::Widget)));
        ASSERT_TRUE(writeLog(copy, ProcessRole::Service, damageService(logBytes(sandbox, ProcessRole::Service), damage)));
        const auto report = reportFor(copy);
        const auto* settings = settingsGroup(report);
        ASSERT_TRUE(settings);
        EXPECT_FALSE(settings->confirmed);
    }
}

TEST(ProcessPrivacy, RejectedFrame)
{
    Sandbox sandbox;
    const auto run = runChannels(ChannelScenario::Rejected, sandbox);
    ASSERT_NO_FATAL_FAILURE(expectRun(run, sandbox));
    expectQuery(run, 0, app::QueryStep::Settings, 1, -1);
    EXPECT_TRUE(run.children[1].evidence.channels.rejectedFrame);
    const auto& widget = run.children[0].evidence.channels;
    EXPECT_EQ(widget.completedQueries, 1u);
    EXPECT_EQ(widget.requests[2], (std::array<unsigned, 3>{0, 0, 1}));
    const auto rows = examineLog(sandbox, ProcessRole::Widget);
    EXPECT_TRUE(rows.valid);
    EXPECT_EQ(rows.rejects, 2u);
    EXPECT_EQ(rows.formatRejects, 1u);
    EXPECT_EQ(rows.unconfirmedRejects, 1u);
    EXPECT_EQ(rows.failedDisconnects, 1u);
    EXPECT_EQ(rows.pairs, 3u);
    EXPECT_EQ(rows.closed, 2u);
    const auto report = reportFor(sandbox);
    const auto* settings = settingsGroup(report);
    ASSERT_TRUE(settings);
    EXPECT_FALSE(settings->confirmed);
}

TEST(ProcessPrivacy, CrossedConnections)
{
    Sandbox first;
    Sandbox second;
    const auto one = runChannels(ChannelScenario::TraceFirst, first);
    ASSERT_NO_FATAL_FAILURE(expectRun(one, first));
    ASSERT_NO_FATAL_FAILURE(expectPairs(first));
    const auto two = runChannels(ChannelScenario::TraceSecond, second);
    ASSERT_NO_FATAL_FAILURE(expectRun(two, second));
    ASSERT_NO_FATAL_FAILURE(expectPairs(second));
    Sandbox crossed;
    ASSERT_TRUE(writeLog(crossed, ProcessRole::Widget, logBytes(first, ProcessRole::Widget)));
    ASSERT_TRUE(writeLog(crossed, ProcessRole::Service, logBytes(second, ProcessRole::Service)));
    const auto report = reportFor(crossed);
    ASSERT_EQ(report.status, log::ReadStatus::Ready);
    ASSERT_FALSE(report.incomplete);
    const auto* settings = settingsGroup(report);
    ASSERT_TRUE(settings);
    ASSERT_EQ(settings->segments.size(), 2u);
    EXPECT_FALSE(settings->confirmed);
    ASSERT_EQ(settings->segments[0].records.size(), 2u);
    ASSERT_EQ(settings->segments[1].records.size(), 2u);
    EXPECT_TRUE(settings->segments[0].records[0].event.request->traceId
                != settings->segments[1].records[0].event.request->traceId);
    ASSERT_TRUE(writeLog(crossed, ProcessRole::Widget, logBytes(first, ProcessRole::Widget) + logBytes(second, ProcessRole::Widget)));
    ASSERT_TRUE(writeLog(crossed, ProcessRole::Service, logBytes(first, ProcessRole::Service) + logBytes(second, ProcessRole::Service)));
    const auto duplicate = reportFor(crossed);
    ASSERT_EQ(duplicate.status, log::ReadStatus::Ready);
    ASSERT_FALSE(duplicate.incomplete);
    settings = settingsGroup(duplicate);
    ASSERT_TRUE(settings);
    EXPECT_EQ(settings->segments.size(), 4u);
    EXPECT_FALSE(settings->confirmed);
    ASSERT_TRUE(writeLog(crossed, ProcessRole::Widget, logBytes(first, ProcessRole::Widget)));
    ASSERT_TRUE(writeLog(crossed, ProcessRole::Service, logBytes(first, ProcessRole::Service)));
    const auto restored = reportFor(crossed);
    settings = settingsGroup(restored);
    ASSERT_TRUE(settings);
    EXPECT_TRUE(settings->confirmed);
}

TEST(ProcessPrivacy, QueryDetailCounts)
{
    Sandbox sandbox;
    const auto run = runChannels(ChannelScenario::Detailed, sandbox);
    ASSERT_NO_FATAL_FAILURE(expectRun(run, sandbox));
    ASSERT_NO_FATAL_FAILURE(expectPairs(sandbox));
    for (std::size_t index = 0; index < roles.size(); ++index) {
        const auto rows = examineLog(sandbox, roles[index]);
        EXPECT_EQ(run.children[index].evidence.channels.detailProbes, 2u);
        EXPECT_GE(rows.detailProbe, 1u);
        EXPECT_EQ(rows.counts, (std::array<unsigned, 3>{0, 0, 0}));
    }
}

} // namespace
} // namespace motedeck::process::test
