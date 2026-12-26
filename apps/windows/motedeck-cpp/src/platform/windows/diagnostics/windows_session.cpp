#include "platform/windows/diagnostics/windows_session.h"

#include <aclapi.h>
#include <sddl.h>
#include <ShlObj.h>

#include <algorithm>
#include <limits>
#include <utility>

namespace motedeck::windows::diagnostics_detail {
namespace {

struct WtsMemory {
    void operator()(void* memory) const noexcept
    {
        ::WTSFreeMemory(memory);
    }
};

struct TaskMemory {
    void operator()(void* memory) const noexcept
    {
        ::CoTaskMemFree(memory);
    }
};

struct LocalMemory {
    void operator()(void* memory) const noexcept
    {
        ::LocalFree(memory);
    }
};

SessionQuery queryLogon(std::uint32_t number)
{
    LPWSTR buffer = nullptr;
    DWORD bytes = 0;
    const auto ok = ::WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, number, WTSSessionInfo, &buffer, &bytes);
    const auto error = ok ? ERROR_SUCCESS : ::GetLastError();
    const std::unique_ptr<void, WtsMemory> storage{buffer};
    if (!ok || !buffer || bytes < sizeof(WTSINFOW)) {
        return {std::nullopt, error};
    }
    const auto& information = *reinterpret_cast<const WTSINFOW*>(buffer);
    if (information.SessionId != number || information.LogonTime.QuadPart <= 0 || information.UserName[0] == L'\0') {
        return {};
    }
    return {static_cast<std::uint64_t>(information.LogonTime.QuadPart), ERROR_SUCCESS, information.State};
}

std::optional<std::uint64_t> decimal(std::wstring_view input)
{
    if (input.empty() || (input.size() > 1 && input.front() == L'0')) {
        return std::nullopt;
    }
    std::uint64_t number = 0;
    for (const auto character : input) {
        if (character < L'0' || character > L'9') {
            return std::nullopt;
        }
        const auto digit = static_cast<std::uint64_t>(character - L'0');
        if (number > (std::numeric_limits<std::uint64_t>::max() - digit) / 10) {
            return std::nullopt;
        }
        number = number * 10 + digit;
    }
    return number;
}

class UserLogEnvironment final : public LogEnvironment {
public:
    UserLogEnvironment()
    {
        HANDLE raw = nullptr;
        if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &raw)) {
            return;
        }
        const Handle token{raw};
        DWORD bytes = 0;
        TOKEN_ELEVATION elevation{};
        if (!::GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &bytes)
            || elevation.TokenIsElevated) {
            return;
        }
        ::GetTokenInformation(token.get(), TokenUser, nullptr, 0, &bytes);
        if (::GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes < sizeof(TOKEN_USER)) {
            return;
        }
        tokenUser_.resize((bytes + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
        if (!::GetTokenInformation(token.get(), TokenUser, tokenUser_.data(), bytes, &bytes) || !::IsValidSid(user())) {
            tokenUser_.clear();
        }
    }

    std::optional<LogContext> context() const override
    {
        DWORD session = 0;
        if (!user() || !::ProcessIdToSessionId(::GetCurrentProcessId(), &session) || session == 0) {
            return std::nullopt;
        }
        const auto query = querySession(session);
        if (!query.logon) {
            return std::nullopt;
        }
        auto local = managedRoot();
        if (!local) {
            return std::nullopt;
        }
        LPWSTR rawSid = nullptr;
        if (!::ConvertSidToStringSidW(user(), &rawSid)) {
            return std::nullopt;
        }
        const std::unique_ptr<wchar_t, LocalMemory> sid{rawSid};
        return LogContext{std::move(*local), {session, *query.logon}, std::wstring{L"Global\\MoteDeck.Diagnostics."} + sid.get()};
    }

    std::optional<LocalPath> managedRoot() const override
    {
        if (!user()) {
            return std::nullopt;
        }
        PWSTR rawRoot = nullptr;
        const auto result = ::SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DONT_VERIFY, nullptr, &rawRoot);
        const std::unique_ptr<wchar_t, TaskMemory> root{rawRoot};
        if (FAILED(result) || !root) {
            return std::nullopt;
        }
        auto local = parseLocalPath(root.get());
        if (!local) {
            return std::nullopt;
        }
        local->components.insert(local->components.end(), {L"MoteDeck", L"logs", L"cpp"});
        return local;
    }

    SessionQuery querySession(std::uint32_t session) const override
    {
        return queryLogon(session);
    }

    std::optional<std::vector<std::uint32_t>> visibleSessions() const override
    {
        PWTS_SESSION_INFOW raw = nullptr;
        DWORD count = 0;
        const auto ok = ::WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &raw, &count);
        const std::unique_ptr<void, WtsMemory> storage{raw};
        if (!ok || !raw || count == 0) {
            return std::nullopt;
        }
        std::vector<std::uint32_t> numbers;
        numbers.reserve(count);
        for (DWORD index = 0; index < count; ++index) {
            numbers.push_back(raw[index].SessionId);
        }
        return numbers;
    }

    PSID user() const noexcept override
    {
        if (tokenUser_.empty()) {
            return nullptr;
        }
        return reinterpret_cast<const TOKEN_USER*>(tokenUser_.data())->User.Sid;
    }

private:
    std::vector<std::max_align_t> tokenUser_;
};

bool mutexOwnedBy(HANDLE mutex, PSID user) noexcept
{
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR raw = nullptr;
    const auto status = ::GetSecurityInfo(mutex, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION,
                                          &owner, nullptr, nullptr, nullptr, &raw);
    const std::unique_ptr<void, LocalMemory> descriptor{raw};
    return status == ERROR_SUCCESS && owner && ::EqualSid(owner, user);
}

} // namespace

bool operator==(const SessionGroup& first, const SessionGroup& second) noexcept
{
    return first.number == second.number && first.logon == second.logon;
}

bool operator==(const GroupEvidence& first, const GroupEvidence& second) noexcept
{
    return first.state == second.state && first.reusedLogon == second.reusedLogon;
}

GroupEvidence sessionEvidence(const LogEnvironment& environment, SessionGroup group, SessionGroup current)
{
    if (group.number == 0 || group.number == WTS_CURRENT_SESSION
        || current.number == 0 || current.number == WTS_CURRENT_SESSION || current.logon == 0) {
        return {};
    }
    const auto currentEvidence = environment.querySession(current.number);
    if (currentEvidence.error != ERROR_SUCCESS || currentEvidence.logon != current.logon
        || currentEvidence.state < WTSActive || currentEvidence.state > WTSInit) {
        return {};
    }
    if (group == current) {
        return {GroupState::Active, 0};
    }
    const auto evidence = environment.querySession(group.number);
    if (evidence.error == ERROR_SUCCESS && evidence.logon && *evidence.logon > 0
        && evidence.state >= WTSActive && evidence.state <= WTSInit) {
        return *evidence.logon == group.logon ? GroupEvidence{GroupState::Active, 0}
                                              : GroupEvidence{GroupState::Reused, *evidence.logon};
    }
    if (evidence.error == ERROR_CTX_WINSTATION_NOT_FOUND && group.number != current.number) {
        const auto visible = environment.visibleSessions();
        if (visible && std::find(visible->begin(), visible->end(), current.number) != visible->end()
            && std::find(visible->begin(), visible->end(), group.number) == visible->end()) {
            return {GroupState::Absent, 0};
        }
    }
    return {};
}

std::wstring groupName(SessionGroup group)
{
    return L"s-" + std::to_wstring(group.number) + L"-" + std::to_wstring(group.logon);
}

std::optional<SessionGroup> parseGroup(const std::wstring& name)
{
    if (name.rfind(L"s-", 0) != 0) {
        return std::nullopt;
    }
    const auto separator = name.find(L'-', 2);
    if (separator == std::wstring::npos) {
        return std::nullopt;
    }
    const auto session = decimal(std::wstring_view{name}.substr(2, separator - 2));
    const auto logon = decimal(std::wstring_view{name}.substr(separator + 1));
    if (!session || *session == 0 || *session >= std::numeric_limits<std::uint32_t>::max()
        || !logon || *logon == 0 || *logon > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return std::nullopt;
    }
    return SessionGroup{static_cast<std::uint32_t>(*session), *logon};
}

std::unique_ptr<LogEnvironment> userLogEnvironment()
{
    return std::make_unique<UserLogEnvironment>();
}

WriterLock::~WriterLock()
{
    reset();
}

WriterLock::WriterLock(WriterLock&& other) noexcept
    : handle_(std::move(other.handle_))
{
}

WriterLock& WriterLock::operator=(WriterLock&& other) noexcept
{
    reset();
    handle_ = std::move(other.handle_);
    return *this;
}

void WriterLock::reset() noexcept
{
    if (handle_) {
        ::ReleaseMutex(handle_.get());
        handle_.reset();
    }
}

LockState WriterLock::acquire(const std::wstring& name, PSID sid, bool create)
{
    reset();
    if (!sid) {
        return LockState::Unavailable;
    }
    constexpr DWORD kAccess = SYNCHRONIZE | MUTEX_MODIFY_STATE | READ_CONTROL;
    Handle handle;
    if (create) {
        LPWSTR rawSid = nullptr;
        if (!::ConvertSidToStringSidW(sid, &rawSid)) {
            return LockState::Unavailable;
        }
        const std::unique_ptr<wchar_t, LocalMemory> sidString{rawSid};
        const auto sddl = std::wstring{L"O:"} + sidString.get() + L"D:P(A;;GA;;;SY)(A;;GA;;;" + sidString.get() + L")";
        PSECURITY_DESCRIPTOR raw = nullptr;
        if (!::ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &raw, nullptr)) {
            return LockState::Unavailable;
        }
        const std::unique_ptr<void, LocalMemory> descriptor{raw};
        SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), raw, FALSE};
        handle.reset(::CreateMutexExW(&attributes, name.c_str(), 0, kAccess));
    } else {
        handle.reset(::OpenMutexW(kAccess, FALSE, name.c_str()));
        if (!handle && ::GetLastError() == ERROR_FILE_NOT_FOUND) {
            return LockState::Missing;
        }
    }
    if (!handle || !mutexOwnedBy(handle.get(), sid)) {
        return LockState::Unavailable;
    }
    const auto result = ::WaitForSingleObject(handle.get(), 0);
    if (result == WAIT_OBJECT_0 || result == WAIT_ABANDONED) {
        handle_ = std::move(handle);
        return result == WAIT_OBJECT_0 ? LockState::Acquired : LockState::Abandoned;
    }
    return result == WAIT_TIMEOUT ? LockState::Busy : LockState::Unavailable;
}

std::wstring writerMutex(const LogContext& context, SessionGroup group, ProcessRole role)
{
    const auto name = processRoleName(role);
    return context.mutexPrefix + L"." + groupName(group) + L"." + std::wstring{name.begin(), name.end()};
}

std::wstring maintenanceMutex(const LogContext& context)
{
    return context.mutexPrefix + L".maintenance";
}

} // namespace motedeck::windows::diagnostics_detail
