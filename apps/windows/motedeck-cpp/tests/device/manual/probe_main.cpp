#include "probe_control.h"
#include "probe_interfaces.h"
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
    case Step::EnumerateHid: return "EnumerateHid";
    case Step::Interface: return "Interface";
    case Step::Container: return "Container";
    case Step::Hardware: return "Hardware";
    case Step::Node: return "Node";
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
    case Reason::NoInterface: return "NoInterface";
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

void printFailure(const char* mode, const Failure& failure) noexcept
{
    std::fprintf(stderr, "%s step=%s reason=%s", mode, stepToken(failure.step), reasonToken(failure.reason));
    if (failure.system && failure.system->domain == ErrorDomain::HResult) {
        std::fprintf(stderr, " domain=HRESULT code=0x%08lX", static_cast<unsigned long>(failure.system->code));
    } else if (failure.system && failure.system->domain == ErrorDomain::Win32) {
        std::fprintf(stderr, " domain=Win32 code=0x%08lX", static_cast<unsigned long>(failure.system->code));
    } else if (failure.system && failure.system->domain == ErrorDomain::ConfigRet) {
        std::fprintf(stderr, " domain=CONFIGRET code=0x%08lX", static_cast<unsigned long>(failure.system->code));
    }
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

class WindowsInteraction final : public ProbeInteraction {
public:
    explicit WindowsInteraction(const char* mode) noexcept : m_mode(mode) {}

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
            printRecheck(event);
            break;
        case EventKind::Failure:
            printFailure(m_mode, *event.failure);
            break;
        case EventKind::Cleanup:
            std::printf("%s cleanup=%s\n", m_mode, cleanupToken(event.cleanup.state));
            if (event.cleanup.error) {
                printFailure(m_mode, *event.cleanup.error);
            }
            break;
        case EventKind::InputCleanup:
            std::printf("%s input_cleanup=%s\n", m_mode, cleanupToken(event.cleanup.state));
            if (event.cleanup.error) {
                printFailure(m_mode, *event.cleanup.error);
            }
            break;
        }
        std::fflush(stdout);
    }

private:
    static void printRecheck(const ProbeEvent& event) noexcept
    {
        if (!event.interfaces) {
            std::printf("paired recheck name=%s paired=true connected=%s same_container=true\n",
                        nameToken(event.name), linkToken(event.link));
            return;
        }
        const auto& summary = *event.interfaces;
        std::printf("interfaces recheck name=%s paired=true connected=%s same_container=true nodes_started=%s "
                    "interfaces_before=%zu interfaces_after=%zu vid=%04X pid=%04X rev=%04X\n",
                    nameToken(event.name), linkToken(event.link), summary.nodesStarted ? "true" : "false",
                    summary.rawCount, summary.interfaceCount, static_cast<unsigned>(summary.vid),
                    static_cast<unsigned>(summary.pid), static_cast<unsigned>(summary.revision));
    }

    const char* m_mode;
    WindowsConsoleAccess m_access;
    ConsoleInput m_input{m_access, windowsInterrupt()};
};

class WindowsOperations final : public ProbeOperations {
    std::shared_ptr<PairedSource> openSource() override { return makeWindowsPairedSource(); }
    bool supportsInterfaces() const noexcept override { return true; }
    std::unique_ptr<InterfaceProbeQuery> createInterfaceRecheck(std::shared_ptr<PairedSource> source) override
    {
        return std::make_unique<InterfaceRecheck>(std::move(source));
    }
};

} // namespace
} // namespace motedeck::device::manual

int wmain(int argc, wchar_t** argv)
{
    const auto* mode = argc == 2 && std::wstring_view(argv[1]) == L"--interfaces" ? "interfaces" : "paired";
    motedeck::device::manual::WindowsInteraction interaction(mode);
    motedeck::device::manual::WindowsOperations operations;
    return motedeck::device::manual::runProbe(argc - 1, argc == 2 ? argv[1] : nullptr, interaction, operations);
}
