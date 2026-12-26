#include "fixtures.h"

#include <cstdio>
#include <thread>

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QProcess>
#include <QString>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

#include "common/diagnostics/qt_log_bridge.h"
#include "common/diagnostics/qt_log_guard_observation.h"

namespace motedeck::diagnostics::test {
namespace {

constexpr char kBody[] = "fixture-opaque-body-9b2014";
constexpr char kFile[] = "fixture-secret-file-b7f119";
constexpr char kFunction[] = "fixture-secret-function-ed1101";
constexpr char kStdout[] = "fixture.stdout.control";
constexpr char kStderr[] = "fixture.stderr.control";
constexpr char kEntered[] = "fixture.qt.trigger";
constexpr char kReturned[] = "fixture.qt.returned";
constexpr char kDebugA[] = "fixture.ascii.debug";
constexpr char kDebugW[] = "fixture.unicode.debug";
std::atomic<unsigned> previousHits{0};

void previousHandler(QtMsgType, const QMessageLogContext&, const QString&) noexcept
{
    ++previousHits;
}

void probeHandler(QtMsgType, const QMessageLogContext&, const QString&) noexcept {}

void syntheticWarning()
{
    QMessageLogger(kFile, 31, kFunction).warning("%s", kBody);
}

#if defined(_MSC_VER) && defined(_DEBUG)
std::atomic<unsigned> crtNarrow{0};
std::atomic<unsigned> crtWide{0};
std::atomic<bool> wideControl{false};

int __cdecl countCrtReport(int kind, char*, int* result)
{
    if (kind != _CRT_ERROR || wideControl.load()) {
        return 0;
    }
    ++crtNarrow;
    OutputDebugStringA("fixture.crt.narrow");
    *result = -1;
    return 1;
}

int __cdecl countWideCrtReport(int kind, wchar_t*, int* result)
{
    if (kind != _CRT_ERROR) {
        return 0;
    }
    ++crtWide;
    OutputDebugStringW(L"fixture.crt.wide");
    *result = -1;
    return 1;
}

bool installCrtObservers()
{
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_DEBUG);
    if (_CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, countCrtReport) < 0
        || _CrtSetReportHookW2(_CRT_RPTHOOK_INSTALL, countWideCrtReport) < 0) {
        return false;
    }
    _CrtDbgReport(_CRT_ERROR, nullptr, 0, nullptr, "%s", "fixture.crt.control");
    wideControl.store(true);
    _CrtDbgReportW(_CRT_ERROR, nullptr, 0, nullptr, L"%s", L"fixture.crt.control");
    wideControl.store(false);
    return crtNarrow.load() == 1 && crtWide.load() == 1;
}

bool protectionBlocksCrt()
{
    _CrtDbgReport(_CRT_ERROR, kFile, 0, kFunction, "%s", kBody);
    _CrtDbgReportW(_CRT_ERROR, L"fixture-secret-file-b7f119", 0, L"fixture-secret-function-ed1101",
                   L"%s", L"fixture-opaque-body-9b2014");
    return crtNarrow.load() == 1 && crtWide.load() == 1;
}
#else
bool installCrtObservers() { return true; }
bool protectionBlocksCrt() { return true; }
#endif

struct Capture {
    QByteArray bytes;
    bool complete = false;
};

void capturePipe(native::Handle reader, Capture& capture)
{
    std::array<char, 1024> buffer{};
    bool overflow = false;
    for (;;) {
        DWORD received = 0;
        if (!::ReadFile(reader.get(), buffer.data(), static_cast<DWORD>(buffer.size()), &received, nullptr)) {
            capture.complete = !overflow && ::GetLastError() == ERROR_BROKEN_PIPE;
            return;
        }
        if (received == 0) {
            capture.complete = !overflow;
            return;
        }
        if (capture.bytes.size() + received <= 65536) {
            capture.bytes.append(buffer.data(), static_cast<int>(received));
        } else {
            overflow = true;
        }
    }
}

struct Pipe {
    native::Handle read;
    native::Handle write;

    bool open()
    {
        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        HANDLE in = nullptr;
        HANDLE out = nullptr;
        if (!::CreatePipe(&in, &out, &inherit, 0)) {
            return false;
        }
        read.reset(in);
        write.reset(out);
        return ::SetHandleInformation(in, HANDLE_FLAG_INHERIT, 0) != FALSE;
    }
};

struct DebugResult {
    Capture output;
    Capture errors;
    QByteArray ansi;
    QByteArray unicode;
    DWORD exitCode = STILL_ACTIVE;
    bool complete = false;
};

bool captureDebugString(HANDLE process, const OUTPUT_DEBUG_STRING_INFO& data, DebugResult& result)
{
    const auto size = static_cast<std::size_t>(data.nDebugStringLength) * (data.fUnicode ? sizeof(wchar_t) : 1);
    if (size == 0 || size > 8192) {
        return false;
    }
    QByteArray bytes(static_cast<int>(size), '\0');
    SIZE_T read = 0;
    if (!::ReadProcessMemory(process, data.lpDebugStringData, bytes.data(), size, &read) || read != size) {
        return false;
    }
    auto& stream = data.fUnicode ? result.unicode : result.ansi;
    if (stream.size() + bytes.size() > 65536) {
        return false;
    }
    stream += bytes;
    return true;
}

void debugChild(HANDLE process, DWORD pid, DebugResult& result)
{
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{3};
    bool valid = true;
    bool killed = false;
    bool breakpoint = false;
    while (std::chrono::steady_clock::now() < deadline) {
        DEBUG_EVENT report{};
        if (!::WaitForDebugEventEx(&report, 50)) {
            if (::GetLastError() != ERROR_SEM_TIMEOUT) {
                valid = false;
                break;
            }
            continue;
        }
        auto response = DBG_CONTINUE;
        if (report.dwProcessId != pid) {
            valid = false;
        }
        switch (report.dwDebugEventCode) {
        case CREATE_PROCESS_DEBUG_EVENT:
            if (report.u.CreateProcessInfo.hFile) {
                ::CloseHandle(report.u.CreateProcessInfo.hFile);
            }
            break;
        case LOAD_DLL_DEBUG_EVENT:
            if (report.u.LoadDll.hFile) {
                ::CloseHandle(report.u.LoadDll.hFile);
            }
            break;
        case OUTPUT_DEBUG_STRING_EVENT:
            valid &= captureDebugString(process, report.u.DebugString, result);
            break;
        case EXCEPTION_DEBUG_EVENT:
            if (report.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_BREAKPOINT && !breakpoint) {
                breakpoint = true;
            } else {
                response = DBG_EXCEPTION_NOT_HANDLED;
            }
            break;
        default:
            break;
        }
        const bool exited = report.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT;
        if (exited) {
            result.exitCode = report.u.ExitProcess.dwExitCode;
        }
        valid &= ::ContinueDebugEvent(report.dwProcessId, report.dwThreadId, response) != FALSE;
        if (exited) {
            result.complete = valid && breakpoint && !killed;
            return;
        }
        if (!killed && std::chrono::steady_clock::now() + std::chrono::milliseconds{50} >= deadline) {
            ::TerminateProcess(process, 89);
            killed = true;
            deadline = std::chrono::steady_clock::now() + std::chrono::seconds{1};
        }
    }
    ::TerminateProcess(process, 89);
    ::DebugActiveProcessStop(pid);
}

DebugResult runDebugged(const Sandbox& sandbox, const QString& mode, bool active)
{
    DebugResult result;
    Pipe output;
    Pipe errors;
    if (!output.open() || !errors.open()) {
        return result;
    }
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    native::Handle input{::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (!input) {
        return result;
    }
    SIZE_T bytes = 0;
    ::InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
    std::vector<std::max_align_t> storage((bytes + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!::InitializeProcThreadAttributeList(attributes, 1, 0, &bytes)) {
        return result;
    }
    const std::unique_ptr<_PROC_THREAD_ATTRIBUTE_LIST, decltype(&::DeleteProcThreadAttributeList)>
        cleanup{attributes, ::DeleteProcThreadAttributeList};
    HANDLE inheritList[]{input.get(), output.write.get(), errors.write.get()};
    if (!::UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inheritList,
                                     sizeof(inheritList), nullptr, nullptr)) {
        return result;
    }
    STARTUPINFOEXW launch{};
    launch.StartupInfo.cb = sizeof(launch);
    launch.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    launch.StartupInfo.hStdInput = input.get();
    launch.StartupInfo.hStdOutput = output.write.get();
    launch.StartupInfo.hStdError = errors.write.get();
    launch.lpAttributeList = attributes;
    PROCESS_INFORMATION child{};
    const auto exe = QCoreApplication::applicationFilePath().toStdWString();
    auto command = L"\"" + exe + L"\" --qt-fatal-fixture " + mode.toStdWString() + (active ? L" active" : L" silent");
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("MOTEDECK_FATAL_FIXTURE_ROOT"), sandbox.base());
    environment.insert(QStringLiteral("MOTEDECK_FATAL_FIXTURE_MUTEX"), sandbox.prefix());
    environment.remove(QStringLiteral("QT_FATAL_WARNINGS"));
    environment.remove(QStringLiteral("QT_FATAL_CRITICALS"));
    auto entries = environment.toStringList();
    entries.sort(Qt::CaseInsensitive);
    std::wstring block;
    for (const auto& entry : entries) {
        block.append(entry.toStdWString());
        block.push_back(L'\0');
    }
    block.push_back(L'\0');
    if (!::CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, TRUE,
                          DEBUG_ONLY_THIS_PROCESS | CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
                          block.data(), nullptr, &launch.StartupInfo, &child)) {
        return result;
    }
    native::Handle process{child.hProcess};
    native::Handle thread{child.hThread};
    output.write.reset();
    errors.write.reset();
    std::thread readOutput{capturePipe, std::move(output.read), std::ref(result.output)};
    std::thread readErrors{capturePipe, std::move(errors.read), std::ref(result.errors)};
    debugChild(process.get(), child.dwProcessId, result);
    result.complete &= ::WaitForSingleObject(process.get(), 1000) == WAIT_OBJECT_0;
    readOutput.join();
    readErrors.join();
    return result;
}

bool secretObserved(const QByteArray& bytes)
{
    for (const auto* marker : {kBody, kFile, kFunction}) {
        const QByteArray narrow{marker};
        const auto wide = QString::fromLatin1(marker).toStdWString();
        const QByteArray unicode{reinterpret_cast<const char*>(wide.data()), static_cast<int>(wide.size() * sizeof(wchar_t))};
        if (bytes.contains(narrow) || bytes.contains(unicode) || bytes.contains(narrow.toBase64()) || bytes.contains(narrow.toHex())) {
            return true;
        }
    }
    return false;
}

TEST(ProcessLogs, QtGuard)
{
    QProcess fixture;
    fixture.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--qt-guard-fixture")});
    ASSERT_TRUE(fixture.waitForFinished(6000));
    ASSERT_EQ(fixture.exitStatus(), QProcess::NormalExit);
    EXPECT_EQ(fixture.exitCode(), 0);
    EXPECT_FALSE(secretObserved(fixture.readAllStandardError()));
    EXPECT_FALSE(secretObserved(fixture.readAllStandardOutput()));
}

TEST(ProcessLogs, QtFatalPrivacy)
{
    for (const auto& mode : {QStringLiteral("fatal"), QStringLiteral("warning"), QStringLiteral("critical"),
                             QStringLiteral("control")}) {
        for (const bool active : {false, true}) {
            SCOPED_TRACE(mode.toStdString());
            SCOPED_TRACE(active);
            Sandbox sandbox;
            ASSERT_TRUE(sandbox.valid());
            const auto result = runDebugged(sandbox, mode, active);
            ASSERT_TRUE(result.complete);
            ASSERT_TRUE(result.output.complete && result.errors.complete);
            EXPECT_TRUE(result.output.bytes.contains(kStdout));
            EXPECT_TRUE(result.errors.bytes.contains(kStderr));
            EXPECT_TRUE(result.ansi.contains(kDebugA));
            const auto unicodeControl = QString::fromLatin1(kDebugW).toStdWString();
            EXPECT_TRUE(result.unicode.contains(QByteArray{reinterpret_cast<const char*>(unicodeControl.data()),
                static_cast<int>(unicodeControl.size() * sizeof(wchar_t))}));
#if defined(_MSC_VER) && defined(_DEBUG)
            EXPECT_EQ(result.ansi.count("fixture.crt.narrow"), 1);
            const auto crtControl = std::wstring_view{L"fixture.crt.wide"};
            EXPECT_EQ(result.unicode.count(QByteArray{reinterpret_cast<const char*>(crtControl.data()),
                static_cast<int>(crtControl.size() * sizeof(wchar_t))}), 1);
#endif
            ASSERT_TRUE(result.output.bytes.contains(kEntered)) << result.exitCode;
            const bool returns = mode == QStringLiteral("control");
            EXPECT_EQ(result.output.bytes.contains(kReturned), returns);
            if (returns) {
                EXPECT_EQ(result.exitCode, 0u);
            } else {
                EXPECT_TRUE(result.exitCode == 3u || result.exitCode == 0x40000015u || result.exitCode == 0xc0000409u)
                    << result.exitCode;
            }
            const auto source = sandbox.platform()->readSlot(ProcessRole::Widget, LogSlot::Current);
            ASSERT_EQ(source.stamp.status, SlotStatus::Ready);
            const auto log = QByteArray::fromStdString(source.bytes);
            EXPECT_TRUE(log.contains("\"event\":\"start\""));
            for (const auto* stream : {&result.output.bytes, &result.errors.bytes, &result.ansi, &result.unicode, &log}) {
                EXPECT_FALSE(secretObserved(*stream));
            }
        }
    }
}

} // namespace

int runGuardFixture(int argc, char** argv)
{
    const auto original = qInstallMessageHandler(previousHandler);
    if (!installCrtObservers()) {
        return 31;
    }
    QtMessageGuard guard;
    if (!guard.installed() || !protectionBlocksCrt()) {
        return 32;
    }
    {
        QCoreApplication application(argc, argv);
        Sandbox sandbox;
        if (!sandbox.valid()) {
            return 33;
        }
        ManagedLog writer{ProcessRole::Widget, sandbox.platform()};
        if (writer.start() != StartResult::Started) {
            return 34;
        }
        const auto before = silentQtMessageCount();
        syntheticWarning();
        if (silentQtMessageCount() != before + 1) {
            return 35;
        }
        QtMessageHandler stale = nullptr;
        {
            QtLogBridge bridge{writer.sink()};
            QtLogBridge duplicate{writer.sink()};
            if (!bridge.installed() || duplicate.installed()) {
                return 36;
            }
            stale = qInstallMessageHandler(probeHandler);
            qInstallMessageHandler(stale);
            syntheticWarning();
            if (silentQtMessageCount() != before + 1) {
                return 37;
            }
        }
        QtLogBridge retry{writer.sink()};
        if (retry.installed() || !stale) {
            return 38;
        }
        stale(QtWarningMsg, QMessageLogContext{kFile, 8, kFunction, nullptr}, QString::fromLatin1(kBody));
        syntheticWarning();
        if (silentQtMessageCount() != before + 2 || previousHits.load() != 0
            || writer.close() != FlushResult::Complete) {
            return 39;
        }
        const auto log = contents(sandbox.slot(ProcessRole::Widget, LogSlot::Current));
        if (log.count("\"event\":\"warning\"") != 1 || secretObserved(log)) {
            return 40;
        }
    }
    if (!guard.restore() || !guard.restore() || qInstallMessageHandler(original) != previousHandler) {
        return 41;
    }
    return 0;
}

int runFatalFixture(int argc, char** argv, std::string_view mode, bool active)
{
    ::SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (mode == "warning") {
        qputenv("QT_FATAL_WARNINGS", "1");
    } else if (mode == "critical") {
        qputenv("QT_FATAL_CRITICALS", "1");
    }
    if (!installCrtObservers()) {
        return 51;
    }
    QtMessageGuard guard;
    if (!guard.installed() || !protectionBlocksCrt()) {
        return 52;
    }
    {
        QCoreApplication application(argc, argv);
        ManagedLog writer{ProcessRole::Widget, platformForFixture(qEnvironmentVariable("MOTEDECK_FATAL_FIXTURE_ROOT"),
                                                                  qEnvironmentVariable("MOTEDECK_FATAL_FIXTURE_MUTEX"))};
        if (writer.start() != StartResult::Started
            || writer.sink().trySubmit(event(EventKind::ProcessStart)) != SubmitResult::Accepted
            || writer.flush() != FlushResult::Complete) {
            return 53;
        }
        std::unique_ptr<QtLogBridge> bridge;
        if (active) {
            bridge = std::make_unique<QtLogBridge>(writer.sink());
            if (!bridge->installed()) {
                return 54;
            }
        }
        std::puts(kStdout);
        std::fputs(kStderr, stderr);
        ::OutputDebugStringA(kDebugA);
        ::OutputDebugStringW(L"fixture.unicode.debug");
        std::puts(kEntered);
        std::fflush(stdout);
        std::fflush(stderr);
        const QMessageLogger trigger{kFile, 27, kFunction};
        if (mode == "fatal") {
            trigger.fatal("%s", kBody);
        }
        if (mode == "critical") {
            trigger.critical("%s", kBody);
        } else {
            trigger.warning("%s", kBody);
        }
        std::puts(kReturned);
        std::fflush(stdout);
        bridge.reset();
        if (writer.close() != FlushResult::Complete) {
            return 55;
        }
    }
    return guard.restore() ? 0 : 56;
}

int runEmptyBridgeFixture(int argc, char** argv)
{
    QtMessageGuard guard;
    if (!guard.installed()) {
        return 61;
    }
    {
        QCoreApplication application(argc, argv);
        ManagedLog unavailable{ProcessRole::Service, {}};
        if (unavailable.start() != StartResult::Unavailable || unavailable.flush() != FlushResult::Closed
            || unavailable.close() != FlushResult::Closed
            || unavailable.sink().trySubmit(event(EventKind::ProcessStart)) != SubmitResult::Closed) {
            return 62;
        }
        QtLogBridge bridge{unavailable.sink()};
        if (!bridge.installed()) {
            return 63;
        }
        syntheticWarning();
    }
    return guard.restore() ? 0 : 64;
}

} // namespace motedeck::diagnostics::test
