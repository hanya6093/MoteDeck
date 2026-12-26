#include "platform/windows/diagnostics/windows_queue.h"

#include "platform/windows/diagnostics/windows_files.h"

namespace motedeck::windows::diagnostics_detail {
namespace {

constexpr std::size_t kOrdinaryCapacity = 2016;
constexpr std::size_t kReserveCapacity = 32;

struct alignas(MEMORY_ALLOCATION_ALIGNMENT) QueueNode {
    SLIST_ENTRY entry{};
    diagnostics::PendingLogItem item;
    bool reserved = false;
};

class WindowsQueue final : public diagnostics::LogQueue {
public:
    WindowsQueue()
        : wake_(::CreateEventW(nullptr, FALSE, FALSE, nullptr))
    {
        ::InitializeSListHead(&ordinaryFree_);
        ::InitializeSListHead(&reserveFree_);
        ::InitializeSListHead(&pending_);
        for (auto& node : ordinary_) {
            ::InterlockedPushEntrySList(&ordinaryFree_, &node.entry);
        }
        for (auto& node : reserve_) {
            node.reserved = true;
            ::InterlockedPushEntrySList(&reserveFree_, &node.entry);
        }
    }

    bool ready() const noexcept
    {
        return static_cast<bool>(wake_);
    }

    bool publish(const diagnostics::Event& event, diagnostics::UtcTime time, bool priority) noexcept override
    {
        auto* entry = ::InterlockedPopEntrySList(&ordinaryFree_);
        if (!entry && priority) {
            entry = ::InterlockedPopEntrySList(&reserveFree_);
        }
        if (!entry) {
            return false;
        }
        auto& data = CONTAINING_RECORD(entry, QueueNode, entry)->item;
        data.event = event;
        data.time = time;
        ::InterlockedPushEntrySList(&pending_, entry);
        notify();
        return true;
    }

    void publishBarrier(std::uint64_t generation) noexcept override
    {
        barrier_.item.barrier = generation;
        ::InterlockedPushEntrySList(&pending_, &barrier_.entry);
        notify();
    }

    diagnostics::PendingLogItem* takePending() noexcept override
    {
        auto* entry = ::InterlockedFlushSList(&pending_);
        diagnostics::PendingLogItem* first = nullptr;
        while (entry) {
            auto& data = CONTAINING_RECORD(entry, QueueNode, entry)->item;
            data.next = first;
            first = &data;
            entry = entry->Next;
        }
        return first;
    }

    void release(diagnostics::PendingLogItem* item) noexcept override
    {
        if (item == &barrier_.item) {
            return;
        }
        auto* node = CONTAINING_RECORD(item, QueueNode, item);
        ::InterlockedPushEntrySList(node->reserved ? &reserveFree_ : &ordinaryFree_, &node->entry);
    }

    void notify() noexcept override
    {
        ::SetEvent(wake_.get());
    }

    void wait(std::chrono::milliseconds timeout) noexcept override
    {
        ::WaitForSingleObject(wake_.get(), static_cast<DWORD>(timeout.count()));
    }

private:
    Handle wake_;
    alignas(MEMORY_ALLOCATION_ALIGNMENT) SLIST_HEADER ordinaryFree_{};
    alignas(MEMORY_ALLOCATION_ALIGNMENT) SLIST_HEADER reserveFree_{};
    alignas(MEMORY_ALLOCATION_ALIGNMENT) SLIST_HEADER pending_{};
    std::array<QueueNode, kOrdinaryCapacity> ordinary_;
    std::array<QueueNode, kReserveCapacity> reserve_;
    QueueNode barrier_;
};

} // namespace

std::unique_ptr<diagnostics::LogQueue> makeQueue()
{
    auto queue = std::make_unique<WindowsQueue>();
    return queue->ready() ? std::move(queue) : nullptr;
}

} // namespace motedeck::windows::diagnostics_detail
