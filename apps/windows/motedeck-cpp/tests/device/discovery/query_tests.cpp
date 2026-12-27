#include "allocation.h"
#include "fixtures.h"

#include <gtest/gtest.h>

#include <condition_variable>
#include <thread>

namespace motedeck::device::test {
namespace {

using namespace std::chrono_literals;

TEST(Queries, SettleOnceAndDrain)
{
    constexpr auto tenth = 10s;
    constexpr MonotonicDuration tick{1};
    for (const auto offset : {-tick, MonotonicDuration::zero(), tick}) {
        Harness harness;
        EXPECT_EQ(harness.catalog.poll().status, PollStatus::Idle);
        EXPECT_EQ(harness.catalog.cancel().status, CancelStatus::NoRequest);
        EXPECT_EQ(harness.catalog.poll().cleanup.state, CleanupState::None);

        harness.source->next = ownBatch({record()});
        ASSERT_FALSE(harness.catalog.startRefresh(profile).failure.has_value());
        EXPECT_EQ(harness.catalog.poll().status, PollStatus::Pending);
        EXPECT_EQ(harness.catalog.poll().cleanup.state, CleanupState::Pending);
        EXPECT_TRUE(isFailure(harness.catalog.startRefresh(profile).failure, Step::Request, Reason::Busy));

        harness.clock.set(tenth + offset);
        harness.worker.complete();
        harness.clock.set(tenth + 2 * tick);
        EXPECT_TRUE(isFailure(harness.catalog.startRefresh(profile).failure, Step::Request, Reason::Busy));
        const auto result = harness.catalog.poll();
        if (offset < MonotonicDuration::zero()) {
            EXPECT_EQ(result.status, PollStatus::Success);
            EXPECT_EQ(harness.source->reads, 1);
            ASSERT_EQ(harness.catalog.view().rows().size(), 1U);
            EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[0], keyA, nameBit(NameClass::Chromecast),
                                   Link::Connected));
        } else {
            EXPECT_EQ(result.status, PollStatus::Failure);
            EXPECT_TRUE(isFailure(result.failure, Step::Request, Reason::Timeout));
            EXPECT_EQ(harness.source->reads, 0);
        }
        EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
        EXPECT_EQ(harness.catalog.poll().status, PollStatus::Idle);
        EXPECT_EQ(harness.catalog.cancel().status, CancelStatus::NoRequest);
    }

    enum class Scenario { Success, Failure, FailedCancelled, Pending, Expired };
    for (const bool close : {false, true}) {
        for (const auto scenario : {Scenario::Success, Scenario::Failure, Scenario::FailedCancelled,
                                    Scenario::Pending, Scenario::Expired}) {
            const auto reason = scenario == Scenario::FailedCancelled ? Reason::Cancelled : Reason::System;
            const auto failure = Failure{Step::ReadPaired, reason, SystemError{ErrorDomain::HResult, 7}};
            const bool failed = scenario == Scenario::Failure || scenario == Scenario::FailedCancelled;
            Harness harness;
            harness.source->next = failed ? PairedRead(failure) : PairedRead(ownBatch({}));
            ASSERT_FALSE(harness.catalog.startRefresh(profile, MonotonicTime(3s)).failure.has_value());
            if (scenario == Scenario::Success || failed) {
                harness.worker.complete();
                harness.clock.set(4s);
            } else if (scenario == Scenario::Expired) {
                harness.clock.set(3s);
            }
            CancelResult withdrawal;
            if (close) {
                const auto result = harness.catalog.close();
                EXPECT_EQ(result.status, CloseStatus::Closing);
                withdrawal = result.withdrawal;
                EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Closed);
                EXPECT_EQ(harness.catalog.poll().status, PollStatus::Closed);
                EXPECT_EQ(harness.catalog.cancel().status, CancelStatus::Closed);
                EXPECT_EQ(harness.catalog.close().status, CloseStatus::AlreadyClosing);
                EXPECT_TRUE(isFailure(harness.catalog.startRefresh(profile).failure, Step::Request, Reason::Closed));
            } else {
                withdrawal = harness.catalog.cancel();
            }
            EXPECT_EQ(withdrawal.status, CancelStatus::Retired);
            EXPECT_TRUE(harness.catalog.view().rows().empty());
            EXPECT_FALSE(harness.catalog.view().round().has_value());
            switch (scenario) {
            case Scenario::Success:
                EXPECT_FALSE(withdrawal.failure.has_value());
                EXPECT_EQ(withdrawal.cleanup.state, CleanupState::Confirmed);
                break;
            case Scenario::Failure:
            case Scenario::FailedCancelled:
                EXPECT_TRUE(isFailure(withdrawal.failure, failure.step, failure.reason, failure.system));
                EXPECT_EQ(withdrawal.cleanup.state, CleanupState::Confirmed);
                if (!close) {
                    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Failed);
                    EXPECT_TRUE(isFailure(harness.catalog.view().failure(), failure.step, failure.reason,
                                          failure.system));
                }
                break;
            case Scenario::Pending:
                EXPECT_TRUE(isFailure(withdrawal.failure, Step::Request, Reason::Cancelled));
                EXPECT_EQ(withdrawal.cleanup.state, CleanupState::Pending);
                if (!close) {
                    EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Cancelled);
                    EXPECT_FALSE(harness.catalog.view().failure().has_value());
                }
                break;
            case Scenario::Expired:
                EXPECT_TRUE(isFailure(withdrawal.failure, Step::Request, Reason::Timeout));
                EXPECT_EQ(withdrawal.cleanup.state, CleanupState::Pending);
                break;
            }
            harness.worker.complete();
            if (close) {
                EXPECT_EQ(harness.catalog.waitClosed().status, WaitStatus::ClosedConfirmed);
                EXPECT_EQ(harness.catalog.close().status, CloseStatus::AlreadyClosed);
            } else {
                EXPECT_EQ(harness.catalog.poll().status, PollStatus::Idle);
                EXPECT_EQ(harness.catalog.cancel().status, CancelStatus::NoRequest);
            }
        }
    }

    Harness empty;
    EXPECT_EQ(empty.catalog.close().withdrawal.status, CancelStatus::NoRequest);

    Harness shorter;
    ASSERT_FALSE(shorter.catalog.startRefresh(profile, MonotonicTime(3s)).failure);
    shorter.clock.set(3s);
    const auto expired = shorter.catalog.poll();
    EXPECT_EQ(expired.status, PollStatus::Failure);
    EXPECT_TRUE(isFailure(expired.failure, Step::Request, Reason::Timeout));
    EXPECT_EQ(expired.cleanup.state, CleanupState::Pending);
    EXPECT_EQ(shorter.catalog.close().withdrawal.status, CancelStatus::AlreadyConsumed);
}

class BlockingSource final : public PairedSource {
public:
    explicit BlockingSource(bool cleanupFailure) : m_cleanupFailure(cleanupFailure) {}

    PairedRead read(const QueryControl& control) override
    {
        std::unique_lock lock(m_mutex);
        m_thread = std::this_thread::get_id();
        ++m_reads;
        m_changed.notify_all();
        m_changed.wait(lock, [this] { return m_released; });
        lock.unlock();
        if (m_cleanupFailure) {
            control.reportCleanupFailure(system);
            control.reportCleanupFailure(SystemError{ErrorDomain::Win32, 33});
        }
        return ownBatch({record()});
    }

    bool waitEntered()
    {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, 5s, [this] { return m_thread != std::thread::id{}; });
    }

    std::thread::id thread() const
    {
        std::lock_guard lock(m_mutex);
        return m_thread;
    }

    int reads() const
    {
        std::lock_guard lock(m_mutex);
        return m_reads;
    }

    void release() noexcept
    {
        std::lock_guard lock(m_mutex);
        m_released = true;
        m_changed.notify_all();
    }

    static constexpr SystemError system{ErrorDomain::HResult, 0x80004005U};

private:
    std::condition_variable m_changed;
    mutable std::mutex m_mutex;
    std::thread::id m_thread{};
    int m_reads = 0;
    bool m_released = false;
    const bool m_cleanupFailure;
};

struct ReleaseOnExit {
    BlockingSource& source;
    ~ReleaseOnExit() { source.release(); }
};

template<class Predicate>
CatalogPoll awaitPoll(Catalog& catalog, Predicate condition)
{
    const auto deadline = std::chrono::steady_clock::now() + 5s;
    do {
        auto result = catalog.poll();
        if (condition(result)) {
            return result;
        }
        std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return catalog.poll();
}

TEST(Queries, LateCleanup)
{
    for (const bool consumeFirst : {false, true}) {
        auto source = std::make_shared<BlockingSource>(true);
        auto clock = std::make_unique<ManualClock>();
        auto& time = *clock;
        Catalog catalog(source, std::move(clock));
        const ReleaseOnExit release{*source};
        ASSERT_FALSE(catalog.startRefresh(profile).failure.has_value());
        ASSERT_TRUE(source->waitEntered());

        time.set(10s);
        if (consumeFirst) {
            const auto result = catalog.poll();
            EXPECT_EQ(result.status, PollStatus::Failure);
            EXPECT_TRUE(isFailure(result.failure, Step::Request, Reason::Timeout));
            EXPECT_EQ(result.cleanup.state, CleanupState::Pending);
            EXPECT_EQ(catalog.poll().status, PollStatus::Draining);
            EXPECT_EQ(catalog.cancel().status, CancelStatus::AlreadyConsumed);
            EXPECT_TRUE(isFailure(catalog.startRefresh(profile).failure, Step::Request, Reason::Busy));
        }
        source->release();
        const auto wait = std::chrono::steady_clock::now() + 5s;
        StartResult sealed;
        do {
            sealed = catalog.startRefresh(profile);
            if (sealed.cleanup.state == CleanupState::Unconfirmed) {
                break;
            }
            EXPECT_TRUE(sealed.failure.has_value());
            std::this_thread::sleep_for(1ms);
        } while (std::chrono::steady_clock::now() < wait);
        EXPECT_EQ(sealed.cleanup.state, CleanupState::Unconfirmed);
        EXPECT_TRUE(sealed.cleanup.cleanupFailed);
        EXPECT_TRUE(isFailure(sealed.failure, Step::Cleanup, Reason::CleanupFailed, BlockingSource::system));

        const auto result = catalog.poll();
        if (consumeFirst) {
            EXPECT_EQ(result.status, PollStatus::Sealed);
            EXPECT_FALSE(result.failure.has_value());
        } else {
            EXPECT_EQ(result.status, PollStatus::Failure);
            EXPECT_TRUE(isFailure(result.failure, Step::Request, Reason::Timeout));
            EXPECT_EQ(catalog.poll().status, PollStatus::Sealed);
        }
        EXPECT_TRUE(isFailure(result.cleanup.error, Step::Cleanup, Reason::CleanupFailed, BlockingSource::system));
        EXPECT_TRUE(isFailure(catalog.view().failure(), Step::Request, Reason::Timeout));
        EXPECT_EQ(catalog.cancel().status, CancelStatus::NoRequest);
        EXPECT_EQ(catalog.close().status, CloseStatus::Closing);
        for (const auto closed : {catalog.waitClosed(), catalog.waitClosed()}) {
            EXPECT_EQ(closed.status, WaitStatus::ClosedUnconfirmed);
            EXPECT_TRUE(isFailure(closed.cleanup.error, Step::Cleanup, Reason::CleanupFailed, BlockingSource::system));
        }
        EXPECT_TRUE(isFailure(catalog.startRefresh(profile).failure, Step::Request, Reason::Closed));
        EXPECT_EQ(source->reads(), 1);
    }

    auto source = std::make_shared<BlockingSource>(false);
    auto clock = std::make_unique<ManualClock>();
    auto& time = *clock;
    Catalog catalog(source, std::move(clock));
    const ReleaseOnExit release{*source};
    ASSERT_FALSE(catalog.startRefresh(profile).failure.has_value());
    ASSERT_TRUE(source->waitEntered());
    time.set(10s);
    EXPECT_TRUE(isFailure(catalog.poll().failure, Step::Request, Reason::Timeout));
    EXPECT_EQ(catalog.poll().status, PollStatus::Draining);
    source->release();
    const auto idle = awaitPoll(catalog, [](const CatalogPoll& result) { return result.status == PollStatus::Idle; });
    ASSERT_EQ(idle.status, PollStatus::Idle);
    EXPECT_EQ(idle.cleanup.state, CleanupState::Confirmed);
    ASSERT_FALSE(catalog.startRefresh(profile).failure.has_value());
    const auto again = awaitPoll(catalog, [](const CatalogPoll& result) { return result.status == PollStatus::Success; });
    EXPECT_EQ(again.status, PollStatus::Success);
    EXPECT_EQ(source->reads(), 2);
    EXPECT_EQ(catalog.cancel().status, CancelStatus::NoRequest);
    EXPECT_EQ(catalog.view().phase(), CatalogPhase::Cancelled);
}

struct UnusedWorkFactory {
    QuerySlot<int>::Work operator()() const { return {}; }
};

void ignoreAcceptance() noexcept {}

class WorkGate {
public:
    void arriveAndWait() noexcept
    {
        std::unique_lock lock(m_mutex);
        m_arrived = true;
        m_changed.notify_all();
        m_changed.wait(lock, [this] { return m_released; });
    }

    bool waitForArrival()
    {
        std::unique_lock lock(m_mutex);
        return m_changed.wait_for(lock, 5s, [this] { return m_arrived; });
    }

    void release() noexcept
    {
        std::lock_guard lock(m_mutex);
        m_released = true;
        m_changed.notify_all();
    }

private:
    std::mutex m_mutex;
    std::condition_variable m_changed;
    bool m_arrived = false;
    bool m_released = false;
};

struct BlockingPayload {
    WorkGate& returned;
    WorkGate& deleted;
    bool failCleanup;

    struct Deleter {
        WorkGate& gate;
        void operator()(const int* value) const noexcept
        {
            gate.arriveAndWait();
            delete value;
        }
    };

    QuerySlot<int>::Outcome operator()(const QueryControl& control) const
    {
        returned.arriveAndWait();
        if (failCleanup) {
            control.reportCleanupFailure(BlockingSource::system);
        }
        return std::shared_ptr<const int>(new int(7), Deleter{deleted});
    }
};

class PendingCompletion {
public:
    PendingCompletion(ManualWorker& worker, WorkGate& returned, WorkGate& deleted)
        : m_returned(returned), m_deleted(deleted), m_thread(&ManualWorker::complete, &worker)
    {
    }

    ~PendingCompletion() { finish(); }

    void finish()
    {
        m_returned.release();
        m_deleted.release();
        if (m_thread.joinable()) {
            m_thread.join();
        }
    }

private:
    WorkGate& m_returned;
    WorkGate& m_deleted;
    std::thread m_thread;
};

TEST(Queries, DiscardedPayloadCleanup)
{
    enum class Scenario { Timeout, Cancelled, FailedCleanup };
    for (const auto scenario : {Scenario::Timeout, Scenario::Cancelled, Scenario::FailedCleanup}) {
        SCOPED_TRACE(static_cast<int>(scenario));
        auto clock = std::make_unique<ManualClock>();
        auto& time = *clock;
        auto worker = std::make_unique<ManualWorker>();
        auto& runner = *worker;
        WorkGate returned;
        WorkGate deleted;
        QuerySlot<int> slot(std::move(clock), std::move(worker));
        const bool failedCleanup = scenario == Scenario::FailedCleanup;
        const BlockingPayload payload{returned, deleted, failedCleanup};
        ASSERT_FALSE(slot.start(profile, nullptr, {}, [&payload] { return payload; }, ignoreAcceptance).failure);
        PendingCompletion completion(runner, returned, deleted);
        ASSERT_TRUE(returned.waitForArrival());

        if (scenario == Scenario::Timeout) {
            time.set(10s);
            EXPECT_TRUE(isFailure(slot.poll().failure, Step::Request, Reason::Timeout));
        } else if (scenario == Scenario::Cancelled) {
            EXPECT_TRUE(isFailure(slot.cancel().failure, Step::Request, Reason::Cancelled));
        }
        returned.release();
        ASSERT_TRUE(deleted.waitForArrival());
        if (failedCleanup) {
            const auto result = slot.poll();
            EXPECT_EQ(result.status, PollStatus::Failure);
            EXPECT_TRUE(isFailure(result.failure, Step::Cleanup, Reason::CleanupFailed, BlockingSource::system));
            EXPECT_FALSE(result.value);
        }
        const auto draining = slot.poll();
        EXPECT_EQ(draining.status, PollStatus::Draining);
        EXPECT_EQ(draining.cleanup.state, CleanupState::Pending);
        const auto retry = slot.start(profile, nullptr, {}, UnusedWorkFactory{}, ignoreAcceptance);
        if (failedCleanup) {
            EXPECT_TRUE(isFailure(retry.failure, Step::Cleanup, Reason::CleanupFailed, BlockingSource::system));
        } else {
            EXPECT_TRUE(isFailure(retry.failure, Step::Request, Reason::Busy));
        }
        completion.finish();
        const auto finished = slot.poll();
        EXPECT_EQ(finished.status, failedCleanup ? PollStatus::Sealed : PollStatus::Idle);
        EXPECT_EQ(finished.cleanup.state, failedCleanup ? CleanupState::Unconfirmed : CleanupState::Confirmed);
        if (!failedCleanup && retry.failure) {
            ASSERT_FALSE(slot.start(profile, nullptr, {}, [&payload] { return payload; }, ignoreAcceptance).failure);
            runner.complete();
            const auto result = slot.poll();
            EXPECT_EQ(result.status, PollStatus::Success);
            EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
            ASSERT_TRUE(result.value);
            EXPECT_EQ(*result.value, 7);
        }
        EXPECT_EQ(slot.close().status, CloseStatus::Closing);
        EXPECT_EQ(slot.waitClosed().status, failedCleanup ? WaitStatus::ClosedUnconfirmed : WaitStatus::ClosedConfirmed);
    }
}

void expectTargetParsingCapacity()
{
    const config::EntityKey key{keyA};
    std::size_t allocations = 0;
    bool parsed = false;
    {
        const AllocationProbe probe;
        const auto& result = config::parseEntityKey(key.text);
        parsed = std::holds_alternative<config::EntityKey>(result);
        allocations = probe.count();
    }
    ASSERT_TRUE(parsed);
    ASSERT_GT(allocations, 0U);
    ::testing::Test::RecordProperty("target_parse_allocation_points", static_cast<int>(allocations));

    QuerySlot<int> slot({}, {});
    for (std::size_t index = 0; index < allocations; ++index) {
        SCOPED_TRACE(index);
        StartResult start;
        std::size_t attempts = 0;
        {
            const AllocationProbe probe(static_cast<std::ptrdiff_t>(index));
            start = slot.start(profile, &key, {}, UnusedWorkFactory{}, ignoreAcceptance);
            attempts = probe.count();
        }
        EXPECT_GT(attempts, index);
        EXPECT_TRUE(isFailure(start.failure, Step::Request, Reason::Capacity));
        EXPECT_EQ(start.cleanup.state, CleanupState::None);
        EXPECT_EQ(slot.poll().status, PollStatus::Idle);
    }
}

void expectCandidateCapacity()
{
    Harness harness;
    constexpr auto name = nameBit(NameClass::Chromecast);
    const config::EntityKey previousKey{keyB};
    const auto next = ownBatch({record(containerA)});
    ASSERT_EQ(harness.refresh(PairedBatch{record(containerB)}).status, PollStatus::Success);

    std::size_t providerAllocations = 0;
    bool projected = false;
    {
        const AllocationProbe probe;
        const auto& result = config::entityKeyFromContainer(containerA);
        projected = std::holds_alternative<config::EntityKey>(result);
        providerAllocations = probe.count();
    }
    ASSERT_TRUE(projected);
    ASSERT_GT(providerAllocations, 0U);

    harness.source->next = next;
    ASSERT_FALSE(harness.catalog.startRefresh(profile).failure.has_value());
    std::size_t allocations = 0;
    {
        const AllocationProbe probe;
        harness.worker.complete();
        allocations = probe.count();
    }
    ASSERT_GT(allocations, providerAllocations);
    ::testing::Test::RecordProperty("container_allocation_points", static_cast<int>(providerAllocations));
    ::testing::Test::RecordProperty("candidate_allocation_points", static_cast<int>(allocations));

    CatalogPoll result;
    std::size_t publishAllocations = 0;
    {
        const AllocationProbe probe(0);
        result = harness.catalog.poll();
        publishAllocations = probe.count();
    }
    ASSERT_EQ(result.status, PollStatus::Success);
    EXPECT_EQ(publishAllocations, 0U);
    ASSERT_EQ(harness.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[0], keyA, name, Link::Connected));

    // The prebuilt batch leaves both the provider and publication allocations in the sweep.
    for (std::size_t index = 0; index < allocations; ++index) {
        SCOPED_TRACE(index);
        ASSERT_EQ(harness.refresh(PairedBatch{record(containerB)}).status, PollStatus::Success);
        const auto previousRound = *harness.catalog.view().round();
        ASSERT_TRUE(std::holds_alternative<Eligible>(harness.catalog.checkChoice(previousRound, profile, previousKey)));
        harness.source->next = next;
        ASSERT_FALSE(harness.catalog.startRefresh(profile).failure.has_value());
        EXPECT_TRUE(isFailure(harness.catalog.checkChoice(previousRound, profile, previousKey),
                              Step::Request, Reason::Stale));
        std::size_t attempts = 0;
        {
            const AllocationProbe probe(static_cast<std::ptrdiff_t>(index));
            harness.worker.complete();
            attempts = probe.count();
        }
        result = harness.catalog.poll();
        EXPECT_GT(attempts, index);
        EXPECT_EQ(result.status, PollStatus::Failure);
        EXPECT_TRUE(isFailure(result.failure, Step::Match, Reason::Capacity));
        EXPECT_EQ(result.cleanup.state, CleanupState::Confirmed);
        EXPECT_FALSE(result.cleanup.cleanupFailed);
        EXPECT_EQ(harness.catalog.poll().status, PollStatus::Idle);
        const auto& view = harness.catalog.view();
        EXPECT_EQ(view.phase(), CatalogPhase::Failed);
        EXPECT_TRUE(isFailure(view.failure(), Step::Match, Reason::Capacity));
        ASSERT_EQ(view.rows().size(), 1U);
        EXPECT_TRUE(matchesRow(view.rows()[0], keyB, name, Link::Connected));
        EXPECT_FALSE(view.round().has_value());
        EXPECT_TRUE(isFailure(harness.catalog.checkChoice(previousRound, profile, previousKey),
                              Step::Request, Reason::Stale));
    }
    ASSERT_EQ(harness.refresh(next).status, PollStatus::Success);
    ASSERT_EQ(harness.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(harness.catalog.view().rows()[0], keyA, name, Link::Connected));
}

TEST(Queries, StartFailureAndOwnership)
{
    Harness harness;
    ASSERT_EQ(harness.refresh(PairedBatch{record()}).status, PollStatus::Success);
    const auto ready = *harness.catalog.view().round();

    for (const auto reason : {Reason::Timeout, Reason::StartFailed, Reason::Capacity}) {
        std::optional<MonotonicTime> deadline;
        if (reason == Reason::Timeout) {
            deadline = harness.clock.now();
        }
        harness.worker.behavior = reason == Reason::Capacity ? ManualWorker::StartBehavior::Allocate
            : ManualWorker::StartBehavior::Reject;
        const auto started = harness.catalog.startRefresh(profile, deadline);
        EXPECT_TRUE(isFailure(started.failure, Step::Request, reason));
        EXPECT_EQ(started.cleanup.state, CleanupState::Confirmed);
        EXPECT_EQ(harness.catalog.poll().status, PollStatus::Idle);
        EXPECT_EQ(harness.catalog.view().phase(), CatalogPhase::Failed);
        EXPECT_EQ(harness.catalog.view().rows().size(), 1U);
        EXPECT_TRUE(isFailure(harness.catalog.checkChoice(ready, profile, {keyA}), Step::Request, Reason::Stale));
    }
    EXPECT_EQ(harness.worker.starts, 3);
    EXPECT_EQ(harness.source->reads, 1);

    harness.worker.behavior = ManualWorker::StartBehavior::Accept;
    harness.clock.set(MonotonicTime::max().time_since_epoch());
    EXPECT_TRUE(isFailure(harness.catalog.startRefresh(profile).failure, Step::Request, Reason::Capacity));
    EXPECT_EQ(harness.catalog.poll().status, PollStatus::Idle);

    expectTargetParsingCapacity();
    expectCandidateCapacity();

    Harness failures;
    failures.source->throwsUnexpected = true;
    EXPECT_TRUE(isFailure(failures.refresh(PairedBatch{}).failure, Step::ReadPaired, Reason::Unexpected));
    failures.source->throwsUnexpected = false;
    failures.source->throwsCapacity = true;
    EXPECT_TRUE(isFailure(failures.refresh(PairedBatch{}).failure, Step::ReadPaired, Reason::Capacity));

    auto source = std::make_shared<BlockingSource>(false);
    Catalog threaded(source);
    const ReleaseOnExit release{*source};
    EXPECT_EQ(threaded.waitClosed().status, WaitStatus::NotClosing);
    ASSERT_FALSE(threaded.startRefresh(profile).failure.has_value());
    ASSERT_TRUE(source->waitEntered());
    EXPECT_TRUE(source->thread() != std::this_thread::get_id());
    const auto closing = threaded.close();
    EXPECT_EQ(closing.status, CloseStatus::Closing);
    EXPECT_TRUE(isFailure(closing.withdrawal.failure, Step::Request, Reason::Cancelled));
    EXPECT_EQ(closing.withdrawal.cleanup.state, CleanupState::Pending);
    EXPECT_EQ(threaded.close().status, CloseStatus::AlreadyClosing);
    EXPECT_TRUE(isFailure(threaded.startRefresh(profile).failure, Step::Request, Reason::Closed));
    source->release();
    for (const auto closed : {threaded.waitClosed(), threaded.waitClosed()}) {
        EXPECT_EQ(closed.status, WaitStatus::ClosedConfirmed);
        EXPECT_EQ(closed.cleanup.state, CleanupState::Confirmed);
    }
    EXPECT_EQ(threaded.close().status, CloseStatus::AlreadyClosed);
    EXPECT_TRUE(isFailure(threaded.startRefresh(profile).failure, Step::Request, Reason::Closed));
}

} // namespace
} // namespace motedeck::device::test
