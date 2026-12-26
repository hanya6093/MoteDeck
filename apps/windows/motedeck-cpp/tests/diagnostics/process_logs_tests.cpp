#include "fixtures.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QUuid>

#include "common/diagnostics/log_writer.h"
#include "common/diagnostics/qt_log_bridge.h"

namespace motedeck::diagnostics::test {
namespace {

using R = ProcessRole;
using K = EventKind;
using L = LogSlot;

struct ContractExample {
    K kind;
    const char* module;
    const char* label;
    Result result;
    const char* resultName;
    const char* level;
    std::optional<Reason> reason;
    const char* reasonName;
};

std::vector<QJsonObject> objects(const QByteArray& bytes)
{
    std::vector<QJsonObject> records;
    for (const auto& line : bytes.split('\n')) {
        if (!line.isEmpty()) {
            records.push_back(QJsonDocument::fromJson(line).object());
        }
    }
    return records;
}

bool named(const QJsonObject& object, const char* module, const char* label)
{
    return object.value(QStringLiteral("module")).toString() == QLatin1String(module)
        && object.value(QStringLiteral("event")).toString() == QLatin1String(label);
}

Event recovery(K kind, Result result, Certainty certainty)
{
    auto entry = event(kind, result);
    entry.fault = FaultFacts{R::Receiver, Stage::Device, certainty, {}, {}, {}, {}, {}};
    return entry;
}

TraceId trace(std::uint8_t id)
{
    TraceId value{0x1a, 0xb2};
    value.back() = id;
    return value;
}

bool hasEvent(const QByteArray& bytes, const char* module, const char* label)
{
    const auto lines = objects(bytes);
    for (const auto& line : lines) {
        if (named(line, module, label)) {
            return true;
        }
    }
    return false;
}

void checkManifestShape(const QJsonObject& manifest)
{
    QStringList fields{QStringLiteral("files"), QStringLiteral("flush"), QStringLiteral("includes_configuration"),
                       QStringLiteral("includes_recordings"), QStringLiteral("incomplete"), QStringLiteral("schema_version"),
                       QStringLiteral("snapshot_attempts"), QStringLiteral("snapshot_stable")};
    EXPECT_EQ(manifest.size(), fields.size());
    for (const auto& key : fields) {
        EXPECT_TRUE(manifest.contains(key));
    }
    EXPECT_EQ(manifest.value(QStringLiteral("schema_version")).toInt(), 1);
    EXPECT_TRUE(manifest.value(QStringLiteral("includes_configuration")).isBool());
    EXPECT_TRUE(manifest.value(QStringLiteral("includes_recordings")).isBool());
    EXPECT_FALSE(manifest.value(QStringLiteral("includes_configuration")).toBool());
    EXPECT_FALSE(manifest.value(QStringLiteral("includes_recordings")).toBool());
    const auto members = manifest.value(QStringLiteral("files")).toArray();
    const QStringList slotFields{QStringLiteral("bytes"), QStringLiteral("changed"), QStringLiteral("discarded_lines"),
                                 QStringLiteral("name"), QStringLiteral("status"), QStringLiteral("truncated")};
    for (const auto& entry : members) {
        const auto row = entry.toObject();
        EXPECT_EQ(row.size(), slotFields.size());
        for (const auto& key : slotFields) {
            EXPECT_TRUE(row.contains(key));
        }
        EXPECT_TRUE(row.value(QStringLiteral("truncated")).isBool());
        EXPECT_FALSE(row.value(QStringLiteral("truncated")).toBool());
        EXPECT_TRUE(row.value(QStringLiteral("changed")).isBool());
        EXPECT_FALSE(row.value(QStringLiteral("changed")).toBool());
        EXPECT_EQ(row.value(QStringLiteral("discarded_lines")).toInt(-1), 0);
    }
}

QByteArray synthetic(const char* tag)
{
    return QByteArray(tag) + QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
}

std::vector<QByteArray> syntheticPrivateValues()
{
    return {
        synthetic("02:AE:01:CE:12:AB-"), synthetic("\\\\?\\HID#mock\""),
        synthetic("test-credential="), synthetic("Z:\\imaginary user\\"),
        synthetic("opaque-message: "), synthetic("keyboard/mock-draft\n"),
        synthetic("recovery-record/"), synthetic("audio-signed-frame/"),
        synthetic("fictional-recognition: "),
    };
}

unsigned matchesPrivateValues(const QByteArray& bytes, const std::vector<QByteArray>& privateValues)
{
    unsigned hits = 0;
    for (const auto& value : privateValues) {
        const auto escapedValue = QJsonDocument{QJsonArray{QString::fromLatin1(value)}}.toJson(QJsonDocument::Compact);
        const auto escaped = escapedValue.mid(2, escapedValue.size() - 4);
        hits += bytes.contains(value) || bytes.contains(escaped) || bytes.contains(value.toBase64())
            || bytes.contains(value.toHex()) ? 1 : 0;
    }
    return hits;
}

bool canOpenExclusively(const QString& path)
{
    const auto spelling = QDir::toNativeSeparators(path).toStdWString();
    native::Handle file{::CreateFileW(spelling.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    return static_cast<bool>(file);
}

class ReceiptRecorder final : public FlushCoordinator {
public:
    explicit ReceiptRecorder(const ProcessLog& log) : local_(log) {}

    std::optional<WriterIdentity> currentWriter(ProcessRole role) override
    {
        return local_.currentWriter(role);
    }

    FlushAttempt flushForSnapshot(const WriterIdentity& writer, const SnapshotFlushContext& context) override
    {
        auto attempt = local_.flushForSnapshot(writer, context);
        observed.push_back(attempt);
        return attempt;
    }

    std::vector<FlushAttempt> observed;

private:
    LocalFlushCoordinator local_;
};

TEST(ProcessLogs, EventContract)
{
    constexpr ContractExample examples[]{
        {K::ProcessStart, "process", "start", Result::Begin, "begin", "info", {}, ""},
        {K::ConfigCommit, "config", "commit", Result::Failed, "failed", "error", Reason::Io, "io"},
        {K::Translation, "resources", "translation", Result::Skipped, "skipped", "warning", Reason::Unavailable, "unavailable"},
        {K::IpcReject, "ipc", "reject", Result::Rejected, "rejected", "warning", Reason::Identity, "identity"},
        {K::DeviceSwitch, "device", "switch", Result::Cancelled, "cancelled", "info", {}, ""},
        {K::InputRelease, "input", "release", Result::Ok, "ok", "info", {}, ""},
        {K::QtWarning, "diagnostics.qt", "warning", Result::Degraded, "degraded", "warning", Reason::Unknown, "unknown"},
        {K::Export, "diagnostics", "export", Result::Ok, "ok", "info", {}, ""},
    };
    const auto large = std::numeric_limits<std::uint64_t>::max();
    unsigned index = 0;
    constexpr std::array<const char*, 4> roles{"Widget", "Service", "Receiver", "Watchdog"};
    for (const auto role : kProcessRoles) {
        SCOPED_TRACE(index);
        for (const auto& example : examples) {
            auto submitted = event(example.kind, example.result);
            submitted.reason = example.reason;
            if (example.result == Result::Failed) {
                submitted.errorCode = 0xffffffffu;
            }
            const auto line = encoded(role, submitted, 1, large);
            ASSERT_FALSE(line.isEmpty());
            ASSERT_TRUE(line.endsWith('\n'));
            const auto record = QJsonDocument::fromJson(line).object();
            EXPECT_EQ(record.value(QStringLiteral("v")).toInt(), 1);
            EXPECT_TRUE(record.value(QStringLiteral("time")).toString() == QStringLiteral("2025-06-15T15:06:40.123Z"));
            EXPECT_TRUE(record.value(QStringLiteral("role")).toString() == QLatin1String(roles[index]));
            EXPECT_TRUE(record.value(QStringLiteral("runId")).toString() == QStringLiteral("18446744073709551615"));
            EXPECT_TRUE(record.value(QStringLiteral("seq")).toString() == QStringLiteral("1"));
            EXPECT_TRUE(named(record, example.module, example.label));
            EXPECT_TRUE(record.value(QStringLiteral("level")).toString() == QLatin1String(example.level));
            EXPECT_TRUE(record.value(QStringLiteral("result")).toString() == QLatin1String(example.resultName));
            EXPECT_EQ(record.contains(QStringLiteral("reason")), example.reason.has_value());
            EXPECT_TRUE(record.value(QStringLiteral("reason")).toString() == QLatin1String(example.reasonName));
            EXPECT_EQ(record.contains(QStringLiteral("errorCode")), submitted.errorCode.has_value());
            if (submitted.errorCode) {
                EXPECT_EQ(record.value(QStringLiteral("errorCode")).toDouble(), 4294967295.0);
            }
            EXPECT_FALSE(record.contains(QStringLiteral("requestId")));
            const auto decoded = detail::decodeRecord(line.toStdString(), role);
            ASSERT_TRUE(decoded);
            EXPECT_EQ(decoded->event.kind, example.kind);
            EXPECT_EQ(decoded->position.runId, large);
        }
        ++index;
    }

    auto failure = event(K::ConfigCommit, Result::Failed);
    EXPECT_FALSE(detail::validateSubmission(R::Service, failure));
    auto arbitrary = event(static_cast<K>(255));
    EXPECT_FALSE(detail::validateSubmission(R::Widget, arbitrary));
    EXPECT_FALSE(detail::validateSubmission(static_cast<R>(255), event(K::ProcessStart)));
    auto statistic = event(K::Heartbeats);
    statistic.count = 0;
    EXPECT_FALSE(detail::validateSubmission(R::Receiver, statistic));
    auto line = encoded(R::Widget, event(K::ProcessStart), 1);
    line.insert(1, "\"v\":1,");
    EXPECT_FALSE(detail::decodeRecord(line.toStdString(), R::Widget));

    const RequestRef settings{ChannelTag::Settings, R::Widget, 4, 11, trace(2)};
    auto configuration = event(K::ConfigCommit);
    configuration.request = settings;
    EXPECT_TRUE(detail::validateSubmission(R::Service, configuration));
    EXPECT_FALSE(detail::validateSubmission(R::Receiver, configuration));
    configuration.kind = K::ConfigVerify;
    EXPECT_FALSE(detail::validateSubmission(R::Service, configuration));
    auto device = event(K::DeviceSelect);
    device.request = settings;
    EXPECT_TRUE(detail::validateSubmission(R::Service, device));
    device.kind = K::InputDispatch;
    EXPECT_FALSE(detail::validateSubmission(R::Service, device));
    auto cleanup = event(K::ProcessCleanup);
    EXPECT_FALSE(detail::validateSubmission(R::Service, cleanup));
    cleanup.stage = Stage::Cleanup;
    EXPECT_TRUE(detail::validateSubmission(R::Service, cleanup));
    cleanup.kind = K::ProcessExit;
    EXPECT_FALSE(detail::validateSubmission(R::Service, cleanup));

    constexpr std::array<std::array<bool, 2>, 4> expectedRoles{{
        {false, false}, {false, true}, {false, false}, {true, true}
    }};
    auto fact = recovery(K::Fault, Result::Failed, Certainty::Confirmed);
    fact.reason = Reason::Io;
    for (std::size_t reporter = 0; reporter < kProcessRoles.size(); ++reporter) {
        constexpr std::array targets{R::Service, R::Receiver};
        for (std::size_t target = 0; target < targets.size(); ++target) {
            fact.fault->subject = targets[target];
            EXPECT_EQ(detail::validateSubmission(kProcessRoles[reporter], fact), expectedRoles[reporter][target]);
        }
    }
    fact.kind = K::Retry;
    fact.result = Result::Retry;
    EXPECT_FALSE(detail::validateSubmission(R::Watchdog, fact));
    fact.fault->attempt = 1;
    EXPECT_FALSE(detail::validateSubmission(R::Watchdog, fact));
    fact.fault->retryDelayMs = 50;
    EXPECT_TRUE(detail::validateSubmission(R::Watchdog, fact));
    fact.kind = K::Halt;
    fact.result = Result::Failed;
    EXPECT_FALSE(detail::validateSubmission(R::Watchdog, fact));
    fact.fault->retryDelayMs.reset();
    EXPECT_TRUE(detail::validateSubmission(R::Watchdog, fact));
}

TEST(ProcessLogs, Correlation)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    struct Direction {
        ChannelTag channel;
        R initiator;
        R receiver;
        std::uint64_t id;
    };
    constexpr std::array directions{
        Direction{ChannelTag::Settings, R::Widget, R::Service, 7},
        Direction{ChannelTag::Management, R::Widget, R::Watchdog, 8},
        Direction{ChannelTag::ServiceHealth, R::Service, R::Watchdog, 9},
        Direction{ChannelTag::ReceiverControl, R::Service, R::Receiver, 10}
    };
    std::array<QByteArray, 4> bytes;
    std::array<std::uint64_t, 4> sequence{};
    for (const auto& direction : directions) {
        for (const auto role : {direction.initiator, direction.receiver}) {
            const auto index = static_cast<std::size_t>(role);
            for (const auto kind : {K::IpcRequest, K::IpcReply}) {
                auto message = event(kind);
                message.request = RequestRef{direction.channel, direction.initiator, direction.id, direction.id + index,
                                             trace(static_cast<std::uint8_t>(direction.id))};
                ASSERT_TRUE(detail::validateSubmission(role, message));
                bytes[index] += encoded(role, message, ++sequence[index], 17 + index);
            }
        }
    }
    auto handoff = event(K::IpcHandoff);
    handoff.request = RequestRef{ChannelTag::ReceiverControl, R::Service, 10, 11, trace(10)};
    handoff.parentRequest = RequestRef{ChannelTag::Settings, R::Widget, 7, 8, trace(7)};
    bytes[1] += encoded(R::Service, handoff, ++sequence[1], 18);
    ASSERT_TRUE(detail::validateSubmission(R::Service, handoff));
    EXPECT_FALSE(detail::validateSubmission(R::Watchdog, handoff));
    auto rejected = event(K::IpcReject, Result::Rejected);
    rejected.reason = Reason::Stale;
    rejected.request = handoff.request;
    EXPECT_FALSE(detail::validateSubmission(R::Service, rejected));
    rejected.request.reset();
    EXPECT_TRUE(detail::validateSubmission(R::Service, rejected));
    auto ready = event(K::IpcConnect);
    ready.request = handoff.request;
    EXPECT_FALSE(detail::validateSubmission(R::Service, ready));
    ready.request.reset();
    EXPECT_TRUE(detail::validateSubmission(R::Service, ready));
    auto health = event(K::Heartbeats);
    health.count = 1;
    health.request = RequestRef{ChannelTag::ReceiverHealth, R::Receiver, 2, 5};
    EXPECT_FALSE(detail::validateSubmission(R::Receiver, health));
    health.request.reset();
    EXPECT_TRUE(detail::validateSubmission(R::Receiver, health));
    for (const auto entry : {ready, health, rejected}) {
        const auto object = QJsonDocument::fromJson(encoded(R::Service, entry, 1)).object();
        EXPECT_FALSE(object.isEmpty());
        EXPECT_FALSE(object.contains(QStringLiteral("channel")));
        EXPECT_FALSE(object.contains(QStringLiteral("requestId")));
        EXPECT_FALSE(object.contains(QStringLiteral("span")));
    }
    for (const auto role : kProcessRoles) {
        ASSERT_TRUE(writeContents(sandbox.slot(role, L::Current), bytes[static_cast<std::size_t>(role)]));
    }
    LogReader reader{sandbox.platform()};
    auto report = reader.faultReport(RoleSet::all());
    ASSERT_EQ(report.status, ReadStatus::Ready);
    EXPECT_FALSE(report.incomplete);
    ASSERT_EQ(report.requests.size(), directions.size());
    for (const auto& request : report.requests) {
        EXPECT_TRUE(request.confirmed);
        EXPECT_EQ(request.segments.size(), 2u);
    }
    ASSERT_EQ(report.handoffs.size(), 1u);
    EXPECT_TRUE(report.handoffs.front().confirmed);

    auto mismatched = bytes[1];
    const QByteArray commonTrace("1ab20000000000000000000000000007");
    const QByteArray otherTrace("1ab20000000000000000000000000097");
    ASSERT_TRUE(mismatched.contains(commonTrace));
    mismatched.replace(commonTrace, otherTrace);
    ASSERT_TRUE(writeContents(sandbox.slot(R::Service, L::Current), mismatched));
    report = reader.faultReport(RoleSet::all());
    for (const auto& request : report.requests) {
        if (request.channel == ChannelTag::Settings) {
            EXPECT_FALSE(request.confirmed);
            EXPECT_EQ(request.segments.size(), 2u);
        }
    }
    EXPECT_FALSE(report.handoffs.front().confirmed);
    ASSERT_TRUE(writeContents(sandbox.slot(R::Service, L::Current), bytes[1]));

    auto newRequest = event(K::IpcRequest);
    newRequest.request = RequestRef{ChannelTag::Settings, R::Widget, 7, 33, trace(77)};
    bytes[0] += encoded(R::Widget, newRequest, 1, 99);
    newRequest.kind = K::IpcReply;
    bytes[0] += encoded(R::Widget, newRequest, 2, 99);
    ASSERT_TRUE(writeContents(sandbox.slot(R::Widget, L::Current), bytes[0]));
    report = reader.faultReport(RoleSet::all());
    for (const auto& request : report.requests) {
        if (request.channel == ChannelTag::Settings) {
            EXPECT_FALSE(request.confirmed);
            EXPECT_EQ(request.segments.size(), 3u);
        }
    }
}

TEST(ProcessLogs, FourRoles)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    std::array<QProcess, 4> children;
    for (std::size_t index = 0; index < children.size(); ++index) {
        children[index].start(QCoreApplication::applicationFilePath(),
                              {QStringLiteral("--role-log-fixture"), sandbox.base(), sandbox.prefix(),
                               QString::number(static_cast<unsigned>(index))});
        ASSERT_TRUE(children[index].waitForStarted(3000));
    }
    for (std::size_t index = 0; index < children.size(); ++index) {
        auto& child = children[index];
        SCOPED_TRACE(index);
        ASSERT_TRUE(child.canReadLine() || child.waitForReadyRead(4000)) << child.exitCode();
        EXPECT_TRUE(child.readLine().trimmed() == "ready");
        EXPECT_EQ(child.state(), QProcess::Running);
    }
    for (auto& child : children) {
        ASSERT_EQ(child.write("begin\n"), 6);
        child.closeWriteChannel();
    }
    constexpr std::array flow{
        "start", "load", "translation", "common_style", "light_style", "dark_style", "select",
        "connect", "receive", "map", "cancel", "release", "stop", "exit"
    };
    for (std::size_t index = 0; index < children.size(); ++index) {
        auto& child = children[index];
        SCOPED_TRACE(index);
        ASSERT_TRUE(child.state() == QProcess::NotRunning || child.waitForFinished(4000));
        ASSERT_EQ(child.exitStatus(), QProcess::NormalExit);
        ASSERT_EQ(child.exitCode(), 0);
        const auto path = sandbox.slot(kProcessRoles[index], L::Current);
        const auto written = objects(contents(path));
        ASSERT_EQ(written.size(), flow.size());
        for (std::size_t row = 0; row < written.size(); ++row) {
            const auto roleName = processRoleName(kProcessRoles[index]);
            EXPECT_TRUE(written[row].value(QStringLiteral("role")).toString()
                        == QString::fromLatin1(roleName.data(), static_cast<int>(roleName.size())));
            EXPECT_TRUE(written[row].value(QStringLiteral("event")).toString() == QLatin1String(flow[row]));
            EXPECT_EQ(written[row].value(QStringLiteral("seq")).toString().toUInt(), row + 1);
        }
        EXPECT_TRUE(canOpenExclusively(path));
    }
}

TEST(ProcessLogs, DetailAndClose)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    EventSink late;
    {
        ManagedLog writer{R::Service, sandbox.platform()};
        ASSERT_EQ(writer.start(), StartResult::Started);
        late = writer.sink();
        auto frames = event(K::Frames);
        frames.count = 4;
        EXPECT_EQ(late.trySubmit(frames), SubmitResult::Suppressed);
        EXPECT_EQ(late.trySubmit(event(K::ProcessStart, Result::Begin)), SubmitResult::Accepted);
        writer.setDetailed(true);
        EXPECT_EQ(late.trySubmit(frames), SubmitResult::Accepted);
        EXPECT_EQ(late.trySubmit(frames), SubmitResult::Accepted);
        ASSERT_EQ(writer.flush(), FlushResult::Complete);
        writer.setDetailed(false);
        EXPECT_EQ(late.trySubmit(frames), SubmitResult::Suppressed);
        auto warning = event(K::QtWarning, Result::Degraded);
        warning.reason = Reason::Unknown;
        EXPECT_EQ(late.trySubmit(warning), SubmitResult::Accepted);
        auto cleanup = event(K::ProcessCleanup);
        cleanup.stage = Stage::Cleanup;
        EXPECT_EQ(late.trySubmit(cleanup), SubmitResult::Accepted);
        EXPECT_EQ(late.trySubmit(event(K::ProcessExit)), SubmitResult::Accepted);
        ASSERT_EQ(writer.close(), FlushResult::Complete);
        EXPECT_EQ(writer.close(), FlushResult::Complete);
        EXPECT_EQ(writer.flush(), FlushResult::Closed);
    }
    EXPECT_EQ(late.trySubmit(event(K::ProcessStart)), SubmitResult::Closed);
    const auto path = sandbox.slot(R::Service, L::Current);
    const auto rows = objects(contents(path));
    ASSERT_EQ(rows.size(), 5u);
    EXPECT_TRUE(named(rows[0], "process", "start"));
    EXPECT_TRUE(named(rows[1], "detail", "frames"));
    EXPECT_EQ(rows[1].value(QStringLiteral("count")).toInt(), 8);
    EXPECT_TRUE(named(rows[2], "diagnostics.qt", "warning"));
    EXPECT_TRUE(named(rows[3], "process", "cleanup"));
    EXPECT_TRUE(named(rows[4], "process", "exit"));
    EXPECT_TRUE(canOpenExclusively(path));
    {
        ManagedLog restarted{R::Service, sandbox.platform()};
        ASSERT_EQ(restarted.start(), StartResult::Started);
        EXPECT_EQ(restarted.sink().trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
        EXPECT_EQ(restarted.close(), FlushResult::Complete);
    }
    const auto after = objects(contents(path));
    ASSERT_EQ(after.size(), 6u);
    EXPECT_TRUE(after.front().value(QStringLiteral("runId")) != after.back().value(QStringLiteral("runId")));
    EXPECT_TRUE(after.back().value(QStringLiteral("seq")).toString() == QStringLiteral("1"));
}

TEST(ProcessLogs, EndedGroups)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto evidence = std::make_shared<Evidence>();
    constexpr native::SessionGroup reused{200, 111};
    constexpr native::SessionGroup absent{201, 222};
    constexpr native::SessionGroup retained{202, 333};
    constexpr native::SessionGroup active{203, 444};
    evidence->sessionReplies[reused.number] = {999, ERROR_SUCCESS};
    evidence->sessionReplies[absent.number] = {std::nullopt, ERROR_CTX_WINSTATION_NOT_FOUND};
    evidence->sessionReplies[retained.number] = {std::nullopt, ERROR_CTX_WINSTATION_NOT_FOUND};
    evidence->sessionReplies[active.number] = {active.logon, ERROR_SUCCESS, WTSDisconnected};
    evidence->verifyLocks = {reused, absent, retained, active};
    const std::array groups{reused, absent, retained, active};
    for (std::size_t index = 0; index < groups.size(); ++index) {
        for (const auto role : kProcessRoles) {
            for (const auto slot : {L::Current, L::Backup}) {
                const auto file = sandbox.slot(role, slot, groups[index]);
                ASSERT_TRUE(writeContents(file, encoded(role, event(K::ProcessStart), 1)));
                QFile adjustable(file);
                ASSERT_TRUE(adjustable.open(QIODevice::ReadWrite));
                ASSERT_TRUE(adjustable.setFileTime(QDateTime::fromMSecsSinceEpoch(1750000000123LL + 10000 * index),
                                                   QFileDevice::FileModificationTime));
            }
        }
    }
    const auto unknown = sandbox.directory(absent) + QStringLiteral("/not-a-managed-slot");
    ASSERT_TRUE(writeContents(unknown, "synthetic unknown file"));
    ManagedLog writer{R::Widget, sandbox.platform(evidence)};
    ASSERT_EQ(writer.start(), StartResult::Started);
    ASSERT_EQ(writer.sink().trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
    ASSERT_EQ(writer.close(), FlushResult::Complete);
    EXPECT_TRUE(QFileInfo::exists(sandbox.slot(R::Widget, L::Current)));
    for (const auto role : kProcessRoles) {
        for (const auto slot : {L::Current, L::Backup}) {
            EXPECT_FALSE(QFileInfo::exists(sandbox.slot(role, slot, reused)));
            EXPECT_FALSE(QFileInfo::exists(sandbox.slot(role, slot, absent)));
            EXPECT_TRUE(QFileInfo::exists(sandbox.slot(role, slot, retained)));
            EXPECT_TRUE(QFileInfo::exists(sandbox.slot(role, slot, active)));
        }
    }
    EXPECT_TRUE(QFileInfo::exists(unknown));
    EXPECT_GE(evidence->observations[reused.number], 2u);
    EXPECT_GE(evidence->observations[absent.number], 2u);
    EXPECT_GE(evidence->observationsWithFourLocks[reused.number], 1u);
    EXPECT_GE(evidence->observationsWithFourLocks[absent.number], 1u);
    EXPECT_GE(evidence->observationsWithFourLocks[retained.number], 1u);
    EXPECT_EQ(evidence->observationsWithFourLocks[active.number], 0u);
    EXPECT_GE(evidence->enumerations, 4u);
}

TEST(ProcessLogs, FaultReport)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    ManagedLog writer{R::Watchdog, sandbox.platform()};
    ASSERT_EQ(writer.start(), StartResult::Started);
    const auto sink = writer.sink();
    ASSERT_EQ(sink.trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
    auto suspected = recovery(K::Fault, Result::Failed, Certainty::Suspected);
    suspected.reason = Reason::Unconfirmed;
    EXPECT_EQ(sink.trySubmit(suspected), SubmitResult::Accepted);
    auto confirmed = recovery(K::Fault, Result::Failed, Certainty::Confirmed);
    confirmed.reason = Reason::Io;
    confirmed.errorCode = 31;
    confirmed.fault->exitCode = 42;
    confirmed.fault->uptimeMs = std::numeric_limits<std::uint64_t>::max();
    confirmed.fault->lastHeartbeat = kTime;
    EXPECT_EQ(sink.trySubmit(confirmed), SubmitResult::Accepted);
    auto retry = recovery(K::Retry, Result::Retry, Certainty::Confirmed);
    retry.reason = Reason::Unavailable;
    retry.fault->retryDelayMs = 20;
    retry.fault->attempt = 1;
    EXPECT_EQ(sink.trySubmit(retry), SubmitResult::Accepted);
    auto halt = recovery(K::Halt, Result::Failed, Certainty::Confirmed);
    halt.reason = Reason::Unavailable;
    halt.fault->attempt = 2;
    EXPECT_EQ(sink.trySubmit(halt), SubmitResult::Accepted);
    auto another = recovery(K::Resume, Result::Recovered, Certainty::Confirmed);
    another.fault->subject = R::Service;
    EXPECT_EQ(sink.trySubmit(another), SubmitResult::Accepted);
    ASSERT_EQ(writer.close(), FlushResult::Complete);
    LogReader reader{sandbox.platform()};
    const auto report = reader.faultReport(RoleSet::only(R::Watchdog));
    ASSERT_EQ(report.status, ReadStatus::Ready);
    EXPECT_FALSE(report.incomplete);
    ASSERT_EQ(report.groups.size(), 2u);
    const auto& receiver = report.groups[0];
    EXPECT_EQ(receiver.subject, R::Receiver);
    EXPECT_EQ(receiver.certainty, Certainty::Confirmed);
    EXPECT_TRUE(receiver.stopped);
    EXPECT_FALSE(receiver.recovered);
    EXPECT_FALSE(receiver.missingCause);
    ASSERT_EQ(receiver.facts.size(), 5u);
    EXPECT_FALSE(receiver.facts[1].event.fault->exitCode);
    EXPECT_EQ(receiver.facts[2].event.fault->uptimeMs, std::numeric_limits<std::uint64_t>::max());
    EXPECT_EQ(receiver.facts[2].event.fault->lastHeartbeat, kTime);
    EXPECT_EQ(receiver.facts[3].event.fault->retryDelayMs, 20u);
    EXPECT_EQ(receiver.facts[4].event.fault->attempt, 2u);
    EXPECT_TRUE(report.groups[1].missingCause);
    EXPECT_TRUE(report.groups[1].recovered);
}

TEST(ProcessLogs, Privacy)
{
    Sandbox clean;
    Sandbox contaminated;
    ASSERT_TRUE(clean.valid() && contaminated.valid());
    const auto values = syntheticPrivateValues();
    const auto backup = clean.slot(R::Widget, L::Backup);
    ASSERT_TRUE(writeContents(backup, encoded(R::Widget, event(K::ProcessReady), 1)));
    ManagedLog writer{R::Widget, clean.platform()};
    ASSERT_EQ(writer.start(), StartResult::Started);
    {
        QtLogBridge bridge{writer.sink()};
        ASSERT_TRUE(bridge.installed());
        for (const auto& value : values) {
            QMessageLogger(value.constData(), 94, value.constData(), value.constData()).warning("%s", value.constData());
            try {
                throw std::runtime_error(value.toStdString());
            } catch (const std::exception&) {
                auto entry = event(K::ConfigLoad, Result::Failed);
                entry.reason = Reason::Format;
                EXPECT_EQ(writer.sink().trySubmit(entry), SubmitResult::Accepted);
            }
        }
        writer.setDetailed(true);
        for (const auto& value : values) {
            QMessageLogger(value.constData(), 95, value.constData(), value.constData()).info("%s", value.constData());
        }
    }
    EXPECT_EQ(writer.sink().trySubmit(event(static_cast<K>(255))), SubmitResult::Rejected);
    ASSERT_EQ(writer.close(), FlushResult::Incomplete);
    const auto ordinary = contents(clean.slot(R::Widget, L::Current));
    EXPECT_TRUE(hasEvent(ordinary, "diagnostics.qt", "warning"));
    EXPECT_TRUE(hasEvent(ordinary, "diagnostics.qt", "info"));
    EXPECT_TRUE(hasEvent(ordinary, "config", "load"));
    EXPECT_EQ(matchesPrivateValues(ordinary, values), 0u);
    EXPECT_EQ(matchesPrivateValues(contents(backup), values), 0u);
    EXPECT_TRUE(hasEvent(contents(backup), "process", "ready"));

    DebugReceiver receiver;
    detail::DebugOutputCounts counted;
    const detail::Record allowed{event(K::ProcessStart), R::Widget, {1, 1, kTime}, {}, {}};
    detail::emitDebug(receiver, allowed, counted);
    const QByteArray debug{receiver.observed.data(), static_cast<int>(receiver.length)};
    EXPECT_TRUE(hasEvent(debug, "process", "start"));
    EXPECT_EQ(matchesPrivateValues(debug, values), 0u);
    auto forbidden = allowed;
    forbidden.event.request = RequestRef{ChannelTag::Settings, R::Widget, 0x9a81775383af3f17ULL, 3, trace(5)};
    detail::emitDebug(receiver, forbidden, counted);
    EXPECT_EQ(counted.attempts, 1u);
    EXPECT_EQ(counted.rejected, 1u);
    receiver.reject = true;
    detail::emitDebug(receiver, allowed, counted);
    EXPECT_EQ(counted.attempts, 2u);
    EXPECT_EQ(counted.rejected, 2u);

    auto polluted = encoded(R::Watchdog, event(K::ProcessReady), 1);
    const auto legitimate = polluted;
    for (const auto& value : values) {
        auto unlisted = QJsonDocument::fromJson(legitimate).object();
        unlisted.insert(QStringLiteral("unlisted"), QString::fromLatin1(value));
        polluted += QJsonDocument{unlisted}.toJson(QJsonDocument::Compact) + '\n';
    }
    auto cause = recovery(K::Fault, Result::Failed, Certainty::Confirmed);
    cause.reason = Reason::Unavailable;
    polluted += encoded(R::Watchdog, cause, 2);
    ASSERT_TRUE(writeContents(contaminated.slot(R::Watchdog, L::Current), polluted));
    LogReader reader{contaminated.platform()};
    const auto report = reader.faultReport(RoleSet::only(R::Watchdog));
    ASSERT_EQ(report.status, ReadStatus::Ready);
    EXPECT_TRUE(report.incomplete);
    ASSERT_EQ(report.groups.size(), 1u);
    EXPECT_FALSE(report.groups.front().recovered);
    ASSERT_EQ(report.groups.front().facts.size(), 2u);
    QByteArray reportContents;
    for (const auto& fact : report.groups.front().facts) {
        reportContents += encoded(fact.role, fact.event, fact.sequence, fact.runId);
    }
    EXPECT_EQ(matchesPrivateValues(reportContents, values), 0u);
    EXPECT_TRUE(hasEvent(reportContents, "recovery", "fault"));
    const auto exported = reader.exportZip({RoleSet::only(R::Watchdog), contaminated.archive(), {}});
    ASSERT_EQ(exported.status, ExportStatus::Exported);
    EXPECT_TRUE(exported.incomplete);
    const auto extracted = readZip(contaminated.archive());
    ASSERT_TRUE(extracted);
    ASSERT_EQ(extracted->size(), 2u);
    for (const auto& member : *extracted) {
        EXPECT_EQ(matchesPrivateValues(member.first, values), 0u);
        EXPECT_EQ(matchesPrivateValues(member.second, values), 0u);
    }
    EXPECT_TRUE(extracted->at("Watchdog.log") == legitimate + encoded(R::Watchdog, cause, 2));
}

TEST(ProcessLogs, ExportSelection)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    for (const auto role : kProcessRoles) {
        ASSERT_TRUE(writeContents(sandbox.slot(role, L::Backup), encoded(role, event(K::ProcessStart), 1)));
        ASSERT_TRUE(writeContents(sandbox.slot(role, L::Current), encoded(role, event(K::ProcessExit), 2)));
    }
    const std::array unrelated{
        sandbox.base() + QStringLiteral("/app.log"),
        sandbox.directory({92, 124}) + QStringLiteral("/Widget.log"),
        sandbox.directory() + QStringLiteral("/config.json"),
        sandbox.directory() + QStringLiteral("/input-recovery"),
        sandbox.directory() + QStringLiteral("/replay.data"),
    };
    for (const auto& path : unrelated) {
        ASSERT_TRUE(writeContents(path, "synthetic unrelated item"));
    }
    LogReader reader{sandbox.platform()};
    EXPECT_EQ(reader.location().status, LocationStatus::Ready);
    const auto single = reader.exportZip({RoleSet::only(R::Service), sandbox.archive(), {}});
    ASSERT_EQ(single.status, ExportStatus::Exported);
    EXPECT_EQ(single.fileCount, 2u);
    EXPECT_FALSE(single.incomplete);
    const auto first = readZip(sandbox.archive());
    ASSERT_TRUE(first);
    EXPECT_EQ(first->size(), 3u);
    EXPECT_TRUE(first->find("Service.log") != first->end());
    EXPECT_TRUE(first->find("Service.log.1") != first->end());
    auto badTarget = std::filesystem::path{(sandbox.directory() + QStringLiteral("/forbidden.zip")).toStdWString()};
    EXPECT_EQ(reader.exportZip({RoleSet::all(), badTarget, {}}).status, ExportStatus::InvalidDestination);
    const auto all = reader.exportZip({RoleSet::all(), sandbox.archive(), {}});
    ASSERT_EQ(all.status, ExportStatus::Exported);
    EXPECT_EQ(all.fileCount, 8u);
    EXPECT_FALSE(all.incomplete);
    const auto archive = readZip(sandbox.archive());
    ASSERT_TRUE(archive);
    EXPECT_EQ(archive->size(), 9u);
    EXPECT_TRUE(checkZipCrc(contents(pathText(sandbox.archive())), *archive));
    const auto info = QJsonDocument::fromJson(archive->at("export-info.json")).object();
    checkManifestShape(info);
    EXPECT_EQ(info.value(QStringLiteral("schema_version")).toInt(), 1);
    EXPECT_TRUE(info.value(QStringLiteral("snapshot_stable")).toBool());
    EXPECT_FALSE(info.value(QStringLiteral("incomplete")).toBool());
    EXPECT_EQ(info.value(QStringLiteral("snapshot_attempts")).toInt(), 1);
    EXPECT_EQ(info.value(QStringLiteral("flush")).toObject().size(), 4);
    EXPECT_EQ(info.value(QStringLiteral("files")).toArray().size(), 8);
    const auto manifestFiles = info.value(QStringLiteral("files")).toArray();
    const auto flush = info.value(QStringLiteral("flush")).toObject();
    for (const auto role : kProcessRoles) {
        const auto name = std::string{processRoleName(role)};
        EXPECT_TRUE(flush.value(QString::fromStdString(name)).toString() == QStringLiteral("offline"));
        for (const auto slot : {L::Current, L::Backup}) {
            const auto file = QByteArray::fromStdString(name + (slot == L::Current ? ".log" : ".log.1"));
            ASSERT_TRUE(archive->find(file) != archive->end());
            const auto expected = slot == L::Current ? encoded(role, event(K::ProcessExit), 2)
                                                     : encoded(role, event(K::ProcessStart), 1);
            EXPECT_TRUE(archive->at(file) == expected);
            EXPECT_TRUE(contents(sandbox.slot(role, slot)) == expected);
            unsigned matches = 0;
            for (const auto& entry : manifestFiles) {
                const auto row = entry.toObject();
                if (row.value(QStringLiteral("name")).toString() == QString::fromLatin1(file)) {
                    ++matches;
                    EXPECT_TRUE(row.value(QStringLiteral("status")).toString() == QStringLiteral("included"));
                    EXPECT_EQ(row.value(QStringLiteral("bytes")).toInt(-1), expected.size());
                }
            }
            EXPECT_EQ(matches, 1u);
        }
    }
    for (const auto& path : unrelated) {
        EXPECT_TRUE(contents(path) == "synthetic unrelated item");
    }
}

TEST(ProcessLogs, EmptyExport)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    const QByteArray existing{"existing synthetic archive"};
    ASSERT_TRUE(writeContents(pathText(sandbox.archive()), existing));
    LogReader reader{sandbox.platform()};
    EXPECT_EQ(reader.location().status, LocationStatus::Missing);
    const auto result = reader.exportZip({RoleSet::all(), sandbox.archive(), {}});
    EXPECT_EQ(result.status, ExportStatus::NoLogs);
    EXPECT_EQ(result.fileCount, 0u);
    EXPECT_FALSE(result.incomplete);
    EXPECT_TRUE(contents(pathText(sandbox.archive())) == existing);
    EXPECT_FALSE(QDir(sandbox.base() + QStringLiteral("/MoteDeck")).exists());
    EXPECT_EQ(QDir(sandbox.base()).entryList(QDir::Files | QDir::Hidden).size(), 1);
    auto stop = std::make_shared<std::atomic<bool>>(true);
    EXPECT_EQ(reader.exportZip({RoleSet{0}, sandbox.archive(), stop}).status, ExportStatus::InvalidSelection);
    EXPECT_EQ(reader.exportZip({RoleSet::all(), L"relative.zip", stop}).status, ExportStatus::InvalidDestination);
    EXPECT_EQ(reader.exportZip({RoleSet::all(), sandbox.archive(), stop}).status, ExportStatus::Cancelled);
}

TEST(ProcessLogs, LocalFlushReceipt)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    ManagedLog writer{R::Widget, sandbox.platform()};
    ASSERT_EQ(writer.start(), StartResult::Started);
    const auto sink = writer.sink();
    auto coordinator = std::make_shared<ReceiptRecorder>(writer);
    LogReader reader{sandbox.platform(), coordinator};
    EXPECT_EQ(sink.trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    EXPECT_EQ(sink.trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
    auto request = event(K::IpcRequest);
    request.request = RequestRef{ChannelTag::Settings, R::Widget, 5, 1, trace(5)};
    EXPECT_EQ(sink.trySubmit(request), SubmitResult::Accepted);
    const auto report = reader.faultReport(RoleSet::only(R::Widget));
    ASSERT_EQ(report.status, ReadStatus::Ready);
    EXPECT_EQ(report.refresh[0], RefreshStatus::Complete);
    ASSERT_EQ(report.requests.size(), 1u);
    EXPECT_EQ(report.requests.front().requestId, 5u);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    EXPECT_EQ(sink.trySubmit(event(K::ProcessExit)), SubmitResult::Accepted);
    const auto exported = reader.exportZip({RoleSet::only(R::Widget), sandbox.archive(), {}});
    ASSERT_EQ(exported.status, ExportStatus::Exported);
    EXPECT_FALSE(exported.incomplete);
    ASSERT_EQ(coordinator->observed.size(), 2u);
    const auto first = coordinator->observed[0];
    const auto second = coordinator->observed[1];
    ASSERT_TRUE(first.issued && first.receipt && second.issued && second.receipt);
    EXPECT_TRUE(first.issued->writer == second.issued->writer);
    EXPECT_TRUE(*first.issued == first.receipt->ticket);
    EXPECT_TRUE(*second.issued == second.receipt->ticket);
    EXPECT_EQ(first.issued->generation, 2u);
    EXPECT_EQ(second.issued->generation, 4u);
    const auto nativeScope = sandbox.platform()->openSnapshotSource();
    ASSERT_TRUE(nativeScope && nativeScope->verify());
    ASSERT_TRUE(first.issued->writer.source);
    EXPECT_TRUE(*first.issued->writer.source == nativeScope->key());
    EXPECT_EQ(first.issued->writer.source->session, kTestSession.number);
    EXPECT_EQ(first.issued->writer.source->logon, kTestSession.logon);
    const auto archive = readZip(sandbox.archive());
    ASSERT_TRUE(archive);
    EXPECT_TRUE(hasEvent(archive->at("Widget.log"), "process", "exit"));
    const auto sourceRows = objects(archive->at("Widget.log"));
    ASSERT_FALSE(sourceRows.empty());
    EXPECT_EQ(sourceRows[0].value(QStringLiteral("runId")).toString().toULongLong(), first.issued->writer.runId);
    EXPECT_TRUE(sourceRows[0].value(QStringLiteral("role")).toString() == QStringLiteral("Widget"));
    const auto info = QJsonDocument::fromJson(archive->at("export-info.json")).object();
    checkManifestShape(info);
    const auto flush = info.value(QStringLiteral("flush")).toObject();
    EXPECT_EQ(flush.size(), 1);
    EXPECT_TRUE(flush.value(QStringLiteral("Widget")).toString() == QStringLiteral("complete"));
    const auto files = info.value(QStringLiteral("files")).toArray();
    ASSERT_EQ(files.size(), 2);
    EXPECT_TRUE(files[0].toObject().value(QStringLiteral("status")).toString() == QStringLiteral("missing"));
    EXPECT_EQ(files[0].toObject().value(QStringLiteral("bytes")).toInt(-1), 0);
    EXPECT_TRUE(files[1].toObject().value(QStringLiteral("status")).toString() == QStringLiteral("included"));
    EXPECT_EQ(files[1].toObject().value(QStringLiteral("bytes")).toInt(-1), archive->at("Widget.log").size());
    EXPECT_EQ(writer.close(), FlushResult::Complete);
}

} // namespace
} // namespace motedeck::diagnostics::test

int main(int argc, char* argv[])
{
    using namespace motedeck::diagnostics;
    if (argc == 2 && std::string_view{argv[1]} == "--qt-guard-fixture") {
        return test::runGuardFixture(argc, argv);
    }
    if (argc == 2 && std::string_view{argv[1]} == "--qt-empty-bridge-fixture") {
        return test::runEmptyBridgeFixture(argc, argv);
    }
    if (argc == 4 && std::string_view{argv[1]} == "--qt-fatal-fixture") {
        return test::runFatalFixture(argc, argv, argv[2], std::string_view{argv[3]} == "active");
    }
    QtMessageGuard guard;
    if (!guard.installed()) {
        return 20;
    }
    int result = 0;
    {
        QCoreApplication application(argc, argv);
        const auto arguments = application.arguments();
        if (arguments.size() > 1 && arguments[1] == QStringLiteral("--role-log-fixture")) {
            result = test::runRoleFixture(arguments);
        } else {
            testing::InitGoogleTest(&argc, argv);
            result = RUN_ALL_TESTS();
        }
    }
    return guard.restore() ? result : 21;
}
