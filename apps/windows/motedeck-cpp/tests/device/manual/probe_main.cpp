#include "probe_control.h"
#include "console_input.h"

#include "platform/windows/device/paired/windows_paired.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <array>
#include <cstdio>

namespace motedeck::device::manual {
namespace {

class Token {
public:
    ~Token()
    {
        if (m_handle) {
            CloseHandle(m_handle);
        }
    }

    bool open() noexcept { return OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &m_handle) != FALSE; }

    template<class Value>
    bool read(TOKEN_INFORMATION_CLASS kind, Value& value) const noexcept
    {
        DWORD length = 0;
        return GetTokenInformation(m_handle, kind, &value, sizeof(value), &length)
            && length == sizeof(value);
    }

    std::optional<bool> ordinaryUser() const noexcept
    {
        struct TokenUserBuffer {
            TOKEN_USER user;
            std::array<BYTE, SECURITY_MAX_SID_SIZE> sid;
        } data{};
        DWORD length = 0;
        if (!GetTokenInformation(m_handle, TokenUser, &data, sizeof(data), &length)
            || length < sizeof(TOKEN_USER)) {
            return std::nullopt;
        }
        const auto sid = data.user.User.Sid;
        if (!sid || !IsValidSid(sid)) {
            return std::nullopt;
        }
        return !IsWellKnownSid(sid, WinLocalSystemSid) && !IsWellKnownSid(sid, WinLocalServiceSid)
            && !IsWellKnownSid(sid, WinNetworkServiceSid);
    }

private:
    HANDLE m_handle = nullptr;
};

const char* nameToken(NameClass name) noexcept
{
    return name == NameClass::Chromecast ? "Chromecast Remote" : "Google TV Remote";
}

const char* linkToken(Link link) noexcept
{
    switch (link) {
    case Link::Connected: return "true";
    case Link::Disconnected: return "false";
    default: return "unknown";
    }
}

const char* stepToken(Step step) noexcept
{
    switch (step) {
    case Step::Request: return "Request";
    case Step::Apartment: return "Apartment";
    case Step::EnumeratePaired: return "EnumeratePaired";
    case Step::ReadPaired: return "ReadPaired";
    case Step::Match: return "Match";
    case Step::Cleanup: return "Cleanup";
    default: return "Unknown";
    }
}

const char* reasonToken(Reason reason) noexcept
{
    switch (reason) {
    case Reason::Closed: return "Closed";
    case Reason::Busy: return "Busy";
    case Reason::InvalidProfile: return "InvalidProfile";
    case Reason::InvalidKey: return "InvalidKey";
    case Reason::Stale: return "Stale";
    case Reason::Timeout: return "Timeout";
    case Reason::Cancelled: return "Cancelled";
    case Reason::StartFailed: return "StartFailed";
    case Reason::NotFound: return "NotFound";
    case Reason::ProfileConflict: return "ProfileConflict";
    case Reason::IdentityConflict: return "IdentityConflict";
    case Reason::Capacity: return "Capacity";
    case Reason::Unconfirmed: return "Unconfirmed";
    case Reason::Access: return "Access";
    case Reason::System: return "System";
    case Reason::Malformed: return "Malformed";
    case Reason::Interrupted: return "Interrupted";
    case Reason::CleanupFailed: return "CleanupFailed";
    default: return "Unexpected";
    }
}

const char* cleanupToken(CleanupState cleanup) noexcept
{
    switch (cleanup) {
    case CleanupState::None: return "none";
    case CleanupState::Pending: return "pending";
    case CleanupState::Confirmed: return "confirmed";
    default: return "unconfirmed";
    }
}

void printFailure(const Failure& failure) noexcept
{
    std::fprintf(stderr, "paired step=%s reason=%s", stepToken(failure.step), reasonToken(failure.reason));
    if (failure.system && failure.system->domain == ErrorDomain::HResult) {
        std::fprintf(stderr, " domain=HRESULT code=0x%08lX", static_cast<unsigned long>(failure.system->code));
    } else if (failure.system && failure.system->domain == ErrorDomain::Win32) {
        std::fprintf(stderr, " domain=Win32 code=0x%08lX", static_cast<unsigned long>(failure.system->code));
    }
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

class WindowsInteraction final : public ProbeInteraction {
public:
    ProbePermission permission() noexcept override
    {
        Token token;
        TOKEN_ELEVATION elevation{};
        DWORD session = 0;
        if (!token.open() || !token.read(TokenElevation, elevation) || !token.read(TokenSessionId, session)) {
            return {};
        }
        const auto ordinaryUser = token.ordinaryUser();
        return {ordinaryUser.has_value(), elevation.TokenIsElevated != 0, session != 0,
                ordinaryUser.value_or(false)};
    }

    ProbeConsole console() noexcept override
    {
        DWORD mode = 0;
        return {GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != FALSE,
                GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != FALSE,
                GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &mode) != FALSE};
    }

    bool prepareInput() noexcept override { return m_input.prepare(); }
    Cleanup finishInput() noexcept override { return m_input.finish(); }
    bool interrupted() noexcept override { return m_input.interrupted(); }
    std::optional<std::wstring_view> readLine() noexcept override { return m_input.readLine(); }

    void write(const ProbeEvent& event) noexcept override
    {
        switch (event.kind) {
        case EventKind::ChooseName:
            std::puts("Choose 1 for Chromecast Remote or 2 for Google TV Remote. Esc cancels.");
            break;
        case EventKind::AllowFirstRead:
            std::puts("Type YES to allow a read-only check of paired devices.");
            break;
        case EventKind::CandidateCount:
            std::printf("paired name=%s candidates=%zu\n", nameToken(event.name), event.count);
            break;
        case EventKind::FirstObservation:
            std::printf("paired initial name=%s paired=true connected=%s\n", nameToken(event.name), linkToken(event.link));
            break;
        case EventKind::AllowRecheck:
            std::puts("Type YES to recheck the same device.");
            break;
        case EventKind::RecheckObservation:
            std::printf("paired recheck name=%s paired=true connected=%s same_container=true\n",
                        nameToken(event.name), linkToken(event.link));
            break;
        case EventKind::Failure:
            printFailure(*event.failure);
            break;
        case EventKind::Cleanup:
            std::printf("paired cleanup=%s\n", cleanupToken(event.cleanup.state));
            if (event.cleanup.error) {
                printFailure(*event.cleanup.error);
            }
            break;
        case EventKind::InputCleanup:
            std::printf("paired input_cleanup=%s\n", cleanupToken(event.cleanup.state));
            if (event.cleanup.error) {
                printFailure(*event.cleanup.error);
            }
            break;
        }
        std::fflush(stdout);
    }

private:
    WindowsConsoleAccess m_access;
    ConsoleInput m_input{m_access, windowsInterrupt()};
};

class WindowsOperations final : public ProbeOperations {
    std::shared_ptr<PairedSource> openSource() override { return makeWindowsPairedSource(); }
};

} // namespace
} // namespace motedeck::device::manual

int wmain(int argc, wchar_t** argv)
{
    motedeck::device::manual::WindowsInteraction interaction;
    motedeck::device::manual::WindowsOperations operations;
    return motedeck::device::manual::runProbe(argc - 1, argc == 2 ? argv[1] : nullptr, interaction, operations);
}
