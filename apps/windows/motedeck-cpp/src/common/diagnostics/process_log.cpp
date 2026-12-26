#include "common/diagnostics/process_log.h"

#include <atomic>
#include <condition_variable>
#include <limits>
#include <mutex>
#include <thread>
#include <utility>

#include "common/diagnostics/admission_gate.h"
#include "common/diagnostics/flush_coordinator.h"
#include "common/diagnostics/log_writer.h"

namespace motedeck::diagnostics {
namespace {

using Clock = std::chrono::steady_clock;
using AtomicCounts = std::array<std::atomic<std::uint32_t>, detail::kEventCount>;

void addCount(AtomicCounts& counts, EventKind kind) noexcept
{
    auto& count = counts[detail::counterIndex(kind)];
    auto previous = count.load(std::memory_order_relaxed);
    while (previous != std::numeric_limits<std::uint32_t>::max()
           && !count.compare_exchange_weak(previous, previous + 1)) {
    }
}

detail::EventCounts takeCounts(AtomicCounts& source) noexcept
{
    detail::EventCounts counts{};
    for (std::size_t index = 0; index < counts.size(); ++index) {
        counts[index] = source[index].exchange(0);
    }
    return counts;
}

Clock::time_point deadlineAfter(std::chrono::milliseconds timeout) noexcept
{
    const auto now = Clock::now();
    if (timeout <= std::chrono::milliseconds::zero()) {
        return now;
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::time_point::max() - now);
    return now + (std::min)(timeout, remaining);
}

} // namespace

struct EventSink::Control {
    Control(ProcessRole processRole, LogPlatform& backend) noexcept
        : role(processRole), platform(backend)
    {
        for (std::size_t index = 0; index < detail::kEventCount; ++index) {
            rejected[index].store(0, std::memory_order_relaxed);
            dropped[index].store(0, std::memory_order_relaxed);
        }
    }

    ProcessRole role;
    LogPlatform& platform;
    detail::AdmissionGate gate;
    std::atomic<bool> detailed{false};
    AtomicCounts rejected{};
    AtomicCounts dropped{};
    std::unique_ptr<LogQueue> queue;
};

EventSink::EventSink(std::shared_ptr<Control> control) noexcept
    : control_(std::move(control))
{
}

SubmitResult EventSink::trySubmit(const Event& event) const noexcept
{
    auto* const control = control_.get();
    if (!control || !control->gate.enter()) {
        return SubmitResult::Closed;
    }
    SubmitResult result;
    if (!detail::validateSubmission(control->role, event)) {
        addCount(control->rejected, event.kind);
        result = SubmitResult::Rejected;
    } else if (detail::isDetail(event.kind) && !control->detailed.load(std::memory_order_relaxed)) {
        result = SubmitResult::Suppressed;
    } else if (control->queue->publish(event, control->platform.utcNow(), detail::canUseReserve(event))) {
        result = SubmitResult::Accepted;
    } else {
        addCount(control->dropped, event.kind);
        result = SubmitResult::Dropped;
    }
    control->gate.leave();
    return result;
}

struct ProcessLog::State : detail::WriterSourceObserver {
    State(ProcessRole processRole, std::unique_ptr<LogPlatform> backend)
        : role(processRole), platform(std::move(backend))
    {
        if (platform) {
            control = std::make_shared<EventSink::Control>(role, *platform);
        }
    }

    StartResult start()
    {
        const std::lock_guard lock{management};
        if (startCalled) {
            return StartResult::Unavailable;
        }
        startCalled = true;
        if (processRoleName(role).empty()) {
            return StartResult::InvalidRole;
        }
        if (stopped || !control) {
            return StartResult::Unavailable;
        }
        try {
            control->queue = platform->createQueue();
            runId = platform->newRunId();
            if (!control->queue || runId == 0) {
                return StartResult::Unavailable;
            }
            thread = std::thread(&State::run, this);
            control->gate.open();
        } catch (...) {
            return StartResult::Unavailable;
        }
        return StartResult::Started;
    }

    std::optional<WriterIdentity> identity(ProcessRole expectedRole)
    {
        const std::lock_guard lock{management};
        if (!control || control->gate.sealed() || expectedRole != role) {
            return std::nullopt;
        }
        return WriterIdentity{role, runId, activeSource};
    }

    bool sameWriter(const WriterIdentity* expected) const noexcept
    {
        return !expected || (expected->role == role && expected->runId == runId && expected->source
                           && expected->source == activeSource);
    }

    FlushAttempt flush(Clock::time_point deadline, const WriterIdentity* expected = nullptr,
                       const SnapshotFlushContext* snapshot = nullptr)
    {
        if (!control || control->gate.sealed()) {
            return {FlushResult::Closed, {}, {}};
        }
        const auto polling = std::chrono::milliseconds{10};
        std::unique_lock serial{flushing, std::defer_lock};
        while (!serial.owns_lock()) {
            if (control->gate.sealed()) {
                return {FlushResult::Closed, {}, {}};
            }
            if (Clock::now() >= deadline || (snapshot && snapshot->expired())) {
                if (snapshot) {
                    snapshot->abandon();
                }
                return {FlushResult::Timeout, {}, {}};
            }
            const auto until = snapshot ? (std::min)(deadline, Clock::now() + polling) : deadline;
            if (serial.try_lock_until(until)) {
                break;
            }
        }
        std::unique_lock lock{management};
        for (;;) {
            if (control->gate.sealed() || !sameWriter(expected)) {
                return {FlushResult::Closed, {}, {}};
            }
            if (Clock::now() >= deadline || (snapshot && snapshot->expired())) {
                if (snapshot) {
                    snapshot->abandon();
                }
                return {FlushResult::Timeout, {}, {}};
            }
            if (pending == 0) {
                break;
            }
            const auto until = snapshot ? (std::min)(deadline, Clock::now() + polling) : deadline;
            changed.wait_until(lock, until);
        }
        if (generation == std::numeric_limits<std::uint64_t>::max()) {
            return {FlushResult::Timeout, {}, {}};
        }
        FlushTicket ticket{{role, runId, expected ? activeSource : std::nullopt}, generation + 1};
        if (snapshot ? !snapshot->reservePublication() : Clock::now() >= deadline) {
            return {FlushResult::Timeout, {}, {}};
        }
        generation = ticket.generation;
        pending = generation;
        control->queue->publishBarrier(generation);
        receipt.reset();
        while (!receipt && !stopped && (!snapshot || !control->gate.sealed())) {
            if (Clock::now() >= deadline || (snapshot && snapshot->expired())) {
                break;
            }
            const auto until = snapshot ? (std::min)(deadline, Clock::now() + polling) : deadline;
            changed.wait_until(lock, until);
        }
        if (snapshot && snapshot->expired()) {
            snapshot->abandon();
            return {FlushResult::Timeout, std::move(ticket), {}};
        }
        if (snapshot && control->gate.sealed()) {
            return {FlushResult::Closed, std::move(ticket), {}};
        }
        if (receipt && receipt->ticket.generation == ticket.generation
            && (!expected || receipt->ticket == ticket) && receivedAt <= deadline) {
            return {receipt->status, std::move(ticket), std::move(receipt)};
        }
        return {stopped && !receipt ? FlushResult::Closed : FlushResult::Timeout, std::move(ticket), {}};
    }

    FlushResult close(Clock::time_point deadline)
    {
        std::unique_lock lock{management};
        if (!thread.joinable()) {
            stopped = true;
            return final;
        }
        if (!stopped) {
            activeSource.reset();
            control->gate.seal();
            control->queue->notify();
            changed.notify_all();
        }
        while (!stopped) {
            if (changed.wait_until(lock, deadline) == std::cv_status::timeout && !stopped) {
                lock.unlock();
                platform->cancelWriterIo();
                return FlushResult::Timeout;
            }
        }
        if (thread.joinable()) {
            thread.join();
        }
        return final;
    }

    void run() noexcept
    {
        {
            const std::lock_guard lock{management};
        }
        platform->bindWriterThread();
        FlushResult outcome = FlushResult::Incomplete;
        try {
            detail::LogWriter writer{role, runId, *platform, *this};
            writer.open();
            auto nextCounters = platform->steadyNow() + std::chrono::milliseconds{250};
            for (;;) {
                drain(writer);
                if (control->gate.drained()) {
                    drain(writer);
                    collect(writer);
                    writer.flush();
                    outcome = writer.incomplete() ? FlushResult::Incomplete : FlushResult::Complete;
                    break;
                }
                if (platform->steadyNow() >= nextCounters) {
                    collect(writer);
                    nextCounters = platform->steadyNow() + std::chrono::milliseconds{250};
                }
                writer.advance();
                control->queue->wait(std::chrono::milliseconds{125});
            }
        } catch (...) {
            control->gate.seal();
            while (!control->gate.drained()) {
                discardPending();
                control->queue->wait(std::chrono::milliseconds{125});
            }
            discardPending();
        }
        setSource(std::nullopt);
        platform->closeWriter();
        const std::lock_guard lock{management};
        control->queue.reset();
        final = outcome;
        stopped = true;
        changed.notify_all();
    }

    void drain(detail::LogWriter& writer)
    {
        auto* item = control->queue->takePending();
        while (item) {
            auto* next = item->next;
            const auto barrier = item->barrier;
            const auto time = item->time;
            const auto event = item->event;
            control->queue->release(item);
            if (barrier != 0) {
                collect(writer);
                writer.flush();
                report(barrier, writer.incomplete() ? FlushResult::Incomplete : FlushResult::Complete);
            } else {
                writer.accept(event, time);
            }
            item = next;
        }
    }

    void discardPending() noexcept
    {
        auto* item = control->queue->takePending();
        while (item) {
            auto* next = item->next;
            control->queue->release(item);
            item = next;
        }
    }

    void collect(detail::LogWriter& writer)
    {
        writer.addCounters(detail::CounterKind::Dropped, takeCounts(control->dropped));
        writer.addCounters(detail::CounterKind::Rejected, takeCounts(control->rejected));
    }

    void report(std::uint64_t barrier, FlushResult status)
    {
        auto actual = platform->writerSource();
        const std::lock_guard lock{management};
        if (!(actual == activeSource)) {
            activeSource.reset();
        }
        if (pending == barrier) {
            receipt = FlushReceipt{{{role, runId, activeSource}, barrier}, status};
            receivedAt = Clock::now();
            pending = 0;
        }
        changed.notify_all();
    }

    void setSource(std::optional<SourceKey> source) override
    {
        const std::lock_guard lock{management};
        if (!control->gate.sealed()) {
            activeSource = std::move(source);
        } else {
            activeSource.reset();
        }
    }

    ProcessRole role;
    std::unique_ptr<LogPlatform> platform;
    std::shared_ptr<EventSink::Control> control;
    std::mutex management;
    std::condition_variable changed;
    std::timed_mutex flushing;
    std::thread thread;
    bool startCalled = false;
    bool stopped = false;
    FlushResult final = FlushResult::Closed;
    std::uint64_t runId = 0;
    std::uint64_t generation = 0;
    std::uint64_t pending = 0;
    std::optional<FlushReceipt> receipt;
    std::optional<SourceKey> activeSource;
    Clock::time_point receivedAt;
};

ProcessLog::ProcessLog(ProcessRole role, std::unique_ptr<LogPlatform> platform) noexcept
    : role_(role)
{
    try {
        state_ = std::make_shared<State>(role, std::move(platform));
    } catch (...) {
        // An unavailable diagnostic receiver is safe to call.
    }
}

ProcessLog::~ProcessLog() = default;

StartResult ProcessLog::start()
{
    if (state_) {
        return state_->start();
    }
    return processRoleName(role_).empty() ? StartResult::InvalidRole : StartResult::Unavailable;
}

EventSink ProcessLog::sink() const noexcept
{
    return state_ ? EventSink{state_->control} : EventSink{};
}

void ProcessLog::setDetailed(bool enabled) noexcept
{
    if (state_ && state_->control) {
        state_->control->detailed.store(enabled, std::memory_order_relaxed);
    }
}

FlushResult ProcessLog::flush(std::chrono::milliseconds timeout)
{
    return state_ ? state_->flush(deadlineAfter(timeout)).status : FlushResult::Closed;
}

FlushResult ProcessLog::close(std::chrono::milliseconds timeout)
{
    return state_ ? state_->close(deadlineAfter(timeout)) : FlushResult::Closed;
}

LocalFlushCoordinator::LocalFlushCoordinator(const ProcessLog& writer) noexcept
    : writer_(writer.state_)
{
}

std::optional<WriterIdentity> LocalFlushCoordinator::currentWriter(ProcessRole role)
{
    const auto writer = writer_.lock();
    return writer ? writer->identity(role) : std::nullopt;
}

FlushAttempt LocalFlushCoordinator::flushForSnapshot(const WriterIdentity& expectedWriter,
                                                     const SnapshotFlushContext& context)
{
    const auto writer = writer_.lock();
    return writer ? writer->flush(context.deadline, &expectedWriter, &context) : FlushAttempt{FlushResult::Closed, {}, {}};
}

} // namespace motedeck::diagnostics
