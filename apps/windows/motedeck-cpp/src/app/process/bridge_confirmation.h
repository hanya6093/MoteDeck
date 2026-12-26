#pragma once

#include <atomic>
#include <chrono>

namespace motedeck::app {

class BridgeConfirmation {
public:
    using Clock = std::chrono::steady_clock;
    enum class State { Pending, Bound, Failed, TimedOut };

    void setDeadline(Clock::time_point deadline) noexcept { deadline_ = deadline; }

    template<typename ReadClock = decltype(&Clock::now)>
    void publish(bool installed, ReadClock readClock = Clock::now) noexcept
    {
        const auto offered = installed ? Publication::OfferedBound : Publication::OfferedFailed;
        auto expected = Publication::Pending;
        if (publication_.compare_exchange_strong(expected, offered, std::memory_order_release, std::memory_order_relaxed)) {
            // The time sampled after the offer bounds when the actual result became visible.
            const auto outcome = resolve(offered, readClock());
            expected = offered;
            publication_.compare_exchange_strong(expected, outcome, std::memory_order_acq_rel);
        }
    }

    template<typename ReadClock = decltype(&Clock::now)>
    State decision(ReadClock readClock = Clock::now) noexcept
    {
        auto observed = publication_.load(std::memory_order_acquire);
        for (;;) {
            switch (observed) {
            case Publication::Bound: return State::Bound;
            case Publication::Failed: return State::Failed;
            case Publication::TimedOut: return State::TimedOut;
            default: break;
            }
            const auto outcome = resolve(observed, readClock());
            if (outcome == Publication::Pending) {
                return State::Pending;
            }
            // Claim this exact observation. Another publisher may already have supplied a decision.
            if (publication_.compare_exchange_strong(observed, outcome, std::memory_order_acq_rel)) {
                observed = outcome;
            }
        }
    }

private:
    enum class Publication { Pending, OfferedBound, OfferedFailed, Bound, Failed, TimedOut };

    Publication resolve(Publication observed, Clock::time_point verifiedAt) const noexcept
    {
        if (verifiedAt >= deadline_) {
            return Publication::TimedOut;
        }
        if (observed == Publication::OfferedBound) {
            return Publication::Bound;
        }
        if (observed == Publication::OfferedFailed) {
            return Publication::Failed;
        }
        return Publication::Pending;
    }

    Clock::time_point deadline_;
    std::atomic<Publication> publication_{Publication::Pending};
};

} // namespace motedeck::app
