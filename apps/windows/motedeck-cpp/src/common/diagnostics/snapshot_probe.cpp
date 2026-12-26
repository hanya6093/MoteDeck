#include "common/diagnostics/snapshot_data.h"

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <type_traits>
#include <utility>

namespace motedeck::diagnostics::detail {
namespace {

using Clock = std::chrono::steady_clock;
static_assert(std::is_nothrow_move_assignable_v<std::optional<RefreshObservation>>);

RefreshObservation unavailable(bool knownOnline) noexcept
{
    return {std::nullopt, knownOnline ? RefreshStatus::Unconfirmed : RefreshStatus::Unknown, knownOnline};
}

struct ProbeJob {
    std::shared_ptr<SnapshotSource> source;
    std::shared_ptr<FlushCoordinator> coordinator;
    ProcessRole role;
    SnapshotFlushContext context;
    std::optional<RefreshObservation> previous;
    std::atomic<bool> knownOnline{false};
    std::optional<RefreshObservation> result;
    bool completed = false;

    bool expired() const noexcept
    {
        return context.expired();
    }

    RefreshObservation fallback() const noexcept
    {
        return unavailable(knownOnline.load(std::memory_order_acquire));
    }
};

bool validReceipt(const FlushAttempt& attempt, const WriterIdentity& expected) noexcept
{
    return attempt.issued && attempt.receipt && attempt.issued->writer == expected && attempt.issued->generation != 0
        && attempt.receipt->ticket == *attempt.issued && attempt.receipt->status == attempt.status
        && (attempt.status == FlushResult::Complete || attempt.status == FlushResult::Incomplete);
}

RefreshObservation query(ProbeJob& job)
{
    if (job.expired()) {
        return job.fallback();
    }
    job.source->bindProbeThread();
    if (job.expired()) {
        return job.fallback();
    }
    auto identity = job.coordinator ? job.coordinator->currentWriter(job.role) : std::nullopt;
    if (identity) {
        job.knownOnline.store(true, std::memory_order_release);
    }
    if (job.expired()) {
        return job.fallback();
    }
    if (job.previous) {
        auto& previous = *job.previous;
        if (previous.expected) {
            return identity == previous.expected ? std::move(previous) : job.fallback();
        }
        if (job.knownOnline.load(std::memory_order_acquire)) {
            return job.fallback();
        }
        const auto offline = previous.status == RefreshStatus::Offline && job.source->writerState(job.role) == WriterState::Offline;
        return {std::nullopt, offline ? RefreshStatus::Offline : RefreshStatus::Unknown};
    }
    if (!identity) {
        const auto state = job.source->writerState(job.role);
        return {std::nullopt, state == WriterState::Offline ? RefreshStatus::Offline : RefreshStatus::Unknown};
    }
    if (identity->role != job.role || identity->runId == 0 || !identity->source
        || !(*identity->source == job.source->key()) || job.expired()) {
        return {std::move(identity), RefreshStatus::Unconfirmed, true};
    }
    const auto attempt = job.coordinator->flushForSnapshot(*identity, job.context);
    if (!validReceipt(attempt, *identity)) {
        return {std::move(identity), RefreshStatus::Unconfirmed, true};
    }
    return {std::move(identity), attempt.status == FlushResult::Complete ? RefreshStatus::Complete : RefreshStatus::Incomplete,
            true};
}

} // namespace

struct SnapshotProbe::State {
    State() : worker(&State::run, this) {}

    ~State()
    {
        std::shared_ptr<ProbeJob> pending;
        {
            const std::lock_guard lock{mutex};
            stopping = true;
            pending = current;
            if (pending) {
                pending->context.abandon();
            }
            changed.notify_all();
        }
        if (pending) {
            pending->source->cancelProbeIo();
        }
        worker.join();
    }

    void run() noexcept
    {
        std::unique_lock lock{mutex};
        for (;;) {
            while (!stopping && (!current || current->completed)) {
                changed.wait(lock);
            }
            if (stopping) {
                return;
            }
            const auto job = current;
            lock.unlock();
            auto result = job->fallback();
            try {
                result = query(*job);
            } catch (...) {
                result = job->fallback();
            }
            lock.lock();
            if (!job->expired()) {
                job->result = std::move(result);
            }
            job->completed = true;
            if ((job->context.lifetime->load(std::memory_order_acquire) & SnapshotFlushContext::Abandoned) != 0) {
                current.reset();
            }
            changed.notify_all();
        }
    }

    std::mutex mutex;
    std::condition_variable changed;
    std::shared_ptr<ProbeJob> current;
    bool stopping = false;
    std::thread worker;
};

SnapshotProbe::SnapshotProbe() : state_(std::make_unique<State>()) {}
SnapshotProbe::~SnapshotProbe() = default;

RefreshObservation SnapshotProbe::observe(const std::shared_ptr<SnapshotSource>& source,
                                           const std::shared_ptr<FlushCoordinator>& coordinator, ProcessRole role,
                                           Clock::time_point deadline, const CancelFlag& stop,
                                           const RefreshObservation* previous)
{
    const bool knownOnline = previous && previous->knownOnline;
    std::shared_ptr<ProbeJob> job;
    try {
        job = std::make_shared<ProbeJob>();
        job->source = source;
        job->coordinator = coordinator;
        job->role = role;
        job->context = {deadline, stop, std::make_shared<std::atomic<std::uint8_t>>(0)};
        job->knownOnline.store(knownOnline, std::memory_order_relaxed);
        if (previous) {
            job->previous = *previous;
        }
    } catch (...) {
        return unavailable(knownOnline);
    }
    std::unique_lock lock{state_->mutex};
    if (job->expired() || (state_->current && !state_->current->completed)) {
        return job->fallback();
    }
    state_->current = job;
    state_->changed.notify_all();
    while (!job->completed && !job->expired()) {
        const auto check = Clock::now() + std::chrono::milliseconds{10};
        state_->changed.wait_until(lock, (std::min)(deadline, check));
    }
    if (job->result && !job->expired()) {
        state_->current.reset();
        return std::move(*job->result);
    }
    job->context.abandon();
    state_->changed.notify_all();
    const auto pending = !job->completed;
    if (!pending) {
        state_->current.reset();
    }
    lock.unlock();
    if (pending) {
        source->cancelProbeIo();
    }
    return job->fallback();
}

} // namespace motedeck::diagnostics::detail
