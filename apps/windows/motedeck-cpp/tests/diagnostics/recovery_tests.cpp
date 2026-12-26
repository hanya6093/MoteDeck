#include "fixtures.h"

#include <condition_variable>
#include <future>
#include <new>

#include <gtest/gtest.h>
#include <QDir>

namespace motedeck::diagnostics::test {
namespace {

using R = ProcessRole;
using K = EventKind;
using L = LogSlot;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr auto kWidget = RoleSet::only(R::Widget);
constexpr auto kWatchdog = RoleSet::only(R::Watchdog);

struct StorageControl {
    void holdBarrier()
    {
        const std::lock_guard lock{mutex};
        held = true;
        paused = false;
    }

    bool waitForPause()
    {
        std::unique_lock lock{mutex};
        return changed.wait_for(lock, 1s, [this] { return paused; });
    }

    void releaseBarrier()
    {
        const std::lock_guard lock{mutex};
        held = false;
        changed.notify_all();
    }

    void pauseBarrier()
    {
        std::unique_lock lock{mutex};
        if (held) {
            paused = true;
            changed.notify_all();
            changed.wait(lock, [this] { return !held; });
        }
    }

    bool waitForDebug(unsigned count)
    {
        std::unique_lock lock{mutex};
        return changed.wait_for(lock, 1s, [this, count] { return debugLines >= count; });
    }

    bool waitForRecovery()
    {
        std::unique_lock lock{mutex};
        return changed.wait_for(lock, 1s, [this] { return recovered; });
    }

    std::mutex mutex;
    std::condition_variable changed;
    bool held = false;
    bool paused = false;
    bool recovered = false;
    unsigned debugLines = 0;
    std::atomic<unsigned> barriers{0};
    std::atomic<unsigned> truncations{0};
    std::atomic<std::uint64_t> generation{0};
    std::atomic<bool> unavailable{false};
    std::atomic<bool> rejectAppend{false};
    std::atomic<std::int64_t> milliseconds{10000};
};

class PausedQueue final : public LogQueue {
public:
    PausedQueue(std::unique_ptr<LogQueue> queue, std::shared_ptr<StorageControl> control)
        : queue_(std::move(queue)), control_(std::move(control)) {}

    bool publish(const Event& value, UtcTime time, bool priority) noexcept override
    {
        return queue_->publish(value, time, priority);
    }
    void publishBarrier(std::uint64_t generation) noexcept override
    {
        control_->generation.store(generation);
        ++control_->barriers;
        queue_->publishBarrier(generation);
    }
    PendingLogItem* takePending() noexcept override
    {
        auto* first = queue_->takePending();
        for (const auto* item = first; item; item = item->next) {
            if (item->barrier != 0) {
                control_->pauseBarrier();
                break;
            }
        }
        return first;
    }
    void release(PendingLogItem* item) noexcept override { queue_->release(item); }
    void notify() noexcept override { queue_->notify(); }
    void wait(std::chrono::milliseconds timeout) noexcept override { queue_->wait(timeout); }

private:
    std::unique_ptr<LogQueue> queue_;
    std::shared_ptr<StorageControl> control_;
};

class ControlledPlatform final : public LogPlatform {
public:
    ControlledPlatform(const Sandbox& sandbox, std::shared_ptr<StorageControl> control, bool noSource = false)
        : native_(sandbox.platform()), control_(std::move(control)), noSource_(noSource) {}

    UtcTime utcNow() const noexcept override { return kTime; }
    Clock::time_point steadyNow() const noexcept override
    {
        return Clock::time_point{std::chrono::milliseconds{control_->milliseconds.load()}};
    }
    std::uint64_t newRunId() override { return native_->newRunId(); }
    std::unique_ptr<LogQueue> createQueue() override
    {
        auto queue = native_->createQueue();
        return queue ? std::make_unique<PausedQueue>(std::move(queue), control_) : nullptr;
    }
    void bindWriterThread() noexcept override { native_->bindWriterThread(); }
    void cancelWriterIo() noexcept override { native_->cancelWriterIo(); }
    IoStatus openWriter(ProcessRole role) override
    {
        return control_->unavailable.load() ? IoStatus{LogFailure{Reason::Unavailable, {}}} : native_->openWriter(role);
    }
    std::size_t currentSize() const noexcept override { return native_->currentSize(); }
    IoStatus append(std::string_view line) override
    {
        if (control_->rejectAppend.load()) {
            return LogFailure{Reason::Io, {}};
        }
        const auto status = native_->append(line);
        if (!status && line.find("\"event\":\"storage\"") != std::string_view::npos
            && line.find("\"result\":\"recovered\"") != std::string_view::npos) {
            const std::lock_guard lock{control_->mutex};
            control_->recovered = true;
            control_->changed.notify_all();
        }
        return status;
    }
    IoStatus truncateCurrent(std::size_t length) override
    {
        ++control_->truncations;
        return native_->truncateCurrent(length);
    }
    IoStatus flushWriter() override { return native_->flushWriter(); }
    IoStatus rotate() override { return native_->rotate(); }
    std::optional<SourceKey> writerSource() override { return native_->writerSource(); }
    void suspendWriter() noexcept override { native_->suspendWriter(); }
    void closeWriter() noexcept override { native_->closeWriter(); }
    bool tryDebugOutput(std::string_view) noexcept override
    {
        const std::lock_guard lock{control_->mutex};
        ++control_->debugLines;
        control_->changed.notify_all();
        return true;
    }
    LogLocation location() override { return native_->location(); }
    std::shared_ptr<SnapshotSource> openSnapshotSource() override
    {
        return noSource_ ? nullptr : native_->openSnapshotSource();
    }
    WriterState writerState(ProcessRole role) override { return native_->writerState(role); }
    SlotStamp inspectSlot(ProcessRole role, LogSlot slot) override { return native_->inspectSlot(role, slot); }
    SlotRead readSlot(ProcessRole role, LogSlot slot) override { return native_->readSlot(role, slot); }
    ArchiveDestination prepareArchive(const std::filesystem::path& target) override
    {
        return native_->prepareArchive(target);
    }

private:
    std::unique_ptr<LogPlatform> native_;
    std::shared_ptr<StorageControl> control_;
    bool noSource_;
};

class ReleaseBarrier {
public:
    explicit ReleaseBarrier(StorageControl& control) : control_(control) { control_.holdBarrier(); }
    ~ReleaseBarrier() { control_.releaseBarrier(); }
    ReleaseBarrier(const ReleaseBarrier&) = delete;
    ReleaseBarrier& operator=(const ReleaseBarrier&) = delete;

private:
    StorageControl& control_;
};

class CapturingCoordinator final : public FlushCoordinator {
public:
    explicit CapturingCoordinator(const ProcessLog& log) : native_(log) {}

    std::optional<WriterIdentity> currentWriter(ProcessRole role) override
    {
        const auto position = ++lookups;
        if (position <= failThrough.load() || position == failLookup.load()) {
            throw std::bad_alloc{};
        }
        return native_.currentWriter(role);
    }

    FlushAttempt flushForSnapshot(const WriterIdentity& identity, const SnapshotFlushContext& context) override
    {
        if (failFlush.load()) {
            ++failedFlushes;
            throw std::bad_alloc{};
        }
        {
            const std::lock_guard lock{mutex_};
            entered_ = true;
            changed_.notify_all();
        }
        auto attempted = native_.flushForSnapshot(identity, context);
        {
            const std::lock_guard lock{mutex_};
            latest_ = attempted;
            ++finished_;
            changed_.notify_all();
        }
        return attempted;
    }

    bool waitForEntry()
    {
        std::unique_lock lock{mutex_};
        return changed_.wait_for(lock, 800ms, [this] { return entered_; });
    }

    bool waitForExit(unsigned expected)
    {
        std::unique_lock lock{mutex_};
        return changed_.wait_for(lock, 1300ms, [this, expected] { return finished_ >= expected; });
    }

    FlushAttempt latest()
    {
        const std::lock_guard lock{mutex_};
        return latest_;
    }

    std::atomic<unsigned> lookups{0};
    std::atomic<unsigned> failLookup{0};
    std::atomic<unsigned> failThrough{0};
    std::atomic<bool> failFlush{false};
    std::atomic<unsigned> failedFlushes{0};

private:
    LocalFlushCoordinator native_;
    std::mutex mutex_;
    std::condition_variable changed_;
    bool entered_ = false;
    unsigned finished_ = 0;
    FlushAttempt latest_{FlushResult::Closed, {}, {}};
};

FlushResult publicFlush(ProcessLog* writer, std::chrono::milliseconds timeout)
{
    return writer->flush(timeout);
}

FaultReport snapshotReport(LogReader* reader, CancelFlag stop)
{
    return reader->faultReport(kWidget, std::move(stop));
}

enum class PriorBarrier { Waiting, TimedOut };

void checkCancelledWaitingBehindBarrier(PriorBarrier prior, bool userCancellation)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto storage = std::make_shared<StorageControl>();
    ManagedLog writer{R::Widget, std::make_unique<ControlledPlatform>(sandbox, storage)};
    ASSERT_EQ(writer.start(), StartResult::Started);
    EXPECT_EQ(writer.sink().trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    auto coordinator = std::make_shared<CapturingCoordinator>(writer);
    LogReader reader{sandbox.platform(), coordinator};
    auto stop = std::make_shared<std::atomic<bool>>(false);

    std::future<FlushResult> existing;
    std::future<FaultReport> request;
    const ReleaseBarrier release{*storage};
    existing = std::async(std::launch::async, publicFlush, &writer, prior == PriorBarrier::Waiting ? 700ms : 35ms);
    ASSERT_TRUE(storage->waitForPause());
    if (prior == PriorBarrier::TimedOut) {
        ASSERT_EQ(existing.get(), FlushResult::Timeout);
    }
    const auto generation = storage->generation.load();
    const auto marks = storage->barriers.load();
    request = std::async(std::launch::async, snapshotReport, &reader, stop);
    ASSERT_TRUE(coordinator->waitForEntry());
    EXPECT_EQ(request.wait_for(20ms), std::future_status::timeout);
    if (userCancellation) {
        stop->store(true, std::memory_order_release);
    }
    ASSERT_TRUE(coordinator->waitForExit(1));
    const auto result = request.get();
    EXPECT_EQ(result.status, userCancellation ? ReadStatus::Cancelled : ReadStatus::Ready);
    if (!userCancellation) {
        EXPECT_TRUE(result.incomplete);
        EXPECT_EQ(result.refresh[0], RefreshStatus::Unconfirmed);
    }
    const auto rejected = coordinator->latest();
    EXPECT_EQ(rejected.status, FlushResult::Timeout);
    EXPECT_FALSE(rejected.issued);
    EXPECT_FALSE(rejected.receipt);
    storage->releaseBarrier();
    if (prior == PriorBarrier::Waiting) {
        EXPECT_EQ(existing.get(), FlushResult::Complete);
    }
    EXPECT_EQ(storage->barriers.load(), marks);
    const auto next = reader.faultReport(kWidget);
    ASSERT_EQ(next.refresh[0], RefreshStatus::Complete);
    const auto accepted = coordinator->latest();
    ASSERT_TRUE(accepted.issued && accepted.receipt);
    EXPECT_EQ(accepted.issued->generation, generation + 1);
    EXPECT_EQ(storage->barriers.load(), marks + 1);
}

void checkCancelledAfterPublication()
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto storage = std::make_shared<StorageControl>();
    ManagedLog writer{R::Widget, std::make_unique<ControlledPlatform>(sandbox, storage)};
    ASSERT_EQ(writer.start(), StartResult::Started);
    EXPECT_EQ(writer.sink().trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    auto coordinator = std::make_shared<CapturingCoordinator>(writer);
    LogReader reader{sandbox.platform(), coordinator};
    auto stop = std::make_shared<std::atomic<bool>>(false);
    std::future<FaultReport> request;
    const ReleaseBarrier release{*storage};
    request = std::async(std::launch::async, snapshotReport, &reader, stop);
    ASSERT_TRUE(storage->waitForPause());
    const auto generation = storage->generation.load();
    const auto marks = storage->barriers.load();
    stop->store(true, std::memory_order_release);
    ASSERT_TRUE(coordinator->waitForExit(1));
    EXPECT_EQ(request.get().status, ReadStatus::Cancelled);
    const auto abandoned = coordinator->latest();
    ASSERT_TRUE(abandoned.issued);
    EXPECT_EQ(abandoned.issued->generation, generation);
    EXPECT_FALSE(abandoned.receipt);
    storage->releaseBarrier();
    const auto next = reader.faultReport(kWidget);
    EXPECT_EQ(next.refresh[0], RefreshStatus::Complete);
    const auto accepted = coordinator->latest();
    ASSERT_TRUE(accepted.issued && accepted.receipt);
    EXPECT_EQ(accepted.issued->generation, generation + 1);
    EXPECT_EQ(storage->barriers.load(), marks + 1);
}

TEST(ProcessLogs, CancelBeforeBarrier)
{
    checkCancelledWaitingBehindBarrier(PriorBarrier::Waiting, true);
    checkCancelledWaitingBehindBarrier(PriorBarrier::TimedOut, true);
    checkCancelledWaitingBehindBarrier(PriorBarrier::TimedOut, false);
    checkCancelledAfterPublication();
}

TEST(ProcessLogs, RecoveredWriterSource)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto probe = std::make_shared<StorageControl>();
    probe->unavailable.store(true);
    ManagedLog writer{R::Widget, std::make_unique<ControlledPlatform>(sandbox, probe)};
    ASSERT_EQ(writer.start(), StartResult::Started);
    auto coordinator = std::make_shared<CapturingCoordinator>(writer);
    ASSERT_TRUE(probe->waitForDebug(1));
    auto identity = coordinator->currentWriter(R::Widget);
    ASSERT_TRUE(identity);
    EXPECT_FALSE(identity->source);
    ASSERT_EQ(writer.sink().trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
    ASSERT_TRUE(probe->waitForDebug(2));
    probe->unavailable.store(false);
    probe->milliseconds.fetch_add(1200);
    ASSERT_EQ(writer.sink().trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
    ASSERT_TRUE(probe->waitForRecovery());
    ASSERT_EQ(probe->barriers.load(), 0u);
    identity = coordinator->currentWriter(R::Widget);
    ASSERT_TRUE(identity && identity->source);

    LogReader reader{sandbox.platform(), coordinator};
    const auto first = reader.faultReport(kWidget);
    ASSERT_EQ(first.status, ReadStatus::Ready);
    EXPECT_EQ(first.refresh[0], RefreshStatus::Incomplete);
    const auto barrier = coordinator->latest();
    ASSERT_TRUE(barrier.issued && barrier.receipt);
    EXPECT_TRUE(barrier.issued->writer == *identity);
    EXPECT_TRUE(barrier.receipt->ticket == *barrier.issued);
    EXPECT_EQ(barrier.receipt->status, FlushResult::Incomplete);
    EXPECT_EQ(barrier.issued->generation, 1u);
    const auto read = sandbox.platform()->readSlot(R::Widget, L::Current);
    EXPECT_NE(read.bytes.find("\"result\":\"recovered\""), std::string::npos);
    EXPECT_NE(read.bytes.find("\"count\":1,\"event\":\"storage\""), std::string::npos);

    probe->rejectAppend.store(true);
    ASSERT_EQ(writer.sink().trySubmit(event(K::ProcessExit)), SubmitResult::Accepted);
    ASSERT_TRUE(probe->waitForDebug(4));
    const auto lost = coordinator->currentWriter(R::Widget);
    ASSERT_TRUE(lost);
    EXPECT_FALSE(lost->source);
    EXPECT_EQ(reader.faultReport(kWidget).refresh[0], RefreshStatus::Unconfirmed);
    EXPECT_EQ(probe->barriers.load(), 1u);
}

QByteArray recordBytes(const detail::Record& record)
{
    return QByteArray::fromStdString(detail::encodeRecord(record));
}

enum class TailCase {
    MalformedComplete,
    InconsistentGroup,
    OversizedRetained,
    UnverifiedOrdinary,
    OversizedOrdinary,
    SameCounts,
    HigherRepeats,
    IncompleteCounts,
};

void checkRetainedTail(TailCase scenario)
{
    SCOPED_TRACE(static_cast<unsigned>(scenario));
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    auto fault = event(K::Fault, Result::Failed);
    fault.reason = Reason::Io;
    fault.fault = FaultFacts{R::Receiver, Stage::Device, Certainty::Confirmed, {}, {}, {}, {}, {}};
    constexpr std::uint32_t knownRepeats = 8;
    QByteArray backup;
    for (std::uint32_t sequence = 1; sequence <= knownRepeats + 1; ++sequence) {
        backup += encoded(R::Watchdog, fault, sequence, 23);
    }
    const bool ordinary = scenario == TailCase::UnverifiedOrdinary || scenario == TailCase::OversizedOrdinary;
    const bool incomplete = scenario == TailCase::HigherRepeats || scenario == TailCase::IncompleteCounts;
    detail::Retention kept{{23, 1, kTime}, scenario == TailCase::InconsistentGroup ? 2u : 1u,
                           scenario == TailCase::HigherRepeats ? 12u : knownRepeats, 0, false,
                           scenario == TailCase::IncompleteCounts};
    const auto prefix = ordinary ? encoded(R::Watchdog, event(K::ProcessStart), 11, 24)
                                 : recordBytes({fault, R::Watchdog, {24, 11, kTime}, {}, kept, {}});
    auto end = event(K::Retained);
    end.count = 1;
    const auto footer = recordBytes({end, R::Watchdog, {24, 12, kTime}, {}, {}, {}});
    const auto pending = ordinary ? encoded(R::Watchdog, event(K::ProcessExit), 12, 24) : footer;
    QByteArray tail = pending.left(pending.size() / 2);
    if (scenario == TailCase::MalformedComplete) {
        tail = "{\"synthetic\":\"contamination\"}\n";
    } else if (scenario == TailCase::OversizedRetained || scenario == TailCase::OversizedOrdinary) {
        tail = QByteArray(static_cast<int>(detail::kRecordLimit), 'x');
    }
    ASSERT_TRUE(writeContents(sandbox.slot(R::Watchdog, L::Backup), backup));
    ASSERT_TRUE(writeContents(sandbox.slot(R::Watchdog, L::Current), prefix + tail));
    auto probe = std::make_shared<StorageControl>();
    ManagedLog writer{R::Watchdog, std::make_unique<ControlledPlatform>(sandbox, probe)};
    ASSERT_EQ(writer.start(), StartResult::Started);
    EXPECT_EQ(writer.sink().trySubmit(event(K::ProcessReady)), SubmitResult::Accepted);
    const auto rejected = ordinary || scenario == TailCase::MalformedComplete
        || scenario == TailCase::InconsistentGroup || scenario == TailCase::OversizedRetained;
    EXPECT_EQ(writer.close(), rejected || incomplete ? FlushResult::Incomplete : FlushResult::Complete);
    EXPECT_TRUE(contents(sandbox.slot(R::Watchdog, L::Backup)) == backup);
    const auto current = contents(sandbox.slot(R::Watchdog, L::Current));
    if (rejected) {
        EXPECT_EQ(probe->truncations.load(), 0u);
        EXPECT_TRUE(current == prefix + tail);
        EXPECT_TRUE(probe->waitForDebug(1));
    } else {
        EXPECT_EQ(probe->truncations.load(), 1u);
        EXPECT_TRUE(current.contains("\"event\":\"retained\""));
        EXPECT_TRUE(current.contains("\"event\":\"ready\""));
        LogReader reader{sandbox.platform()};
        const auto report = reader.faultReport(kWatchdog);
        ASSERT_EQ(report.status, ReadStatus::Ready);
        ASSERT_EQ(report.groups.size(), 1u);
        EXPECT_EQ(report.groups.front().repeats, knownRepeats);
        EXPECT_EQ(report.groups.front().countIncomplete, incomplete);
        EXPECT_EQ(report.incomplete, incomplete);
        const auto exported = reader.exportZip({kWatchdog, sandbox.archive(), {}});
        ASSERT_EQ(exported.status, ExportStatus::Exported);
        EXPECT_EQ(exported.incomplete, incomplete);
    }
}

TEST(ProcessLogs, DamagedRetainedTail)
{
    for (const auto scenario : {TailCase::MalformedComplete, TailCase::InconsistentGroup, TailCase::OversizedRetained,
                                TailCase::UnverifiedOrdinary, TailCase::OversizedOrdinary, TailCase::SameCounts,
                                TailCase::HigherRepeats, TailCase::IncompleteCounts}) {
        checkRetainedTail(scenario);
    }
}

TEST(ProcessLogs, ProbeFailure)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    ManagedLog writer{R::Widget, sandbox.platform()};
    ASSERT_EQ(writer.start(), StartResult::Started);
    ASSERT_EQ(writer.sink().trySubmit(event(K::ProcessStart)), SubmitResult::Accepted);
    ASSERT_EQ(writer.flush(), FlushResult::Complete);
    auto coordinator = std::make_shared<CapturingCoordinator>(writer);
    LogReader reader{sandbox.platform(), coordinator};
    coordinator->failThrough.store(2);
    const auto neverKnown = reader.faultReport(kWidget);
    EXPECT_EQ(neverKnown.status, ReadStatus::Ready);
    EXPECT_EQ(neverKnown.refresh[0], RefreshStatus::Unknown);
    EXPECT_TRUE(neverKnown.incomplete);

    coordinator->failLookup.store(coordinator->lookups.load() + 2);
    const auto lost = reader.faultReport(kWidget);
    EXPECT_EQ(lost.status, ReadStatus::Ready);
    EXPECT_EQ(lost.refresh[0], RefreshStatus::Unconfirmed);
    EXPECT_TRUE(lost.incomplete);

    coordinator->failLookup.store(coordinator->lookups.load() + 2);
    coordinator->failFlush.store(true);
    const auto failedAfterIdentity = reader.faultReport(kWidget);
    EXPECT_EQ(coordinator->failedFlushes.load(), 1u);
    EXPECT_EQ(failedAfterIdentity.status, ReadStatus::Ready);
    EXPECT_EQ(failedAfterIdentity.refresh[0], RefreshStatus::Unconfirmed);
    EXPECT_TRUE(failedAfterIdentity.incomplete);

    coordinator->failFlush.store(false);
    const auto recovered = reader.faultReport(kWidget);
    EXPECT_EQ(recovered.refresh[0], RefreshStatus::Complete);
    EXPECT_FALSE(recovered.incomplete);
}

TEST(ProcessLogs, AbsentPlatformDestination)
{
    Sandbox sandbox;
    ASSERT_TRUE(sandbox.valid());
    const auto archive = sandbox.archive();
    const auto path = pathText(archive);
    const QByteArray original{"a previous synthetic archive"};
    ASSERT_TRUE(writeContents(path, original));
    auto stop = std::make_shared<std::atomic<bool>>(true);
    LogReader absent{nullptr};
    EXPECT_EQ(absent.exportZip({RoleSet{0}, L"relative.zip", stop}).status, ExportStatus::InvalidSelection);
    const std::vector<std::filesystem::path> invalid{
        {}, L"relative.zip", L"\\\\server\\share\\sample.zip", L"\\\\?\\C:\\sample.zip",
        L"C:\\diagnostics\\..\\sample.zip", L"C:\\diagnostics\\\\sample.zip",
        L"C:\\NUL.zip", L"C:\\diagnostics\\data:stream.zip", archive.parent_path() / L"sample.json",
    };
    for (const auto& destination : invalid) {
        const auto result = absent.exportZip({kWidget, destination, stop});
        EXPECT_EQ(result.status, ExportStatus::InvalidDestination);
        EXPECT_FALSE(result.phase);
        EXPECT_EQ(result.fileCount, 0u);
    }
    const auto unchecked = absent.exportZip({kWidget, archive, stop});
    EXPECT_EQ(unchecked.status, ExportStatus::WriteFailed);
    EXPECT_EQ(unchecked.phase, ExportPhase::Temporary);
    EXPECT_EQ(unchecked.fileCount, 0u);
    LogReader noSource{std::make_unique<ControlledPlatform>(sandbox, std::make_shared<StorageControl>(), true)};
    EXPECT_EQ(noSource.exportZip({kWidget, archive, stop}).status, ExportStatus::Cancelled);
    const auto unreadable = noSource.exportZip({kWidget, archive, {}});
    EXPECT_EQ(unreadable.status, ExportStatus::ReadFailed);
    EXPECT_FALSE(unreadable.phase);
    EXPECT_TRUE(contents(path) == original);
    EXPECT_EQ(QDir(sandbox.base()).entryList(QDir::Files | QDir::Hidden).size(), 1);
    EXPECT_FALSE(QDir(sandbox.base() + QStringLiteral("/MoteDeck")).exists());
}

} // namespace
} // namespace motedeck::diagnostics::test
