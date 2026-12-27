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

    enum class Scenario { Success, Failure, Pending, Expired };
    for (const bool close : {false, true}) {
        for (const auto scenario : {Scenario::Success, Scenario::Failure, Scenario::Pending, Scenario::Expired}) {
            const auto failure = Failure{Step::ReadPaired, Reason::System, SystemError{ErrorDomain::HResult, 7}};
            Harness harness;
            harness.source->next = scenario == Scenario::Failure ? PairedRead(failure) : PairedRead(ownBatch({}));
            ASSERT_FALSE(harness.catalog.startRefresh(profile, MonotonicTime(3s)).failure.has_value());
            if (scenario == Scenario::Success || scenario == Scenario::Failure) {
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

    QuerySlot<int> slot({}, {});
    const config::EntityKey key{keyA};
    StartResult parseAllocation;
    {
        const AllocationProbe probe(0);
        parseAllocation = slot.start(profile, &key, {}, UnusedWorkFactory{}, ignoreAcceptance);
    }
    EXPECT_TRUE(isFailure(parseAllocation.failure, Step::Request, Reason::Capacity));
    EXPECT_EQ(slot.poll().status, PollStatus::Idle);

    Harness failures;
    failures.source->next = ownBatch({record(containerB)});
    ASSERT_FALSE(failures.catalog.startRefresh(profile).failure.has_value());
    std::size_t allocations = 0;
    {
        const AllocationProbe probe;
        failures.worker.complete();
        allocations = probe.count();
    }
    ASSERT_GT(allocations, 1U);
    CatalogPoll result;
    {
        const AllocationProbe probe(0);
        result = failures.catalog.poll();
    }
    ASSERT_EQ(result.status, PollStatus::Success);
    ASSERT_EQ(failures.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(failures.catalog.view().rows()[0], keyB, nameBit(NameClass::Chromecast),
                           Link::Connected));

    failures.source->next = ownBatch({record(containerA)});
    ASSERT_FALSE(failures.catalog.startRefresh(profile).failure.has_value());
    {
        const AllocationProbe probe(static_cast<std::ptrdiff_t>(allocations - 1));
        failures.worker.complete();
    }
    EXPECT_TRUE(isFailure(failures.catalog.poll().failure, Step::Match, Reason::Capacity));
    ASSERT_EQ(failures.catalog.view().rows().size(), 1U);
    EXPECT_TRUE(matchesRow(failures.catalog.view().rows()[0], keyB, nameBit(NameClass::Chromecast),
                           Link::Connected));
    EXPECT_FALSE(failures.catalog.view().round().has_value());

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
