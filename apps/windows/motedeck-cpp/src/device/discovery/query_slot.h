#pragma once

#include "device/discovery/identity.h"
#include "device/discovery/query_control.h"

#include <algorithm>
#include <exception>
#include <new>
#include <type_traits>
#include <utility>
#include <variant>

namespace motedeck::device {

struct StartResult {
    std::optional<Failure> failure;
    Cleanup cleanup;
};

enum class PollStatus { Idle, Pending, Success, Failure, Draining, Sealed, Closed };

template<class Result>
struct PollResult {
    PollStatus status;
    std::shared_ptr<const Result> value;
    std::optional<Failure> failure;
    Cleanup cleanup;
};

enum class CancelStatus { NoRequest, Retired, AlreadyConsumed, Closed };

struct CancelResult {
    CancelStatus status;
    // Retired with no failure denotes a previously settled success.
    std::optional<Failure> failure;
    Cleanup cleanup;
};

enum class CloseStatus { Closing, AlreadyClosing, AlreadyClosed };

struct CloseResult {
    CloseStatus status;
    CancelResult withdrawal;
};

enum class WaitStatus { NotClosing, ClosedConfirmed, ClosedUnconfirmed };

struct WaitResult {
    WaitStatus status;
    Cleanup cleanup;
};

template<class Result>
class QuerySlot {
public:
    using Outcome = std::variant<std::shared_ptr<const Result>, Failure>;
    using Work = std::function<Outcome(const QueryControl&)>;

    QuerySlot(std::unique_ptr<Clock> clock, std::unique_ptr<Worker> worker)
        : m_state(std::make_shared<Completion>(clock ? std::move(clock) : makeSteadyClock())),
          m_worker(worker ? std::move(worker) : makeThreadWorker())
    {
    }

    ~QuerySlot()
    {
        close();
        waitClosed();
    }

    QuerySlot(const QuerySlot&) = delete;
    QuerySlot& operator=(const QuerySlot&) = delete;

    // The controller serializes start, poll, cancel, and close. After close returns,
    // a single cleanup thread may wait and destroy the slot.
    // The factory prepares owned work. The acceptance callback runs before per-request allocation.
    template<class Factory, class Accepted>
    StartResult start(std::string_view profileId, const config::EntityKey* target,
                      std::optional<MonotonicTime> deadline, Factory&& factory, Accepted&& accepted)
    {
        {
            std::lock_guard lock(m_state->mutex);
            if (m_state->closing) {
                return {Failure{Step::Request, Reason::Closed}, m_state->cleanup};
            }
            if (m_state->cleanup.cleanupFailed) {
                return {m_state->cleanup.error, m_state->cleanup};
            }
            if (m_state->phase != Phase::Idle) {
                return {Failure{Step::Request, Reason::Busy}, m_state->cleanup};
            }
        }

        if (const auto failure = validateRequest(profileId, target)) {
            if (failure->reason == Reason::Capacity) {
                accepted();
            }
            return {*failure, cleanup()};
        }
        accepted();
        MonotonicTime now;
        {
            std::lock_guard lock(m_state->mutex);
            now = m_state->clock->now();
        }
        constexpr auto window = std::chrono::seconds(10);
        if (now > MonotonicTime::max() - window) {
            return {Failure{Step::Request, Reason::Capacity}, cleanup()};
        }
        const auto limit = deadline ? (std::min)(*deadline, now + window) : now + window;
        if (now >= limit) {
            return {Failure{Step::Request, Reason::Timeout}, cleanup()};
        }

        Worker::Task task;
        try {
            task = WorkItem{m_state, factory()};
        } catch (const std::bad_alloc&) {
            return {Failure{Step::Request, Reason::Capacity}, cleanup()};
        } catch (...) {
            return {Failure{Step::Request, Reason::Unexpected}, cleanup()};
        }

        Cleanup previous;
        {
            std::lock_guard lock(m_state->mutex);
            if (m_state->clock->now() >= limit) {
                return {Failure{Step::Request, Reason::Timeout}, m_state->cleanup};
            }
            previous = m_state->cleanup;
            m_state->phase = Phase::Pending;
            m_state->deadline = limit;
            m_state->failure.reset();
            m_state->cleanup = {CleanupState::Pending, false, {}};
        }

        try {
            if (m_worker->start(std::move(task))) {
                return {std::nullopt, cleanup()};
            }
        } catch (const std::bad_alloc&) {
            return failStart(previous, Reason::Capacity);
        } catch (...) {
            return failStart(previous, Reason::StartFailed);
        }
        return failStart(previous, Reason::StartFailed);
    }

    PollResult<Result> poll() noexcept
    {
        std::lock_guard lock(m_state->mutex);
        if (m_state->closing) {
            return {PollStatus::Closed, {}, {}, m_state->cleanup};
        }
        m_state->expire(m_state->clock->now());
        switch (m_state->phase) {
        case Phase::Idle:
            return {PollStatus::Idle, {}, {}, m_state->cleanup};
        case Phase::Pending:
            return {PollStatus::Pending, {}, {}, m_state->cleanup};
        case Phase::Done:
            m_state->consume();
            return {m_state->failure ? PollStatus::Failure : PollStatus::Success,
                    std::move(m_state->value), m_state->failure, m_state->cleanup};
        case Phase::Consumed:
            return {PollStatus::Draining, {}, {}, m_state->cleanup};
        case Phase::Sealed:
            return {PollStatus::Sealed, {}, {}, m_state->cleanup};
        }
        std::terminate();
    }

    CancelResult cancel() noexcept { return withdraw().result; }

    CloseResult close() noexcept
    {
        std::shared_ptr<const Result> discarded;
        CancelResult withdrawal;
        {
            std::lock_guard lock(m_state->mutex);
            if (m_state->closing) {
                return {m_state->closed ? CloseStatus::AlreadyClosed : CloseStatus::AlreadyClosing,
                        {CancelStatus::Closed, {}, m_state->cleanup}};
            }
            withdrawal = retire(discarded).result;
            m_state->closing = true;
        }
        m_worker->requestStop();
        return {CloseStatus::Closing, withdrawal};
    }

    WaitResult waitClosed() noexcept
    {
        {
            std::lock_guard lock(m_state->mutex);
            if (!m_state->closing) {
                return {WaitStatus::NotClosing, m_state->cleanup};
            }
            if (m_state->closed) {
                return closedResult();
            }
        }
        m_worker->join();
        std::lock_guard lock(m_state->mutex);
        m_state->closed = true;
        return closedResult();
    }

private:
    friend class Catalog;
    using Phase = detail::QueryPhase;
    static_assert(std::is_nothrow_move_assignable_v<std::shared_ptr<const Result>>);
    static_assert(std::is_nothrow_move_constructible_v<Outcome>);

    struct Completion : detail::QueryState {
        explicit Completion(std::unique_ptr<Clock> requestClock) noexcept
            : clock(std::move(requestClock))
        {
        }

        void finish(Outcome result) noexcept
        {
            auto* returnedValue = std::get_if<std::shared_ptr<const Result>>(&result);
            std::unique_lock lock(mutex);
            expire(clock->now());
            if (phase == Phase::Pending) {
                if (const auto* cause = std::get_if<Failure>(&result)) {
                    settle(*cause);
                } else if (cleanup.cleanupFailed) {
                    settle(cleanup.error);
                } else {
                    value.swap(*returnedValue);
                    settle(std::nullopt);
                }
            }
            if (returnedValue && returnedValue->use_count() != 0) {
                // A discarded result may have a blocking deleter. Keep cleanup pending until it returns.
                lock.unlock();
                returnedValue->reset();
                lock.lock();
            }
            cleanup.state = cleanup.cleanupFailed ? CleanupState::Unconfirmed : CleanupState::Confirmed;
            if (phase == Phase::Consumed) {
                consume();
            }
        }

        std::unique_ptr<Clock> clock;
        std::shared_ptr<const Result> value;
    };

    struct WorkItem {
        std::shared_ptr<Completion> state;
        Work work;

        void operator()() noexcept
        {
            const QueryControl control(*state, *state->clock);
            auto result = run(control);
            work = {};
            state->finish(std::move(result));
        }

        Outcome run(const QueryControl& control) noexcept
        {
            if (const auto failure = control.interruption()) {
                return *failure;
            }
            try {
                return work(control);
            } catch (const std::bad_alloc&) {
                return Failure{Step::Request, Reason::Capacity};
            } catch (...) {
                return Failure{Step::Request, Reason::Unexpected};
            }
        }
    };

    Cleanup cleanup() noexcept
    {
        std::lock_guard lock(m_state->mutex);
        return m_state->cleanup;
    }

    StartResult failStart(Cleanup previous, Reason reason) noexcept
    {
        std::lock_guard lock(m_state->mutex);
        m_state->phase = Phase::Idle;
        m_state->cleanup = previous;
        return {Failure{Step::Request, reason}, previous};
    }

    struct Withdrawal {
        CancelResult result;
        bool newlyCancelled = false;
    };

    Withdrawal withdraw() noexcept
    {
        std::shared_ptr<const Result> discarded;
        std::lock_guard lock(m_state->mutex);
        if (m_state->closing) {
            return {{CancelStatus::Closed, {}, m_state->cleanup}};
        }
        return retire(discarded);
    }

    Withdrawal retire(std::shared_ptr<const Result>& discarded) noexcept
    {
        m_state->expire(m_state->clock->now());
        const bool newlyCancelled = m_state->phase == Phase::Pending;
        if (newlyCancelled) {
            m_state->settle(Failure{Step::Request, Reason::Cancelled});
        }
        if (m_state->phase == Phase::Done) {
            discarded.swap(m_state->value);
            m_state->consume();
            return {{CancelStatus::Retired, m_state->failure, m_state->cleanup}, newlyCancelled};
        }
        if (m_state->phase == Phase::Consumed) {
            return {{CancelStatus::AlreadyConsumed, {}, m_state->cleanup}};
        }
        return {{CancelStatus::NoRequest, {}, m_state->cleanup}};
    }

    WaitResult closedResult() const noexcept
    {
        const auto status = m_state->cleanup.cleanupFailed
            ? WaitStatus::ClosedUnconfirmed : WaitStatus::ClosedConfirmed;
        return {status, m_state->cleanup};
    }

    std::shared_ptr<Completion> m_state;
    std::unique_ptr<Worker> m_worker;
};

} // namespace motedeck::device
