#pragma once

#include <atomic>
#include <cstdint>

namespace motedeck::diagnostics::detail {

class AdmissionGate {
public:
    bool enter() noexcept
    {
        if ((word_.fetch_add(1) & kSealed) == 0) {
            return true;
        }
        word_.fetch_sub(1);
        return false;
    }

    void leave() noexcept
    {
        word_.fetch_sub(1);
    }

    void seal() noexcept
    {
        word_.fetch_or(kSealed);
    }

    void open() noexcept
    {
        word_.fetch_and(~kSealed);
    }

    bool sealed() const noexcept
    {
        return (word_.load() & kSealed) != 0;
    }

    bool drained() const noexcept
    {
        return word_.load() == kSealed;
    }

private:
    static constexpr std::uint32_t kSealed = std::uint32_t{1} << 31;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
    std::atomic<std::uint32_t> word_{kSealed};
};

} // namespace motedeck::diagnostics::detail
