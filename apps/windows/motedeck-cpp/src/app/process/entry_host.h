#pragma once

#include <atomic>
#include <thread>

#include <QEventLoop>
#include <QObject>
#include <QTimer>

#include "app/process/bridge_confirmation.h"
#include "app/process/entry.h"
#include "platform/windows/process/entry_signal.h"

namespace motedeck::app {

class EntryDiagnostics;
class RoleRuntime;

class EntryHost : public QObject, private StartupSlot {
public:
    EntryHost(QCoreApplication& application, ProcessRole role, RoleResources& resources, EntryOwner& owner);

    bool start() noexcept;
    void requestShutdown() noexcept override;
    EntryResult takeResult(int applicationExitCode);

private:
    enum class Startup { Pending, Ready, Cancelled, FilterFailed, FilterTimedOut, RoleFailed };
    enum class WorkState { Empty, Queued, Running, Delivered, DeliveryFailed };

    bool submit(std::unique_ptr<StartupWork> work) noexcept override;
    void manage() noexcept;
    std::unique_ptr<RoleRuntime> startRuntime(EntryDiagnostics& diagnostics) noexcept;
    void poll() noexcept;
    void checkStartup() noexcept;
    void beginPreparation() noexcept;
    void consumeWorkResult() noexcept;
    void runStartupWork() noexcept;
    void initializeRole() noexcept;
    void releaseRole() noexcept;
    void publishStartup(Startup startup) noexcept;

    const ProcessRole role_;
    RoleResources& resources_;
    EntryOwner& owner_;
    windows::EntrySignal wake_;
    std::thread manager_;
    QTimer timer_;
    QTimer idleShutdown_;
    QEventLoop finishingLoop_;
    BridgeConfirmation bridge_;
    std::atomic<Startup> startup_{Startup::Pending};
    std::unique_ptr<StartupWork> work_;
    std::atomic<WorkState> workState_{WorkState::Empty};
    std::atomic<bool> stopping_{false};
    std::atomic<bool> releaseRequested_{false};
    std::atomic<bool> released_{false};
    std::atomic<bool> runtimeFailed_{false};
    std::atomic<RoleRuntime*> runtime_{nullptr};
    RoleBehaviorFactory runtimeFactory_ = nullptr;
    std::uint64_t lastQueryPublication_ = 0;
    StageResult cleanup_ = StageResult::NotApplicable;
    bool startAttempted_ = false;
    bool preparationAttempted_ = false;
    bool preparationFailed_ = false;
    bool workReclaimed_ = false;
    bool deliveryFailed_ = false;
    bool observedWorkWait_ = false;
    bool roleAttempted_ = false;
    bool polling_ = false;
    bool cancelling_ = false;
    bool releaseScheduled_ = false;
    bool releaseStarted_ = false;
    bool finishing_ = false;
    EntryResult result_;
};

} // namespace motedeck::app
