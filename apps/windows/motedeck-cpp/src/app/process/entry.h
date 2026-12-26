#pragma once

#include <memory>

#include "common/diagnostics/process_log.h"

class QCoreApplication;
class QObject;

namespace motedeck::app {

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
};

class RoleResources {
public:
    virtual ~RoleResources() = default;
    virtual RoleInitialization initialize() = 0;
    virtual bool release() noexcept = 0;
};

enum class EntryContext { Idle };

enum class EntryPhase {
    ApplicationCreated, WriterStarted, BridgeBound, RoleInitialized, ReleaseRequested,
    RoleReleased, ExitRecorded, BridgeUnbound, WriterClosed, Count
};

class EntryOwner {
public:
    virtual ~EntryOwner() = default;
    virtual std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() = 0;
    virtual EntryContext context() const noexcept = 0;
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
