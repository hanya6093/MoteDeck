#pragma once

#include "platform/windows/diagnostics/windows_files.h"

#include <WtsApi32.h>

namespace motedeck::windows::diagnostics_detail {

struct SessionGroup {
    std::uint32_t number;
    std::uint64_t logon;
};

bool operator==(const SessionGroup& first, const SessionGroup& second) noexcept;
std::wstring groupName(SessionGroup group);
std::optional<SessionGroup> parseGroup(const std::wstring& name);

struct LogContext {
    LocalPath root;
    SessionGroup current;
    std::wstring mutexPrefix;
};

enum class GroupState { Active, Reused, Absent, Unknown };

struct SessionQuery {
    std::optional<std::uint64_t> logon;
    DWORD error = ERROR_SUCCESS;
    WTS_CONNECTSTATE_CLASS state = WTSActive;
};

struct GroupEvidence {
    GroupState state = GroupState::Unknown;
    std::uint64_t reusedLogon = 0;
};

bool operator==(const GroupEvidence& first, const GroupEvidence& second) noexcept;

class LogEnvironment {
public:
    virtual ~LogEnvironment() = default;
    virtual std::optional<LocalPath> managedRoot() const = 0;
    virtual std::optional<LogContext> context() const = 0;
    virtual SessionQuery querySession(std::uint32_t session) const = 0;
    virtual std::optional<std::vector<std::uint32_t>> visibleSessions() const = 0;
    virtual PSID user() const noexcept = 0;
    virtual std::chrono::steady_clock::time_point steadyNow() const noexcept
    {
        return std::chrono::steady_clock::now();
    }
};

std::unique_ptr<LogEnvironment> userLogEnvironment();
GroupEvidence sessionEvidence(const LogEnvironment& environment, SessionGroup group, SessionGroup current);
void maintainEndedGroups(const LogEnvironment& environment, const LogContext& context);

enum class LockState { Acquired, Abandoned, Busy, Missing, Unavailable };

class WriterLock {
public:
    WriterLock() noexcept = default;
    ~WriterLock();
    WriterLock(WriterLock&& other) noexcept;
    WriterLock& operator=(WriterLock&& other) noexcept;
    void reset() noexcept;
    LockState acquire(const std::wstring& name, PSID sid, bool create);

private:
    Handle handle_;
};

std::wstring writerMutex(const LogContext& context, SessionGroup group, ProcessRole role);
std::wstring maintenanceMutex(const LogContext& context);

} // namespace motedeck::windows::diagnostics_detail
