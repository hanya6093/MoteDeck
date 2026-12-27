#pragma once

#include "device/discovery/failure.h"
#include "device/discovery/worker.h"

#include <condition_variable>
#include <mutex>

namespace motedeck::device {

template<class Result> class QuerySlot;

namespace detail {

enum class QueryPhase { Idle, Pending, Done, Consumed, Sealed };

struct QueryState {
    void expire(MonotonicTime now) noexcept;
    void settle(std::optional<Failure> failure) noexcept;
    void consume() noexcept;

    std::mutex mutex;
    std::condition_variable changed;
    QueryPhase phase = QueryPhase::Idle;
    MonotonicTime deadline{};
    std::optional<Failure> failure;
    Cleanup cleanup;
    bool closing = false;
    bool closed = false;
};

} // namespace detail

class QueryControl {
public:
    std::optional<Failure> interruption() const noexcept;
    void waitFor(MonotonicDuration interval) const noexcept;
    void reportCleanupFailure(std::optional<SystemError> system = {}) const noexcept;

private:
    template<class Result> friend class QuerySlot;

    QueryControl(detail::QueryState& state, const Clock& clock) noexcept
        : m_state(state), m_clock(clock)
    {
    }

    detail::QueryState& m_state;
    const Clock& m_clock;
};

} // namespace motedeck::device
