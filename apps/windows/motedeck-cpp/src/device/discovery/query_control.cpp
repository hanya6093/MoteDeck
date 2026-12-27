#include "device/discovery/query_control.h"

#include <algorithm>
#include <type_traits>

namespace motedeck::device {
namespace detail {

static_assert(std::is_nothrow_copy_assignable_v<std::optional<Failure>>);
static_assert(std::is_nothrow_copy_assignable_v<Cleanup>);

void QueryState::expire(MonotonicTime now) noexcept
{
    if (phase == QueryPhase::Pending && now >= deadline) {
        settle(Failure{Step::Request, Reason::Timeout});
    }
}

void QueryState::settle(std::optional<Failure> cause) noexcept
{
    phase = QueryPhase::Done;
    failure = cause;
    changed.notify_all();
}

void QueryState::consume() noexcept
{
    if (cleanup.state == CleanupState::Pending) {
        phase = QueryPhase::Consumed;
    } else {
        phase = cleanup.cleanupFailed ? QueryPhase::Sealed : QueryPhase::Idle;
    }
}

} // namespace detail

std::optional<Failure> QueryControl::interruption() const noexcept
{
    std::lock_guard lock(m_state.mutex);
    m_state.expire(m_clock.now());
    return m_state.failure;
}

void QueryControl::waitFor(MonotonicDuration interval) const noexcept
{
    std::unique_lock lock(m_state.mutex);
    const auto now = m_clock.now();
    m_state.expire(now);
    if (m_state.phase == detail::QueryPhase::Pending) {
        const auto delay = (std::min)(interval, m_state.deadline - now);
        m_state.changed.wait_for(lock, delay, [this] {
            return m_state.phase != detail::QueryPhase::Pending;
        });
        m_state.expire(m_clock.now());
    }
}

void QueryControl::reportCleanupFailure(std::optional<SystemError> system) const noexcept
{
    std::lock_guard lock(m_state.mutex);
    if (!m_state.cleanup.cleanupFailed) {
        m_state.cleanup.cleanupFailed = true;
        m_state.cleanup.error = Failure{Step::Cleanup, Reason::CleanupFailed, system};
    }
}

} // namespace motedeck::device
