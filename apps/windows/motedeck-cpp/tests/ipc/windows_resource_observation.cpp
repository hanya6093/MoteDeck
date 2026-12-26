#include "windows_resource_observation.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <atomic>

namespace motedeck::ipc::test {
namespace {

std::atomic<ResourceObservation*> currentObservation{nullptr};

class LastErrorGuard {
public:
    LastErrorGuard() noexcept : saved_(GetLastError()) {}
    ~LastErrorGuard() { SetLastError(saved_); }
private:
    DWORD saved_;
};

} // namespace

ResourceObservation::ResourceObservation() noexcept : ownerThread_(GetCurrentThreadId())
{
    ResourceObservation* expected = nullptr;
    installed_ = currentObservation.compare_exchange_strong(expected, this);
    if (!installed_) { ++counts_.observationFailures; }
}

ResourceObservation::~ResourceObservation()
{
    releaseWorkers(false);
    if (installed_) { currentObservation.store(nullptr); }
}

ResourceSnapshot ResourceObservation::snapshot() const noexcept
{
    const std::lock_guard lock(mutex_);
    return counts_;
}

ObservationSlot ResourceObservation::acquireLocked(ResourceKind kind, std::uintptr_t value) noexcept
{
    auto& counts = counts_.handles[static_cast<std::size_t>(kind)];
    ++counts.acquired;
    ++counts.outstanding;
    if (handleCount_ == handles_.size()) {
        ++counts_.observationFailures;
        return 0;
    }
    handles_[handleCount_] = HandleRecord{kind, value, false};
    return ++handleCount_;
}

void ResourceObservation::closedLocked(ObservationSlot slot, std::uintptr_t value, bool success) noexcept
{
    if (!slot || slot > handleCount_) {
        ++counts_.observationFailures;
        return;
    }
    auto& record = handles_[slot - 1];
    auto& counts = counts_.handles[static_cast<std::size_t>(record.kind)];
    if (record.value != value) {
        ++counts_.observationFailures;
        return;
    }
    if (record.closed) {
        ++counts.duplicateCloses;
        return;
    }
    if (!success) {
        ++counts.closeFailures;
        return;
    }
    record.closed = true;
    ++counts.closed;
    --counts.outstanding;
}

void ResourceObservation::recordWorker() noexcept
{
    if (GetCurrentThreadId() == ownerThread_) { return; }
    const std::lock_guard lock(mutex_);
    ++counts_.workerStarts;
    if (workerCount_ == workers_.size()) {
        ++counts_.observationFailures;
        return;
    }
    HANDLE monitor{};
    const auto process = GetCurrentProcess();
    if (!DuplicateHandle(process, GetCurrentThread(), process, &monitor, SYNCHRONIZE, FALSE, 0)) {
        ++counts_.observationFailures;
        return;
    }
    const auto value = reinterpret_cast<std::uintptr_t>(monitor);
    workers_[workerCount_++] = WorkerRecord{acquireLocked(ResourceKind::WorkerMonitor, value), value};
}

void ResourceObservation::releaseWorkers(bool verifyExit) noexcept
{
    const std::lock_guard lock(mutex_);
    for (std::size_t i = 0; i < workerCount_; ++i) {
        auto& worker = workers_[i];
        if (!worker.value) { continue; }
        const auto handle = reinterpret_cast<HANDLE>(worker.value);
        if (verifyExit && !worker.observedExit) {
            const auto outcome = WaitForSingleObject(handle, 0);
            if (outcome == WAIT_OBJECT_0) {
                worker.observedExit = true;
                ++counts_.workerExits;
            } else if (outcome != WAIT_TIMEOUT) {
                ++counts_.observationFailures;
            }
        }

        const auto success = CloseHandle(handle) != FALSE;
        closedLocked(worker.slot, worker.value, success);
        if (success) { worker.value = 0; }
    }
}

void ResourceObservation::collectWorkers() noexcept
{
    releaseWorkers(true);
}

ObservationSlot recordHandleAcquired(ResourceKind kind, std::uintptr_t value) noexcept
{
    const LastErrorGuard lastError;
    auto* observation = currentObservation.load();
    if (!observation || !value || value == reinterpret_cast<std::uintptr_t>(INVALID_HANDLE_VALUE)) { return 0; }
    const std::lock_guard lock(observation->mutex_);
    return observation->acquireLocked(kind, value);
}

void recordHandleClosed(ObservationSlot slot, std::uintptr_t value, bool success) noexcept
{
    const LastErrorGuard lastError;
    auto* observation = currentObservation.load();
    if (!observation) { return; }
    const std::lock_guard lock(observation->mutex_);
    observation->closedLocked(slot, value, success);
}

void recordWorkerOnOpen() noexcept
{
    const LastErrorGuard lastError;
    if (auto* observation = currentObservation.load()) { observation->recordWorker(); }
}

} // namespace motedeck::ipc::test
