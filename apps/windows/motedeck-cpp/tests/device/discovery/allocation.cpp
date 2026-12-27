#include "allocation.h"

#include <cstdlib>
#include <new>

namespace {

thread_local std::ptrdiff_t failAt = -1;
thread_local std::ptrdiff_t allocationCount = -1;

void* allocate(std::size_t size)
{
    if (allocationCount >= 0 && allocationCount++ == failAt) {
        throw std::bad_alloc{};
    }
    if (auto* pointer = std::malloc(size != 0 ? size : 1)) {
        return pointer;
    }
    throw std::bad_alloc{};
}

} // namespace

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

namespace motedeck::device::test {

AllocationProbe::AllocationProbe(std::ptrdiff_t index) noexcept
    : m_previousFail(failAt), m_previousCount(allocationCount)
{
    failAt = index;
    allocationCount = 0;
}

AllocationProbe::~AllocationProbe()
{
    failAt = m_previousFail;
    allocationCount = m_previousCount;
}

std::size_t AllocationProbe::count() const noexcept
{
    return static_cast<std::size_t>(allocationCount);
}

} // namespace motedeck::device::test
