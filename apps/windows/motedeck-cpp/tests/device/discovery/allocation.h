#pragma once

#include <cstddef>

namespace motedeck::device::test {

class AllocationProbe {
public:
    // A negative index only counts. A nonnegative index fails that allocation once.
    explicit AllocationProbe(std::ptrdiff_t failAt = -1) noexcept;
    ~AllocationProbe();
    std::size_t count() const noexcept;

    AllocationProbe(const AllocationProbe&) = delete;
    AllocationProbe& operator=(const AllocationProbe&) = delete;

private:
    std::ptrdiff_t m_previousFail;
    std::ptrdiff_t m_previousCount;
};

} // namespace motedeck::device::test
