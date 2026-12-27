#include "privacy_process.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <vector>

namespace motedeck::device::test {
namespace {

using namespace std::chrono_literals;
using Deadline = std::chrono::steady_clock::time_point;

class Handle {
public:
    explicit Handle(HANDLE handle = nullptr) noexcept : m_handle(handle) {}
    ~Handle() { close(); }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    explicit operator bool() const noexcept { return m_handle && m_handle != INVALID_HANDLE_VALUE; }
    HANDLE get() const noexcept { return m_handle; }

    void reset(HANDLE next = nullptr) noexcept
    {
        close();
        m_handle = next;
    }

private:
    void close() noexcept
    {
        if (*this) {
            CloseHandle(m_handle);
        }
    }

    HANDLE m_handle;
};

enum class PipeStatus { Open, Eof, Failed };

class CapturedPipe {
public:
    bool create(SECURITY_ATTRIBUTES& attributes)
    {
        HANDLE read = nullptr;
        HANDLE write = nullptr;
        if (!CreatePipe(&read, &write, &attributes, 0)) {
            return false;
        }
        m_read.reset(read);
        m_write.reset(write);
        return SetHandleInformation(m_read.get(), HANDLE_FLAG_INHERIT, 0) != FALSE;
    }

    HANDLE writer() const noexcept { return m_write.get(); }
    void closeWriter() noexcept { m_write.reset(); }
    bool truncated() const noexcept { return m_truncated; }

    PipeStatus drain(std::string& output) noexcept
    {
        if (m_status != PipeStatus::Open) {
            return m_status;
        }
        DWORD available = 0;
        if (!PeekNamedPipe(m_read.get(), nullptr, 0, nullptr, &available, nullptr)) {
            m_status = GetLastError() == ERROR_BROKEN_PIPE ? PipeStatus::Eof : PipeStatus::Failed;
        } else if (available > 0) {
            std::array<char, 8192> buffer{};
            DWORD read = 0;
            const auto count = (std::min)(available, static_cast<DWORD>(buffer.size()));
            if (!ReadFile(m_read.get(), buffer.data(), count, &read, nullptr)) {
                m_status = GetLastError() == ERROR_BROKEN_PIPE ? PipeStatus::Eof : PipeStatus::Failed;
            } else if (read == 0) {
                m_status = PipeStatus::Failed;
            } else {
                const auto retained = (std::min)(static_cast<std::size_t>(read), captureLimit - output.size());
                output.append(buffer.data(), retained);
                // Overflow fails capture but the pipe stays readable for cleanup.
                m_truncated = m_truncated || retained != read;
            }
        }
        return m_status;
    }

private:
    Handle m_read;
    Handle m_write;
    PipeStatus m_status = PipeStatus::Open;
    bool m_truncated = false;
};

class Attributes {
public:
    ~Attributes()
    {
        if (m_list) {
            DeleteProcThreadAttributeList(m_list);
        }
    }

    bool initialize(std::array<HANDLE, 3>& handles)
    {
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || size == 0) {
            return false;
        }
        m_buffer.resize(size);
        auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(m_buffer.data());
        if (!InitializeProcThreadAttributeList(list, 1, 0, &size)) {
            return false;
        }
        m_list = list;
        return UpdateProcThreadAttribute(m_list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                         handles.data(), sizeof(handles), nullptr, nullptr) != FALSE;
    }

    LPPROC_THREAD_ATTRIBUTE_LIST get() const noexcept { return m_list; }

private:
    std::vector<std::byte> m_buffer;
    LPPROC_THREAD_ATTRIBUTE_LIST m_list = nullptr;
};

std::wstring environmentValue(const wchar_t* name)
{
    const auto size = GetEnvironmentVariableW(name, nullptr, 0);
    if (size == 0) {
        return {};
    }
    std::wstring value(size, L'\0');
    const auto count = GetEnvironmentVariableW(name, value.data(), size);
    if (count == 0 || count >= size) {
        return {};
    }
    value.resize(count);
    return value;
}

std::wstring childEnvironment(const std::filesystem::path& directory, PrivacyChild scenario)
{
    // Explicit variables also exclude inherited GoogleTest flags.
    std::wstring environment;
    const auto mode = scenario == PrivacyChild::Failure ? L"=1" : L"=2";
    for (const auto& line : {std::wstring(childMarker) + mode, L"Path=" + environmentValue(L"Path"),
                            L"SystemRoot=" + environmentValue(L"SystemRoot"),
                            L"TEMP=" + directory.native(), L"TMP=" + directory.native()}) {
        environment += line;
        environment.push_back(L'\0');
    }
    environment.push_back(L'\0');
    return environment;
}

class DebugLoop {
public:
    DebugLoop(HANDLE process, DWORD pid, ProcessCapture& result, PrivacyChild scenario)
        : m_process(process), m_pid(pid), m_result(result), m_scenario(scenario)
    {
    }

    void step(DWORD delay) noexcept
    {
        DEBUG_EVENT event{};
        if (!WaitForDebugEventEx(&event, delay)) {
            m_failed = m_failed || GetLastError() != ERROR_SEM_TIMEOUT;
            return;
        }
        if (event.dwProcessId != m_pid) {
            m_failed = true;
            return;
        }
        const auto status = handle(event);
        if (!ContinueDebugEvent(event.dwProcessId, event.dwThreadId, status)) {
            m_failed = true;
            return;
        }
        m_exited = event.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT;
    }

    bool failed() const noexcept { return m_failed; }
    bool exited() const noexcept { return m_exited; }

private:
    DWORD handle(const DEBUG_EVENT& event) noexcept
    {
        switch (event.dwDebugEventCode) {
        case CREATE_PROCESS_DEBUG_EVENT: {
            const Handle image(event.u.CreateProcessInfo.hFile);
            break;
        }
        case LOAD_DLL_DEBUG_EVENT: {
            const Handle image(event.u.LoadDll.hFile);
            break;
        }
        case EXIT_PROCESS_DEBUG_EVENT:
            m_result.exitCode = event.u.ExitProcess.dwExitCode;
            break;
        case OUTPUT_DEBUG_STRING_EVENT:
            m_failed = !readString(event.u.DebugString) || m_failed;
            break;
        case EXCEPTION_DEBUG_EVENT:
            return handleException(event.u.Exception);
        case CREATE_THREAD_DEBUG_EVENT:
        case EXIT_THREAD_DEBUG_EVENT:
        case UNLOAD_DLL_DEBUG_EVENT:
            break;
        default:
            m_failed = true;
            break;
        }
        return DBG_CONTINUE;
    }

    DWORD handleException(const EXCEPTION_DEBUG_INFO& info) noexcept
    {
        constexpr DWORD msvcCppException = 0xE06D7363;
        const auto code = info.ExceptionRecord.ExceptionCode;
        if (info.dwFirstChance == 1) {
            if (!m_initialBreakpoint && code == EXCEPTION_BREAKPOINT) {
                m_initialBreakpoint = true;
                return DBG_CONTINUE;
            }
            if (m_scenario == PrivacyChild::Failure && code == msvcCppException) {
                ++m_result.firstChanceCppExceptions;
                if (m_result.firstChanceCppExceptions == 1) {
                    return DBG_EXCEPTION_NOT_HANDLED;
                }
            }
        }
        m_failed = true;
        return DBG_EXCEPTION_NOT_HANDLED;
    }

    bool readString(const OUTPUT_DEBUG_STRING_INFO& info) noexcept
    {
        // Each event owns its string until ContinueDebugEvent. Retain raw encoding.
        std::array<char, 65536> bytes{};
        const auto size = static_cast<SIZE_T>(info.nDebugStringLength);
        if (size == 0 || !info.lpDebugStringData) {
            return false;
        }
        SIZE_T actual = 0;
        if (!ReadProcessMemory(m_process, info.lpDebugStringData, bytes.data(), size, &actual)
            || actual != size || bytes[size - 1] != '\0') {
            return false;
        }
        const bool wide = info.fUnicode != 0;
        if (wide && (size < 2 || size % 2 != 0 || bytes[size - 2] != '\0')) {
            return false;
        }
        auto& channel = wide ? m_result.debugWide : m_result.debugAnsi;
        if (size > captureLimit - channel.size()) {
            return false;
        }
        channel.append(bytes.data(), size);
        return true;
    }

    HANDLE m_process;
    DWORD m_pid;
    ProcessCapture& m_result;
    const PrivacyChild m_scenario;
    bool m_failed = false;
    bool m_initialBreakpoint = false;
    bool m_exited = false;
};

bool waitForExit(DebugLoop& debug, HANDLE process, CapturedPipe& output, CapturedPipe& error,
                 ProcessCapture& capture, Deadline deadline, bool cleaning) noexcept
{
    while (std::chrono::steady_clock::now() < deadline) {
        // Service the two pipes independently while handing off each debug event.
        const auto outputStatus = output.drain(capture.output);
        const auto errorStatus = error.drain(capture.error);
        capture.outputTruncated = output.truncated();
        capture.errorTruncated = error.truncated();
        if (!cleaning && (debug.failed() || outputStatus == PipeStatus::Failed || errorStatus == PipeStatus::Failed
                         || capture.outputTruncated || capture.errorTruncated)) {
            return false;
        }
        if (debug.exited() && outputStatus == PipeStatus::Eof && errorStatus == PipeStatus::Eof
            && WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
            return true;
        }
        if (!debug.exited()) {
            debug.step(5);
        } else {
            Sleep(1);
        }
    }
    return false;
}

} // namespace

PrivacyChild privacyChildScenario() noexcept
{
    wchar_t mode[2]{};
    if (GetEnvironmentVariableW(childMarker, mode, 2) != 1) {
        return PrivacyChild::None;
    }
    switch (mode[0]) {
    case L'1': return PrivacyChild::Failure;
    case L'2': return PrivacyChild::OversizedOutput;
    default: return PrivacyChild::None;
    }
}

ProcessCapture capturePrivacyChild(const std::filesystem::path& directory, PrivacyChild scenario)
{
    ProcessCapture capture;
    capture.output.reserve(captureLimit);
    capture.error.reserve(captureLimit);
    capture.debugAnsi.reserve(captureLimit);
    capture.debugWide.reserve(captureLimit);

    CapturedPipe output;
    CapturedPipe error;
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    const Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   &inherit, OPEN_EXISTING, 0, nullptr));
    const Handle job(CreateJobObjectW(nullptr, nullptr));
    if (!input || !job || !output.create(inherit) || !error.create(inherit)) {
        return capture;
    }

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
    limits.BasicLimitInformation.ActiveProcessLimit = 1;
    if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        return capture;
    }

    std::array<HANDLE, 3> handles{input.get(), output.writer(), error.writer()};
    Attributes attributes;
    if (!attributes.initialize(handles)) {
        return capture;
    }

    std::wstring executable(32768, L'\0');
    const auto count = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (count == 0 || count >= executable.size()) {
        return capture;
    }
    executable.resize(count);
    auto command = L"\"" + executable + L"\" --gtest_filter=OutputPrivacy.SyntheticFailure --gtest_color=no"
        L" --gtest_break_on_failure=0 --gtest_throw_on_failure=0 --gtest_output=xml:report.xml";
    auto environment = childEnvironment(directory, scenario);
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = input.get();
    startup.StartupInfo.hStdOutput = output.writer();
    startup.StartupInfo.hStdError = error.writer();
    startup.lpAttributeList = attributes.get();

    capture.step = CaptureStep::Create;
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    PROCESS_INFORMATION child{};
    constexpr auto flags = DEBUG_ONLY_THIS_PROCESS | CREATE_SUSPENDED | CREATE_NO_WINDOW
        | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT;
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE, flags,
                        environment.data(), directory.c_str(), &startup.StartupInfo, &child)) {
        return capture;
    }

    const Handle process(child.hProcess);
    const Handle thread(child.hThread);
    output.closeWriter();
    error.closeWriter();
    DebugLoop debug(process.get(), child.dwProcessId, capture, scenario);
    capture.step = CaptureStep::Run;
    const bool assigned = AssignProcessToJobObject(job.get(), process.get()) != FALSE;
    if (assigned && ResumeThread(thread.get()) == 1
        && waitForExit(debug, process.get(), output, error, capture, deadline, false)) {
        capture.cleanupConfirmed = !debug.failed();
        capture.step = capture.cleanupConfirmed ? CaptureStep::Complete : CaptureStep::Drain;
    } else {
        capture.step = CaptureStep::Drain;
        const auto cleanupDeadline = std::chrono::steady_clock::now() + 5s;
        if (WaitForSingleObject(process.get(), 0) != WAIT_OBJECT_0) {
            if (!assigned || !TerminateJobObject(job.get(), 17)) {
                TerminateProcess(process.get(), 17);
            }
        }
        capture.cleanupConfirmed = waitForExit(debug, process.get(), output, error, capture, cleanupDeadline, true);
    }
    return capture;
}

} // namespace motedeck::device::test
