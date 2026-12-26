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

class EntryHost : public QObject {
public:
    EntryHost(QCoreApplication& application, ProcessRole role, RoleResources& resources, EntryOwner& owner);

    bool start() noexcept;
    void requestShutdown() noexcept;
    EntryResult takeResult(int applicationExitCode);

private:
    enum class Startup { Pending, Ready, Cancelled, FilterFailed, FilterTimedOut, RoleFailed };

    void manage() noexcept;
    void poll() noexcept;
    void checkStartup() noexcept;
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
    std::atomic<bool> stopping_{false};
    std::atomic<bool> releaseRequested_{false};
    std::atomic<bool> released_{false};
    StageResult cleanup_ = StageResult::NotApplicable;
    bool startAttempted_ = false;
    bool roleAttempted_ = false;
    bool initializingRole_ = false;
    bool releaseStarted_ = false;
    bool finishing_ = false;
    EntryResult result_;
};

} // namespace motedeck::app
