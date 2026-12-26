#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace motedeck::ipc::test {

enum class ResourceKind : std::size_t {
    Pipe, WakeEvent, ConnectEvent, ReadEvent, WriteEvent, ProcessEvidence, Token, ImageFile,
    WorkerMonitor, ThreadSnapshot, Count,
};

struct ResourceCounts {
    std::size_t acquired{}, closed{}, closeFailures{}, outstanding{}, duplicateCloses{};
};

struct ResourceSnapshot {
    std::array<ResourceCounts, static_cast<std::size_t>(ResourceKind::Count)> handles{};
    std::size_t workerStarts{}, workerExits{}, observationFailures{};
};

using ObservationSlot = std::size_t;

class ResourceObservation final {
public:
    ResourceObservation() noexcept;
    ~ResourceObservation();
    ResourceObservation(const ResourceObservation&) = delete;
    ResourceObservation& operator=(const ResourceObservation&) = delete;

    ResourceSnapshot snapshot() const noexcept;
    void collectWorkers() noexcept;

private:
    friend ObservationSlot recordHandleAcquired(ResourceKind kind, std::uintptr_t value) noexcept;
    friend void recordHandleClosed(ObservationSlot slot, std::uintptr_t value, bool success) noexcept;
    friend void recordWorkerOnOpen() noexcept;

    struct HandleRecord { ResourceKind kind{}; std::uintptr_t value{}; bool closed{}; };
    struct WorkerRecord { ObservationSlot slot{}; std::uintptr_t value{}; bool observedExit{}; };

    ObservationSlot acquireLocked(ResourceKind kind, std::uintptr_t value) noexcept;
    void closedLocked(ObservationSlot slot, std::uintptr_t value, bool success) noexcept;
    void recordWorker() noexcept;
    void releaseWorkers(bool verifyExit) noexcept;

    mutable std::mutex mutex_;
    std::array<HandleRecord, 1024> handles_{};
    std::array<WorkerRecord, 32> workers_{};
    std::size_t handleCount_{}, workerCount_{};
    ResourceSnapshot counts_;
    std::uint32_t ownerThread_;
    bool installed_{};
};

ObservationSlot recordHandleAcquired(ResourceKind kind, std::uintptr_t value) noexcept;
void recordHandleClosed(ObservationSlot slot, std::uintptr_t value, bool success) noexcept;
void recordWorkerOnOpen() noexcept;

} // namespace motedeck::ipc::test
