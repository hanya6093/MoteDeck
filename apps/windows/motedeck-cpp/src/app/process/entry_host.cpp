#include "app/process/entry_host.h"

#include <QCoreApplication>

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
    if (startup_.load(std::memory_order_relaxed) == Startup::Pending) {
        publishStartup(Startup::Cancelled);
    }
    wake_.notify();
}

void EntryHost::initializeRole() noexcept
{
    roleAttempted_ = true;
    initializingRole_ = true;
    bool ready = false;
    try {
        const auto initialized = resources_.initialize();
        if (initialized.window) {
            owner_.observeWindow(*initialized.window, initialized.windowState);
        }
        ready = initialized.ready;
    } catch (...) {
        // A partially initialized role follows the same release path.
    }
    if (ready) {
        owner_.observe(EntryPhase::RoleInitialized);
    }
    initializingRole_ = false;
    if (stopping_.load(std::memory_order_relaxed)) {
        return;
    }
    if (!ready) {
        publishStartup(Startup::RoleFailed);
        requestShutdown();
        return;
    }
    publishStartup(Startup::Ready);
    if (owner_.context() == EntryContext::Idle) {
        idleShutdown_.start(0);
    }
}

void EntryHost::checkStartup() noexcept
{
    if (startup_.load(std::memory_order_relaxed) != Startup::Pending) {
        return;
    }
    switch (bridge_.decision()) {
    case BridgeConfirmation::State::Bound:
        initializeRole();
        return;
    case BridgeConfirmation::State::Failed:
        publishStartup(Startup::FilterFailed);
        break;
    case BridgeConfirmation::State::TimedOut:
        publishStartup(Startup::FilterTimedOut);
        break;
    case BridgeConfirmation::State::Pending:
        return;
    }
    requestShutdown();
}

void EntryHost::releaseRole() noexcept
{
    releaseStarted_ = true;
    if (roleAttempted_) {
        cleanup_ = resources_.release() ? StageResult::Succeeded : StageResult::Failed;
    }
    owner_.observe(EntryPhase::RoleReleased);
    released_.store(true, std::memory_order_release);
    wake_.notify();
}

void EntryHost::poll() noexcept
{
    if (initializingRole_) {
        return;
    }
    checkStartup();
    if (!releaseStarted_ && releaseRequested_.load(std::memory_order_acquire)) {
        releaseRole();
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
    while (manager_.joinable()) {
        // An additional application quit can invalidate exec(), but cannot disable dispatch for cleanup.
        finishingLoop_.processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::ExcludeSocketNotifiers
                                     | QEventLoop::WaitForMoreEvents);
    }
    result_.applicationExitCode = applicationExitCode;
    return result_;
}

void EntryHost::manage() noexcept
{
    EntryDiagnostics diagnostics{role_, owner_};
    const bool installed = diagnostics.start();
    bridge_.publish(installed);

    auto startup = startup_.load(std::memory_order_acquire);
    while (startup == Startup::Pending) {
        wake_.wait();
        startup = startup_.load(std::memory_order_acquire);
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

    while (!stopping_.load(std::memory_order_acquire)) {
        wake_.wait();
    }
    diagnostics.submit(log::EventKind::ProcessStop, log::Result::Begin);
    owner_.observe(EntryPhase::ReleaseRequested);
    releaseRequested_.store(true, std::memory_order_release);
    while (!released_.load(std::memory_order_acquire)) {
        wake_.wait();
    }
    result_.cleanup = cleanup_;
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

} // namespace motedeck::app
