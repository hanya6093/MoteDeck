#pragma once

#include <cstdint>
#include <memory>

#include "common/diagnostics/process_log.h"

class QCoreApplication;
class QObject;

namespace motedeck::app {

class RoleBehavior;
class RuntimeOwner;
struct QueryView;
using RoleBehaviorFactory = std::unique_ptr<RoleBehavior> (*)();

enum class StageResult { NotApplicable, Succeeded, Failed, Unconfirmed };
enum class CommunicationResult { NotOpened, Drained, Waiting };
enum class LogResult { Unavailable, Complete, Incomplete, Waiting };

struct EntryResult {
    StageResult startup = StageResult::Failed;
    StageResult cleanup = StageResult::NotApplicable;
    CommunicationResult communication = CommunicationResult::NotOpened;
    diagnostics::StartResult writerStart = diagnostics::StartResult::Unavailable;
    LogResult log = LogResult::Unavailable;
    int applicationExitCode = 0;
    bool guardInstalled = false;
    bool guardRestored = false;
    std::uint64_t ipcDiagnosticLosses = 0;

    int exitCode() const noexcept;
};

struct WindowState {
    int width;
    int height;
    bool hidden;
    bool frameless;
};

struct RoleInitialization {
    bool ready;
    QObject* window = nullptr;
    WindowState windowState{};
    RoleBehaviorFactory runtimeFactory = nullptr;
};

enum class Preparation { Pending, Ready, Failed };
enum class StartupWorkResult { Delivered, DeliveryFailed };

class StartupWork {
public:
    virtual ~StartupWork() = default;
    virtual StartupWorkResult run() noexcept = 0;
};

class StartupSlot {
public:
    virtual ~StartupSlot() = default;
    virtual bool submit(std::unique_ptr<StartupWork> work) noexcept = 0;
    virtual void requestShutdown() noexcept = 0;
};

class RoleResources {
public:
    virtual ~RoleResources() = default;
    virtual Preparation beginPreparation(StartupSlot&) { return Preparation::Ready; }
    virtual Preparation preparation() const noexcept { return Preparation::Ready; }
    virtual void cancelPreparation() noexcept {}
    virtual bool preparationBusy() const noexcept { return false; }
    virtual RoleInitialization initialize() = 0;
    virtual bool release() noexcept = 0;
};

enum class EntryContext { Idle, Attach };

enum class EntryPhase {
    ApplicationCreated, WriterStarted, BridgeBound, RoleInitialized, ReleaseRequested,
    RoleReleased, ExitRecorded, BridgeUnbound, WriterClosed,
    StartupWorkAccepted, StartupWorkRunning, StartupWorkDelivered, StartupWorkDeliveryFailed,
    StartupWorkReclaimed, RoleInitializing, ContextAccepted, FinishingLoop, RoleWaitingForStartupWork, Count
};

class EntryOwner {
public:
    virtual ~EntryOwner() = default;
    virtual std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() = 0;
    virtual EntryContext context() const noexcept = 0;
    virtual RuntimeOwner* runtimeOwner() noexcept { return nullptr; }
    virtual void configureRuntimeLog(diagnostics::ProcessLog&) noexcept {}
    virtual void observeQuery(const QueryView&) noexcept {}
    virtual void observe(EntryPhase) noexcept {}
    virtual void observeWindow(QObject&, const WindowState&) noexcept {}
};

// The executable provides these definitions. Observers are never called by a message handler.
bool enterProcessBoundary(ProcessRole role) noexcept;
int leaveProcessBoundary(ProcessRole role, const EntryResult& result) noexcept;
std::unique_ptr<EntryOwner> makeEntryDependencies(ProcessRole role);

using RoleCheck = bool (*)() noexcept;
using ApplicationEntry = EntryResult (*)(int&, char**, ProcessRole, RoleCheck);
using ApplicationLoop = int (*)();

int runEntry(int argc, char** argv, ProcessRole role, ApplicationEntry runApplication,
             RoleCheck check = nullptr) noexcept;
int runCoreEntry(int argc, char** argv, ProcessRole role, RoleCheck check = nullptr) noexcept;
EntryResult runApplication(QCoreApplication& application, ProcessRole role, RoleResources& resources,
                           ApplicationLoop exec);

} // namespace motedeck::app
