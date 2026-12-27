#include "private_console_process.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace motedeck::device::test {
namespace {

using namespace std::chrono_literals;
constexpr std::wstring_view initialFlag = L" --motedeck-private-console-initial";
constexpr std::wstring_view recheckFlag = L" --motedeck-private-console-recheck";
constexpr std::wstring_view noReadyFlag = L" --motedeck-private-console-no-ready";
constexpr std::wstring_view abnormalFlag = L" --motedeck-private-console-abnormal";
constexpr std::wstring_view ticketArgument = L" --motedeck-private-console-ticket=";
constexpr std::wstring_view ticketPrefix = L"Local\\MoteDeck-B-Console-";
constexpr DWORD ticketMark = 0x4d443132;
constexpr auto activeMark = "MD012-PRIVATE-CONSOLE-ACTIVE";
constexpr auto passedMark = "MD012-PRIVATE-CONSOLE-PASSED";
constexpr std::size_t maxOutput = 32 * 1024;

struct ChildTicket {
    DWORD mark;
    DWORD processId;
};

class Handle {
public:
    Handle() noexcept = default;
    explicit Handle(HANDLE value) noexcept : m_value(value) {}
    Handle(Handle&& other) noexcept : m_value(std::exchange(other.m_value, nullptr)) {}
    ~Handle() { close(); }

    HANDLE get() const noexcept { return m_value; }
    HANDLE* put() noexcept { return &m_value; }
    explicit operator bool() const noexcept { return m_value != nullptr; }

    bool close() noexcept
    {
        const auto value = std::exchange(m_value, nullptr);
        return !value || CloseHandle(value) != FALSE;
    }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

private:
    HANDLE m_value = nullptr;
};

class PrivateConsole {
public:
    ~PrivateConsole()
    {
        // Close the pipes first, including the reader on which old console hosts can block.
        output.close();
        close();
    }

    void close() noexcept
    {
        input.close();
        if (m_console) {
            ClosePseudoConsole(m_console);
            m_console = nullptr;
        }
    }

    bool open() noexcept
    {
        Handle readInput;
        Handle writeOutput;
        return CreatePipe(readInput.put(), input.put(), nullptr, 0)
            && CreatePipe(output.put(), writeOutput.put(), nullptr, 0)
            && SUCCEEDED(CreatePseudoConsole({80, 25}, readInput.get(), writeOutput.get(), 0, &m_console));
    }

    HPCON get() const noexcept { return m_console; }

    Handle input;
    Handle output;

private:
    HPCON m_console = nullptr;
};

class LaunchAttributes {
public:
    ~LaunchAttributes()
    {
        if (m_initialized) {
            DeleteProcThreadAttributeList(m_list);
        }
        if (m_list) {
            HeapFree(GetProcessHeap(), 0, m_list);
        }
    }

    bool open(HPCON console, HANDLE isolatedStdio) noexcept
    {
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 2, 0, &bytes);
        if (bytes == 0) {
            return false;
        }
        m_list = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(HeapAlloc(GetProcessHeap(), 0, bytes));
        m_initialized = m_list && InitializeProcThreadAttributeList(m_list, 2, 0, &bytes);
        m_stdio = isolatedStdio;
        return m_initialized && UpdateProcThreadAttribute(m_list, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                                                          console, sizeof(console), nullptr, nullptr)
            && UpdateProcThreadAttribute(m_list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                         &m_stdio, sizeof(m_stdio), nullptr, nullptr);
    }

    LPPROC_THREAD_ATTRIBUTE_LIST get() const noexcept { return m_list; }

private:
    LPPROC_THREAD_ATTRIBUTE_LIST m_list = nullptr;
    HANDLE m_stdio = nullptr;
    bool m_initialized = false;
};

std::wstring_view childFlag(ConsoleChild child) noexcept
{
    switch (child) {
    case ConsoleChild::Initial: return initialFlag;
    case ConsoleChild::Recheck: return recheckFlag;
    case ConsoleChild::NoReady: return noReadyFlag;
    default: return abnormalFlag;
    }
}

class ChildProcess {
public:
    ~ChildProcess()
    {
        if (!m_reapAttempted) {
            reap();
        }
    }

    bool reap(DWORD budget = 3000) noexcept
    {
        m_reapAttempted = true;
        if (process && WaitForSingleObject(process.get(), 0) != WAIT_OBJECT_0) {
            TerminateProcess(process.get(), 17);
            const auto ended = WaitForSingleObject(process.get(), budget) == WAIT_OBJECT_0;
            job.close();
            return ended;
        }
        job.close();
        return true;
    }

    bool launch(HPCON console, ConsoleChild child)
    {
        std::wstring application(32768, L'\0');
        const auto characters = GetModuleFileNameW(nullptr, application.data(), static_cast<DWORD>(application.size()));
        if (characters == 0 || characters >= application.size()) {
            return false;
        }
        application.resize(characters);
        static std::atomic_uint serial = 0;
        auto ticketName = std::wstring(ticketPrefix) + std::to_wstring(GetCurrentProcessId()) + L"-"
            + std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(++serial);
        SetLastError(ERROR_SUCCESS);
        *ticket.put() = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                          0, sizeof(ChildTicket), ticketName.c_str());
        if (!ticket || GetLastError() == ERROR_ALREADY_EXISTS) {
            return false;
        }
        auto command = L"\"" + application + L"\" --gtest_filter=ProbeControl.NativeConsoleInterruption --gtest_color=no";
        command.append(ticketArgument);
        command.append(ticketName);
        command.append(childFlag(child));

        SECURITY_ATTRIBUTES inheritance{sizeof(inheritance), nullptr, TRUE};
        const auto rawStdio = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                          &inheritance, OPEN_EXISTING, 0, nullptr);
        if (rawStdio == INVALID_HANDLE_VALUE) {
            return false;
        }
        const Handle isolatedStdio(rawStdio);
        LaunchAttributes attributes;
        if (!attributes.open(console, isolatedStdio.get())) {
            return false;
        }
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof(startup);
        // CTest already owns redirected streams. Do not route child startup output to them.
        startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        startup.StartupInfo.hStdInput = isolatedStdio.get();
        startup.StartupInfo.hStdOutput = isolatedStdio.get();
        startup.StartupInfo.hStdError = isolatedStdio.get();
        startup.lpAttributeList = attributes.get();
        PROCESS_INFORMATION created{};
        constexpr DWORD flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED;
        if (!CreateProcessW(application.c_str(), command.data(), nullptr, nullptr, TRUE, flags,
                            nullptr, nullptr, &startup.StartupInfo, &created)) {
            return false;
        }
        *process.put() = created.hProcess;
        const Handle thread(created.hThread);
        if (child == ConsoleChild::LaunchFailure) {
            return false;
        }
        auto* view = MapViewOfFile(ticket.get(), FILE_MAP_WRITE, 0, 0, sizeof(ChildTicket));
        if (!view) {
            return false;
        }
        const ChildTicket authorization{ticketMark, created.dwProcessId};
        std::memcpy(view, &authorization, sizeof(authorization));
        if (!UnmapViewOfFile(view)) {
            return false;
        }
        *job.put() = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
        limits.BasicLimitInformation.ActiveProcessLimit = 1;
        return job && SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits))
            && AssignProcessToJobObject(job.get(), process.get()) && ResumeThread(thread.get()) == 1;
    }

    Handle process;
    Handle job;
    Handle ticket;

private:
    bool m_reapAttempted = false;
};

class OutputDrain {
public:
    struct End {
        bool eof = false;
        bool readFailed = false;
        bool disconnected = false;
        DWORD error = 0;
    };

    OutputDrain(Handle pipe, ConsoleOutputFault fault)
        : m_pipe(std::move(pipe)), m_fault(fault), m_worker(&OutputDrain::drain, this)
    {
    }

    ~OutputDrain()
    {
        m_stop.store(true);
        m_worker.join();
    }

    std::optional<End> result() const noexcept
    {
        return m_finished.load() ? std::optional<End>{m_result} : std::nullopt;
    }

    std::optional<End> waitUntil(std::chrono::steady_clock::time_point deadline) const noexcept
    {
        while (!m_finished.load() && std::chrono::steady_clock::now() < deadline) {
            Sleep(5);
        }
        return result();
    }

    bool failed() const noexcept
    {
        const auto end = result();
        return m_invalidOutput.load() || (end && (end->readFailed || !end->disconnected));
    }

    std::atomic_bool active = false;
    std::atomic_bool passed = false;

private:
    void drain() noexcept
    {
        m_result = readOutput();
        // Publish completion only after the sole reader is disconnected. A concurrent
        // ClosePseudoConsole can rely on either this worker or the closed read end.
        m_result.disconnected = m_pipe.close();
        m_finished.store(true);
    }

    bool peek(DWORD& available) noexcept
    {
        // Arm synthetic faults only after the isolated child is attached and ready.
        if (active.load() && m_fault != ConsoleOutputFault::None) {
            if (m_fault == ConsoleOutputFault::Peek) {
                SetLastError(ERROR_ACCESS_DENIED);
                return false;
            }
            available = 1;
            return true;
        }
        return PeekNamedPipe(m_pipe.get(), nullptr, 0, nullptr, &available, nullptr) != FALSE;
    }

    bool read(char* bytes, DWORD capacity, DWORD& count) noexcept
    {
        if (active.load() && m_fault == ConsoleOutputFault::Read) {
            SetLastError(ERROR_READ_FAULT);
            return false;
        }
        return ReadFile(m_pipe.get(), bytes, capacity, &count, nullptr) != FALSE;
    }

    static End lastReadError() noexcept
    {
        const auto error = GetLastError();
        const bool eof = error == ERROR_BROKEN_PIPE;
        return {eof, !eof, false, eof ? 0 : error};
    }

    End readOutput() noexcept
    {
        std::array<char, 4096> bytes{};
        std::array<char, maxOutput> output{};
        std::size_t retained = 0;
        while (!m_stop.load()) {
            DWORD available = 0;
            if (!peek(available)) {
                return lastReadError();
            }
            if (available == 0) {
                Sleep(5);
                continue;
            }
            DWORD count = 0;
            if (!read(bytes.data(), (std::min)(available, static_cast<DWORD>(bytes.size())), count)) {
                return lastReadError();
            }
            if (count > output.size() - retained) {
                m_invalidOutput.store(true);
                continue;
            }
            std::copy_n(bytes.data(), count, output.data() + retained);
            retained += count;
            observe(std::string_view(output.data(), retained));
        }
        return {};
    }

    void observe(std::string_view output) noexcept
    {
        const auto readiness = output.find(activeMark);
        const auto completion = output.find(passedMark);
        if (readiness != std::string_view::npos) {
            active.store(true);
            if (output.find(activeMark, readiness + 1) != std::string_view::npos) {
                m_invalidOutput.store(true);
            }
        }
        if (completion != std::string_view::npos) {
            passed.store(readiness < completion);
            if (readiness >= completion || output.find(passedMark, completion + 1) != std::string_view::npos) {
                m_invalidOutput.store(true);
            }
        }
    }

    Handle m_pipe;
    const ConsoleOutputFault m_fault;
    std::atomic_bool m_stop = false;
    std::atomic_bool m_invalidOutput = false;
    std::atomic_bool m_finished = false;
    End m_result;
    std::thread m_worker;
};

} // namespace

std::optional<ConsoleChild> consoleChildMode() noexcept
{
    const auto command = std::wstring_view(GetCommandLineW());
    for (const auto mode : {ConsoleChild::Initial, ConsoleChild::Recheck, ConsoleChild::NoReady, ConsoleChild::AbnormalExit}) {
        const auto flag = childFlag(mode);
        if (command.size() >= flag.size() && command.substr(command.size() - flag.size()) == flag) {
            return mode;
        }
    }
    return std::nullopt;
}

bool confirmPrivateConsoleChild() noexcept
{
    // A command flag alone must never authorize modifying an attached console.
    const std::wstring_view command(GetCommandLineW());
    const auto position = command.find(ticketArgument);
    if (position == std::wstring_view::npos) {
        return false;
    }
    const auto tail = command.substr(position + ticketArgument.size());
    const auto name = tail.substr(0, tail.find(L' '));
    std::array<wchar_t, 128> ticketName{};
    if (name.size() >= ticketName.size() || name.substr(0, ticketPrefix.size()) != ticketPrefix) {
        return false;
    }
    std::copy(name.begin(), name.end(), ticketName.begin());
    const Handle ticket(OpenFileMappingW(FILE_MAP_READ, FALSE, ticketName.data()));
    if (!ticket) {
        return false;
    }
    const auto* view = MapViewOfFile(ticket.get(), FILE_MAP_READ, 0, 0, sizeof(ChildTicket));
    if (!view) {
        return false;
    }
    ChildTicket authorization{};
    std::memcpy(&authorization, view, sizeof(authorization));
    const bool assigned = authorization.mark == ticketMark && authorization.processId == GetCurrentProcessId();
    const bool unmapped = UnmapViewOfFile(view) != FALSE;
    std::array<DWORD, 2> attached{};
    return assigned && unmapped && GetConsoleProcessList(attached.data(), static_cast<DWORD>(attached.size())) == 1
        && attached[0] == GetCurrentProcessId();
}

bool announceActiveConsoleQuery() noexcept
{
    DWORD written = 0;
    constexpr auto size = static_cast<DWORD>(std::string_view(activeMark).size());
    return WriteConsoleA(GetStdHandle(STD_OUTPUT_HANDLE), activeMark, size, &written, nullptr) && written == size;
}

bool announceClosedConsoleQuery() noexcept
{
    DWORD written = 0;
    constexpr auto size = static_cast<DWORD>(std::string_view(passedMark).size());
    return WriteConsoleA(GetStdHandle(STD_OUTPUT_HANDLE), passedMark, size, &written, nullptr) && written == size;
}

ConsoleChildResult runPrivateConsoleChild(ConsoleChild mode, ConsoleOutputFault fault)
{
    PrivateConsole console;
    ChildProcess child;
    ConsoleChildResult result;
    const auto deadline = std::chrono::steady_clock::now() + (mode == ConsoleChild::NoReady ? 2s : 8s);
    if (!console.open()) {
        return result;
    }
    OutputDrain drain(std::move(console.output), fault);
    result.launched = child.launch(console.get(), mode);
    while (result.launched && !drain.failed() && std::chrono::steady_clock::now() < deadline) {
        DWORD code = 0;
        if (WaitForSingleObject(child.process.get(), 0) == WAIT_OBJECT_0) {
            result.exited = GetExitCodeProcess(child.process.get(), &code) != FALSE;
            result.exitCode = code;
            break;
        }
        if (fault == ConsoleOutputFault::None && !result.active && drain.active.load()) {
            result.active = true;
            constexpr char controlC = '\x03';
            DWORD written = 0;
            result.inputSent = WriteFile(console.input.get(), &controlC, 1, &written, nullptr) && written == 1;
        }
        Sleep(10);
    }
    result.active = drain.active.load();
    const auto cleanupDeadline = std::chrono::steady_clock::now() + 3s;
    const bool reaped = child.reap();
    const auto beforeClose = drain.result();
    result.readerClosedBeforeConsole = beforeClose && beforeClose->disconnected;
    console.close();
    const auto outputEnd = drain.waitUntil(cleanupDeadline);
    if (outputEnd) {
        result.outputError = outputEnd->error;
    }
    result.passed = result.inputSent && drain.passed.load() && !drain.failed() && outputEnd && outputEnd->eof;
    result.cleaned = reaped && outputEnd && outputEnd->disconnected && std::chrono::steady_clock::now() <= cleanupDeadline;
    return result;
}

} // namespace motedeck::device::test
