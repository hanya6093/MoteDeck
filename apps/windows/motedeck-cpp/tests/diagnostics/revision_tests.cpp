#include "fixtures.h"

#include <condition_variable>
#include <future>
#include <limits>

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

#include "common/diagnostics/fault_book.h"

namespace motedeck::diagnostics::test {
namespace {

using R = ProcessRole;
using K = EventKind;
using L = LogSlot;

TraceId number(std::uint8_t last)
{
    TraceId id{0x19, 0xf3, 0x07, 0xdd, 0xc0};
    id.back() = last;
    return id;
}

QByteArray exactRecord(const detail::Record& record)
{
    const auto bytes = detail::encodeRecord(record);
    return {bytes.data(), static_cast<int>(bytes.size())};
}

QByteArray requestPair(R role, TraceId trace, std::uint64_t run, std::uint64_t span)
{
    auto request = event(K::IpcRequest);
    request.request = RequestRef{ChannelTag::Settings, R::Widget, 0xffffffffffffffffULL, span, trace};
    auto rows = encoded(role, request, 1, run);
    request.kind = K::IpcReply;
    return rows + encoded(role, request, 2, run);
}

struct OwnershipResult {
    FlushResult close;
    EventSink late;
};

OwnershipResult runOwner(std::unique_ptr<LogPlatform> backend)
{
    ManagedLog log{R::Service, std::move(backend)};
    if (log.start() != StartResult::Started) {
        return {FlushResult::Closed, {}};
    }
    const auto sink = log.sink();
    sink.trySubmit(event(K::ProcessExit));
    return {log.close(), sink};
}

class DelayedStorage final : public DebugReceiver {
public:
    struct Latch {
        std::mutex mutex;
        std::condition_variable changed;
        std::atomic<unsigned> cancellations{0};
        bool released = false;

        void release()
        {
            const std::lock_guard lock{mutex};
            released = true;
            changed.notify_all();
        }
    };

    explicit DelayedStorage(std::shared_ptr<Latch> latch) : latch_(std::move(latch)) {}

    IoStatus openWriter(ProcessRole) override
    {
        std::unique_lock lock{latch_->mutex};
        while (!latch_->released) {
            latch_->changed.wait(lock);
        }
        return LogFailure{Reason::Unavailable, {}};
    }

    void cancelWriterIo() noexcept override
    {
        ++latch_->cancellations;
    }

private:
    std::shared_ptr<Latch> latch_;
};

class SwitchReaderSession final : public FlushCoordinator {
public:
    SwitchReaderSession(const ProcessLog& log, std::shared_ptr<Evidence> evidence)
        : local_(log), evidence_(std::move(evidence))
    {
    }

    std::optional<WriterIdentity> currentWriter(ProcessRole role) override
    {
        return local_.currentWriter(role);
    }

    FlushAttempt flushForSnapshot(const WriterIdentity& expected, const SnapshotFlushContext& context) override
    {
        auto captured = local_.flushForSnapshot(expected, context);
        complete.store(captured.receipt && captured.status == FlushResult::Complete);
        evidence_->currentLogon.store(kTestSession.logon + 1);
        return captured;
    }

    std::atomic<bool> complete{false};

private:
    LocalFlushCoordinator local_;
    std::shared_ptr<Evidence> evidence_;
};

FlushResult delayedOwner(std::unique_ptr<LogPlatform> backend, std::promise<FlushResult>* first)
{
    ManagedLog log{R::Receiver, std::move(backend)};
    if (log.start() != StartResult::Started) {
        first->set_value(FlushResult::Closed);
        return FlushResult::Closed;
    }
    const auto result = log.close(std::chrono::milliseconds{10});
    first->set_value(result);
    auto terminal = log.close();
    while (terminal == FlushResult::Timeout) {
        terminal = log.close();
    }
    return terminal;
}

Event fault(Stage stage)
{
    auto value = event(K::Fault, Result::Failed);
    value.reason = Reason::Io;
    value.errorCode = 52;
    value.fault = FaultFacts{R::Receiver, stage, Certainty::Confirmed, {}, {}, {}, {}, {}};
    return value;
}

Event halt(Stage stage)
{
    auto value = fault(stage);
    value.kind = K::Halt;
    value.fault->attempt = 3;
    return value;
}

std::uint32_t retainedRepeats(const FaultReport& report, Stage stage)
{
    for (const auto& group : report.groups) {
        if (group.stage == stage) {
            return group.repeats;
        }
    }
    return std::numeric_limits<std::uint32_t>::max();
}

QByteArray pinnedBlock()
{
    const auto deviceFault = fault(Stage::Device);
    const auto startupFault = fault(Stage::Startup);
    const auto startupHalt = halt(Stage::Startup);
    const auto deviceHalt = halt(Stage::Device);
    const std::array source{deviceFault, deviceHalt, startupFault, startupHalt};
    const std::array<std::uint64_t, 4> originals{1, 4, 2, 3};
    QByteArray output;
    for (std::size_t index = 0; index < source.size(); ++index) {
        const auto group = static_cast<std::uint32_t>(index / 2 + 1);
        const auto first = index % 2 == 0;
        detail::Retention metadata{{73, originals[index], kTime}, group, {}, {}, {}, {}};
        if (first) {
            metadata.repeats = 0;
            metadata.omitted = 0;
            metadata.pinned = group == 1;
            metadata.countIncomplete = false;
        }
        output += exactRecord({source[index], R::Watchdog, {74, index + 1, kTime}, {}, metadata, {}});
    }
    auto footer = event(K::Retained);
    footer.count = 4;
    return output + exactRecord({footer, R::Watchdog, {74, 5, kTime}, {}, {}, {}});
}

TEST(ProcessLogs, TraceEvidence)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    const auto widget = requestPair(R::Widget, number(0x5e), 12, 51);
    const auto service = requestPair(R::Service, number(0x5e), 11, 61);
    EXPECT_EQ(widget.count("19f307ddc0000000000000000000005e"), 2);
    EXPECT_EQ(service.count("19f307ddc0000000000000000000005e"), 2);
    auto request = event(K::IpcRequest);
    request.request = RequestRef{ChannelTag::Settings, R::Widget, 1, 1, {}};
    EXPECT_FALSE(detail::validateSubmission(R::Widget, request));
    auto missing = widget.left(widget.indexOf('\n') + 1);
    missing.replace(",\"traceId\":\"19f307ddc0000000000000000000005e\"", "");
    EXPECT_FALSE(detail::decodeRecord(missing.toStdString(), R::Widget));
    auto unlinked = event(K::CorrelationUnavailable, Result::Failed);
    unlinked.reason = Reason::Unavailable;
    EXPECT_TRUE(detail::validateSubmission(R::Widget, unlinked));
    EXPECT_TRUE(detail::validateSubmission(R::Service, unlinked));
    unlinked.errorCode = 1;
    EXPECT_FALSE(detail::validateSubmission(R::Widget, unlinked));
    unlinked.errorCode.reset();

    ASSERT_TRUE(writeContents(sandbox.slot(R::Widget, L::Current), widget + encoded(R::Widget, unlinked, 3, 12)));
    ASSERT_TRUE(writeContents(sandbox.slot(R::Service, L::Current), service + encoded(R::Service, unlinked, 3, 11)));
    LogReader reader{sandbox.platform()};
    const auto selected = RoleSet{3};
    auto aligned = reader.faultReport(selected);
    ASSERT_EQ(aligned.status, ReadStatus::Ready);
    ASSERT_EQ(aligned.requests.size(), 1u);
    ASSERT_TRUE(aligned.requests[0].confirmed);
    EXPECT_EQ(aligned.requests[0].requestId, 0xffffffffffffffffULL);
    const auto other = requestPair(R::Service, number(0x7f), 21, 91);
    ASSERT_TRUE(writeContents(sandbox.slot(R::Service, L::Current), other));
    const auto crossed = reader.faultReport(selected);
    ASSERT_EQ(crossed.status, ReadStatus::Ready);
    EXPECT_FALSE(crossed.incomplete);
    ASSERT_EQ(crossed.requests.size(), 1u);
    EXPECT_FALSE(crossed.requests[0].confirmed);
    EXPECT_EQ(crossed.requests[0].segments.size(), 2u);
}

TEST(ProcessLogs, Ownership)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto owner = std::async(std::launch::async, runOwner, sandbox.platform());
    const auto cleaned = owner.get();
    ASSERT_EQ(cleaned.close, FlushResult::Complete);
    EXPECT_EQ(cleaned.late.trySubmit(event(K::ProcessStart)), SubmitResult::Closed);
    EXPECT_TRUE(contents(sandbox.slot(R::Service, L::Current)).contains("\"event\":\"exit\""));

    auto inFlight = std::make_shared<DelayedStorage::Latch>();
    auto storage = std::make_unique<DelayedStorage>(inFlight);
    std::promise<FlushResult> first;
    auto attempt = first.get_future();
    auto cleaning = std::async(std::launch::async, delayedOwner, std::move(storage), &first);
    const auto status = attempt.wait_for(std::chrono::seconds{2});
    EXPECT_EQ(status, std::future_status::ready);
    if (status == std::future_status::ready) {
        EXPECT_EQ(attempt.get(), FlushResult::Timeout);
        EXPECT_GT(inFlight->cancellations.load(), 0u);
    }
    inFlight->release();
    EXPECT_EQ(cleaning.get(), FlushResult::Incomplete);

    QProcess fixture;
    fixture.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--qt-empty-bridge-fixture")});
    ASSERT_TRUE(fixture.waitForFinished(5000));
    EXPECT_EQ(fixture.exitCode(), 0);
}

TEST(ProcessLogs, DurableFaultCounts)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto clock = std::make_shared<Evidence>();
    clock->freezeClock = true;
    ManagedLog writer{R::Watchdog, sandbox.platform(clock)};
    ASSERT_EQ(writer.start(), StartResult::Started);
    const auto sink = writer.sink();
    for (int index = 0; index < 15; ++index) {
        if (index < 12) {
            ASSERT_EQ(sink.trySubmit(fault(Stage::Device)), SubmitResult::Accepted);
        }
        ASSERT_EQ(sink.trySubmit(fault(Stage::Startup)), SubmitResult::Accepted);
    }
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    auto coordinator = std::make_shared<LocalFlushCoordinator>(writer);
    LogReader online{sandbox.platform(), coordinator};
    const auto selected = RoleSet::only(R::Watchdog);
    const auto first = online.faultReport(selected);
    ASSERT_EQ(first.status, ReadStatus::Ready);
    EXPECT_FALSE(first.incomplete);
    EXPECT_EQ(retainedRepeats(first, Stage::Device), 11u);
    EXPECT_EQ(retainedRepeats(first, Stage::Startup), 14u);
    const auto before = sandbox.platform()->readSlot(R::Watchdog, L::Current).bytes;
    EXPECT_NE(before.find("\"count\":9,\"event\":\"suppressed\""), std::string::npos);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    EXPECT_EQ(sandbox.platform()->readSlot(R::Watchdog, L::Current).bytes.size(), before.size());
    EXPECT_EQ(sink.trySubmit(fault(Stage::Device)), SubmitResult::Accepted);
    EXPECT_EQ(sink.trySubmit(fault(Stage::Device)), SubmitResult::Accepted);
    EXPECT_EQ(sink.trySubmit(fault(Stage::Startup)), SubmitResult::Accepted);
    ASSERT_EQ(writer.close(), FlushResult::Complete);
    LogReader offline{sandbox.platform()};
    const auto final = offline.faultReport(selected);
    EXPECT_EQ(retainedRepeats(final, Stage::Device), 13u);
    EXPECT_EQ(retainedRepeats(final, Stage::Startup), 15u);
    EXPECT_FALSE(QFileInfo::exists(sandbox.slot(R::Watchdog, L::Backup)));
    {
        ManagedLog restarted{R::Watchdog, sandbox.platform(clock)};
        ASSERT_EQ(restarted.start(), StartResult::Started);
        EXPECT_EQ(restarted.sink().trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
        ASSERT_EQ(restarted.close(), FlushResult::Complete);
    }
    const auto reopened = offline.faultReport(selected);
    EXPECT_EQ(retainedRepeats(reopened, Stage::Device), 13u);
    EXPECT_EQ(retainedRepeats(reopened, Stage::Startup), 15u);

    Sandbox preserved;
    ASSERT_TRUE(preserved.valid());
    const auto file = preserved.slot(R::Watchdog, L::Current);
    ASSERT_TRUE(writeContents(file, pinnedBlock()));
    {
        ManagedLog restarted{R::Watchdog, preserved.platform()};
        ASSERT_EQ(restarted.start(), StartResult::Started);
        EXPECT_EQ(restarted.sink().trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
        ASSERT_EQ(restarted.close(), FlushResult::Complete);
    }
    LogReader retained{preserved.platform()};
    const auto pinned = retained.faultReport(selected);
    ASSERT_EQ(pinned.status, ReadStatus::Ready);
    ASSERT_EQ(pinned.groups.size(), 2u);
    EXPECT_EQ(pinned.groups[0].stage, Stage::Device);
    EXPECT_TRUE(pinned.groups[0].pinned);
    EXPECT_EQ(pinned.groups[1].stage, Stage::Startup);
    EXPECT_FALSE(pinned.groups[1].pinned);
}

TEST(ProcessLogs, SourceChange)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    const auto selected = RoleSet::only(R::Widget);
    const auto previous = QByteArray{"synthetic existing target"};
    ASSERT_TRUE(writeContents(pathText(sandbox.archive()), previous));
    ASSERT_TRUE(writeContents(sandbox.slot(R::Widget, L::Current, {kTestSession.number, kTestSession.logon + 1}),
                              encoded(R::Widget, event(K::ProcessExit), 1, 3)));
    ManagedLog writer{R::Widget, sandbox.platform()};
    ASSERT_EQ(writer.start(), StartResult::Started);
    EXPECT_EQ(writer.sink().trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    auto evidence = std::make_shared<Evidence>();
    auto changing = std::make_shared<SwitchReaderSession>(writer, evidence);
    LogReader reader{sandbox.platform(evidence), changing};
    const auto exported = reader.exportZip({selected, sandbox.archive(), {}});
    EXPECT_TRUE(changing->complete.load());
    EXPECT_EQ(exported.status, ExportStatus::ReadFailed);
    EXPECT_TRUE(contents(pathText(sandbox.archive())) == previous);
    EXPECT_EQ(writer.close(), FlushResult::Complete);
}

TEST(ProcessLogs, PublishCommitCancellation)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    const auto base = native::parseLocalPath(sandbox.base().toStdWString());
    ASSERT_TRUE(base);
    auto parent = native::pinDirectories(*base, std::numeric_limits<std::size_t>::max());
    ASSERT_EQ(parent.status, native::PathStatus::Ready);
    const auto path = sandbox.base() + QStringLiteral("/target.zip");
    ASSERT_TRUE(writeContents(path, "unchanged target"));
    auto temporary = native::openFile(parent.parent(), L"prepared.tmp", FILE_WRITE_DATA | DELETE, CREATE_NEW, 0);
    ASSERT_EQ(temporary.status, native::PathStatus::Ready);
    ASSERT_EQ(native::writeFile(temporary.handle.get(), "a prepared temporary"), ERROR_SUCCESS);
    ASSERT_EQ(native::flushFile(temporary.handle.get()), ERROR_SUCCESS);
    ASSERT_TRUE(parent.verify());
    auto stop = std::make_shared<std::atomic<bool>>(true);
    const auto outcome = native::renameFile(temporary.handle.get(), parent.parent(), L"target.zip", true, stop);
    EXPECT_TRUE(outcome.cancelled);
    EXPECT_TRUE(contents(path) == "unchanged target");
    EXPECT_TRUE(native::deleteFile(temporary.handle.get()));
}

} // namespace
} // namespace motedeck::diagnostics::test
