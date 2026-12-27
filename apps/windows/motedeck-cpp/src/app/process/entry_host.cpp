#include "app/process/role_runtime.h"
#include "app/process/entry_host.h"
#include <QCoreApplication>
#include <QScopedValueRollback>

#include "app/process/entry_diagnostics.h"

namespace motedeck::app {
namespace log = diagnostics;

EntryHost::EntryHost(QCoreApplication& application, ProcessRole role, RoleResources& resources, EntryOwner& owner)
    : role_(role), resources_(resources), owner_(owner)
{
    connect(&application, &QCoreApplication::aboutToQuit, this, &EntryHost::requestShutdown);
    connect(&timer_, &QTimer::timeout, this, &EntryHost::poll);
    connect(&idleShutdown_, &QTimer::timeout, this, &EntryHost::requestShutdown);
    idleShutdown_.setSingleShot(true);
}

bool EntryHost::start() noexcept
{
    if (startAttempted_) {
        return false;
    }
    startAttempted_ = true;
    if (!wake_.valid()) {
        return false;
    }
    bridge_.setDeadline(BridgeConfirmation::Clock::now() + std::chrono::seconds{5});
    try {
        manager_ = std::thread(&EntryHost::manage, this);
    } catch (...) {
        return false;
    }
    timer_.start(5);
    return true;
}

void EntryHost::publishStartup(Startup startup) noexcept
{
    startup_.store(startup, std::memory_order_release);
    wake_.notify();
}

void EntryHost::requestShutdown() noexcept
{
    if (stopping_.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    idleShutdown_.stop();
    if (preparationAttempted_ && !roleAttempted_) {
        const QScopedValueRollback<bool> inCancellation(cancelling_, true);
        resources_.cancelPreparation();
    }
    if (startup_.load(std::memory_order_relaxed) == Startup::Pending) {
        publishStartup(Startup::Cancelled);
    }
    wake_.notify();
}

bool EntryHost::submit(std::unique_ptr<StartupWork> work) noexcept
{
    if (!work || stopping_.load(std::memory_order_relaxed)
        || startup_.load(std::memory_order_relaxed) != Startup::Pending
        || workState_.load(std::memory_order_relaxed) != WorkState::Empty) {
        return false;
    }
    work_ = std::move(work);
    // Order the acceptance checkpoint before the manager can take the work.
    owner_.observe(EntryPhase::StartupWorkAccepted);
    workState_.store(WorkState::Queued, std::memory_order_release);
    wake_.notify();
    return true;
}

void EntryHost::initializeRole() noexcept
{
    roleAttempted_ = true;
    owner_.observe(EntryPhase::RoleInitializing);
    bool ready = false;
    try {
        const auto initialized = resources_.initialize();
        if (initialized.window) {
            owner_.observeWindow(*initialized.window, initialized.windowState);
        }
        ready = initialized.ready;
        runtimeFactory_ = initialized.runtimeFactory;
    } catch (...) {
        // A partially initialized role follows the same release path.
    }
    if (stopping_.load(std::memory_order_relaxed)) {
        return;
    }
    if (!ready) {
        publishStartup(Startup::RoleFailed);
        requestShutdown();
        return;
    }
    owner_.observe(EntryPhase::RoleInitialized);
    if (stopping_.load(std::memory_order_relaxed)) {
        return;
    }
    publishStartup(Startup::Ready);
    owner_.observe(EntryPhase::ContextAccepted);
    if (owner_.context() == EntryContext::Idle) {
        idleShutdown_.start(0);
    }
}

void EntryHost::beginPreparation() noexcept
{
    preparationAttempted_ = true;
    try {
        preparationFailed_ = resources_.beginPreparation(*this) == Preparation::Failed;
    } catch (...) {
        preparationFailed_ = true;
    }
}

void EntryHost::consumeWorkResult() noexcept
{
    if (workReclaimed_) {
        return;
    }
    const auto state = workState_.load(std::memory_order_acquire);
    if (state == WorkState::Delivered || state == WorkState::DeliveryFailed) {
        workReclaimed_ = true;
        deliveryFailed_ = state == WorkState::DeliveryFailed;
        owner_.observe(EntryPhase::StartupWorkReclaimed);
    }
}

void EntryHost::checkStartup() noexcept
{
    if (startup_.load(std::memory_order_relaxed) != Startup::Pending) {
        return;
    }
    if (!preparationAttempted_) {
        switch (bridge_.decision()) {
        case BridgeConfirmation::State::Bound:
            beginPreparation();
            break;
        case BridgeConfirmation::State::Failed:
            publishStartup(Startup::FilterFailed);
            requestShutdown();
            return;
        case BridgeConfirmation::State::TimedOut:
            publishStartup(Startup::FilterTimedOut);
            requestShutdown();
            return;
        case BridgeConfirmation::State::Pending:
            return;
        }
    }
    if (stopping_.load(std::memory_order_relaxed)) {
        return;
    }
    const auto preparation = resources_.preparation();
    if (deliveryFailed_ || preparationFailed_ || preparation == Preparation::Failed) {
        publishStartup(Startup::RoleFailed);
        requestShutdown();
        return;
    }
    if (preparation != Preparation::Ready || resources_.preparationBusy()) {
        return;
    }
    if (!workReclaimed_ && workState_.load(std::memory_order_relaxed) != WorkState::Empty) {
        if (!observedWorkWait_) {
            observedWorkWait_ = true;
            owner_.observe(EntryPhase::RoleWaitingForStartupWork);
        }
        return;
    }
    initializeRole();
}

void EntryHost::releaseRole() noexcept
{
    releaseScheduled_ = false;
    if (polling_ || cancelling_ || resources_.preparationBusy()) {
        return;
    }
    const QScopedValueRollback<bool> inRelease(polling_, true);
    releaseStarted_ = true;
    if (preparationAttempted_) {
        cleanup_ = resources_.release() ? StageResult::Succeeded : StageResult::Failed;
    }
    if (deliveryFailed_) {
        cleanup_ = StageResult::Failed;
    }
    owner_.observe(EntryPhase::RoleReleased);
    released_.store(true, std::memory_order_release);
    wake_.notify();
}

void EntryHost::poll() noexcept
{
    if (polling_ || cancelling_) {
        return;
    }
    const QScopedValueRollback<bool> inPoll(polling_, true);
    consumeWorkResult();
    checkStartup();
    if (!releaseStarted_ && role_ == ProcessRole::Widget) {
        if (auto* runtime = runtime_.load(std::memory_order_acquire)) {
            const auto view = runtime->queryView();
            const auto publication = view.publication();
            if (publication != lastQueryPublication_) {
                lastQueryPublication_ = publication;
                owner_.observeQuery(view);
            }
        }
    }
    if (runtimeFailed_.load(std::memory_order_acquire)) {
        requestShutdown();
    }
    if (!releaseScheduled_ && !releaseStarted_ && releaseRequested_.load(std::memory_order_acquire)
        && !resources_.preparationBusy()
        && (workReclaimed_ || workState_.load(std::memory_order_relaxed) == WorkState::Empty)) {
        // Release in a later application-thread dispatch, after notifications already posted by cancellation.
        releaseScheduled_ = QMetaObject::invokeMethod(this, &EntryHost::releaseRole, Qt::QueuedConnection);
    }
    if (!windows::entryThreadFinished(manager_)) {
        return;
    }
    manager_.join();
    timer_.stop();
    if (!finishing_) {
        QCoreApplication::quit();
    }
}

EntryResult EntryHost::takeResult(int applicationExitCode)
{
    requestShutdown();
    finishing_ = true;
    if (manager_.joinable()) {
        owner_.observe(EntryPhase::FinishingLoop);
    }
    while (manager_.joinable()) {
        // An additional application quit can invalidate exec(), but cannot disable dispatch for cleanup.
        finishingLoop_.processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::ExcludeSocketNotifiers
                                     | QEventLoop::WaitForMoreEvents);
    }
    result_.applicationExitCode = applicationExitCode;
    return result_;
}

void EntryHost::runStartupWork() noexcept
{
    workState_.store(WorkState::Running, std::memory_order_relaxed);
    owner_.observe(EntryPhase::StartupWorkRunning);
    const auto result = work_->run();
    work_.reset();
    const bool delivered = result == StartupWorkResult::Delivered;
    // Capture the terminal edge before making it visible to the application.
    owner_.observe(delivered ? EntryPhase::StartupWorkDelivered : EntryPhase::StartupWorkDeliveryFailed);
    workState_.store(delivered ? WorkState::Delivered : WorkState::DeliveryFailed, std::memory_order_release);
}

void EntryHost::manage() noexcept
{
    EntryDiagnostics diagnostics{role_, owner_};
    const bool installed = diagnostics.start();
    bridge_.publish(installed);

    Startup startup;
    for (;;) {
        startup = startup_.load(std::memory_order_acquire);
        if (workState_.load(std::memory_order_acquire) == WorkState::Queued) {
            runStartupWork();
            continue;
        }
        if (startup != Startup::Pending) {
            break;
        }
        wake_.wait();
    }
    switch (startup) {
    case Startup::Ready:
        result_.startup = StageResult::Succeeded;
        diagnostics.submit(log::EventKind::ProcessReady, log::Result::Ok);
        break;
    case Startup::Cancelled:
        result_.startup = StageResult::NotApplicable;
        diagnostics.submit(log::EventKind::ProcessStart, log::Result::Stopped);
        break;
    case Startup::RoleFailed:
        diagnostics.submit(log::EventKind::ProcessReady, log::Result::Failed, log::Reason::Unavailable);
        break;
    case Startup::FilterTimedOut:
        result_.startup = StageResult::Unconfirmed;
        diagnostics.submit(log::EventKind::ProcessStart, log::Result::Failed, log::Reason::Unavailable);
        break;
    case Startup::FilterFailed:
        diagnostics.submit(log::EventKind::ProcessStart, log::Result::Failed, log::Reason::Unavailable);
        break;
    case Startup::Pending:
        break;
    }

    std::unique_ptr<RoleRuntime> runtime;
    if (startup == Startup::Ready && owner_.context() == EntryContext::Attach
        && !stopping_.load(std::memory_order_acquire)) {
        runtime = startRuntime(diagnostics);
    }
    while (!stopping_.load(std::memory_order_acquire)) {
        if (runtime) {
            runtime->reclaim();
            if (runtime->failed()) {
                runtimeFailed_.store(true, std::memory_order_release);
            }
        }
        wake_.wait();
    }
    diagnostics.submit(log::EventKind::ProcessStop, log::Result::Begin);
    if (runtime) {
        runtime->stop();
        while (!runtime->done()) {
            runtime->reclaim();
            if (!runtime->done()) {
                wake_.wait();
            }
        }
        runtime->join();
        result_.ipcDiagnosticLosses = runtime->diagnosticLosses();
        if (runtime->failed()) {
            runtimeFailed_.store(true, std::memory_order_release);
        }
        if (runtime->usedIpc()) {
            result_.communication = CommunicationResult::Drained;
            diagnostics.submit(log::EventKind::ProcessCleanup, log::Result::Ok, {}, log::Stage::Ipc);
        }
    }
    owner_.observe(EntryPhase::ReleaseRequested);
    releaseRequested_.store(true, std::memory_order_release);
    while (!released_.load(std::memory_order_acquire)) {
        wake_.wait();
    }
    runtime_.store(nullptr, std::memory_order_release);
    runtime.reset();
    result_.cleanup = runtimeFailed_.load(std::memory_order_acquire) ? StageResult::Failed : cleanup_;
    if (cleanup_ == StageResult::Succeeded) {
        diagnostics.submit(log::EventKind::ProcessCleanup, log::Result::Ok, {}, log::Stage::Cleanup);
    } else if (cleanup_ == StageResult::Failed) {
        diagnostics.submit(log::EventKind::ProcessCleanup, log::Result::Failed, log::Reason::Unavailable,
                           log::Stage::Cleanup);
    }
    const bool failed = result_.startup == StageResult::Failed || result_.startup == StageResult::Unconfirmed
        || result_.cleanup == StageResult::Failed;
    if (failed) {
        diagnostics.submit(log::EventKind::ProcessExit, log::Result::Failed, log::Reason::Unavailable);
    } else {
        diagnostics.submit(log::EventKind::ProcessExit, log::Result::Stopped);
    }
    owner_.observe(EntryPhase::ExitRecorded);
    diagnostics.close(result_);
}

std::unique_ptr<RoleRuntime> EntryHost::startRuntime(EntryDiagnostics& diagnostics) noexcept
{
    std::unique_ptr<RoleRuntime> runtime;
    auto* owner = owner_.runtimeOwner();
    try {
        if (owner && runtimeFactory_) {
            runtime = std::make_unique<RoleRuntime>(role_, *owner, runtimeFactory_(), diagnostics.prepareRuntime(),
                                                    stopping_, wake_);
        }
    } catch (...) {
        // No endpoint is available until the role thread starts.
    }
    if (!runtime || !runtime->start()) {
        runtimeFailed_.store(true, std::memory_order_release);
        diagnostics.submit(log::EventKind::ProcessCleanup, log::Result::Failed, log::Reason::Unavailable,
                           log::Stage::Ipc);
        return {};
    }
    runtime_.store(runtime.get(), std::memory_order_release);
    return runtime;
}

} // namespace motedeck::app
