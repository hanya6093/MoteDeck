#include "process/launch.h"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <limits>
#include <new>
#include <thread>
#include <vector>

#include <optional>

#include "ipc/windows_pipe_factory.h"
#include "diagnostics/fixtures.h"

namespace motedeck::process::test {
namespace {

constexpr DWORD kStreamLimit = 64 * 1024;
constexpr auto kRecoveryTime = std::chrono::seconds{10};

DWORD remaining(Clock::time_point deadline) noexcept
{
    const auto left = std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()).count();
    return static_cast<DWORD>(std::clamp(left, 0ll, static_cast<long long>(INFINITE - 1)));
}

bool waitUntil(HANDLE handle, Clock::time_point deadline) noexcept
{
    return ::WaitForSingleObject(handle, remaining(deadline)) == WAIT_OBJECT_0;
}

std::filesystem::path imagePath(ProcessRole role, Image image)
{
    std::array<wchar_t, 32768> parent{};
    const DWORD length = ::GetModuleFileNameW(nullptr, parent.data(), static_cast<DWORD>(parent.size()));
    if (!length || length >= parent.size() || processRoleName(role).empty()) {
        return {};
    }
    std::string name = "MoteDeck";
    name += processRoleName(role);
    name += ".exe";
    const auto base = std::filesystem::path(parent.data()).parent_path();
    return base / (image == Image::Guard ? L"process-guard" : L"process") / name;
}

Handle duplicateForChild(HANDLE source, DWORD access) noexcept
{
    HANDLE copy = nullptr;
    if (!::DuplicateHandle(::GetCurrentProcess(), source, ::GetCurrentProcess(), &copy, access, TRUE, 0)) {
        return {};
    }
    return Handle{copy};
}

Handle createJob() noexcept
{
    Handle job{::CreateJobObjectW(nullptr, nullptr)};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION settings{};
    settings.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !::SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &settings, sizeof(settings))) {
        return {};
    }
    return job;
}

bool waitForEmptyJob(HANDLE job, Clock::time_point deadline) noexcept
{
    for (;;) {
        JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting{};
        if (!::QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &accounting, sizeof(accounting), nullptr)) {
            return false;
        }
        if (accounting.ActiveProcesses == 0) {
            return true;
        }
        const auto now = Clock::now();
        if (now >= deadline) {
            return false;
        }
        std::this_thread::sleep_until(std::min(deadline, now + std::chrono::milliseconds{1}));
    }
}

void readExit(HANDLE process, const FixtureResult& evidence, ChildRun& observed) noexcept
{
    if (::GetExitCodeProcess(process, &observed.exitCode) && observed.exitCode != STILL_ACTIVE) {
        observed.evidence = evidence;
    }
}

class AttributeList {
public:
    ~AttributeList()
    {
        if (list_) {
            ::DeleteProcThreadAttributeList(list_);
        }
    }

    template<typename Handles>
    bool setHandles(Handles& handles)
    {
        if (std::any_of(handles.begin(), handles.end(), invalidHandle)) {
            return false;
        }
        SIZE_T size = 0;
        ::InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        if (!size) {
            return false;
        }
        bytes_.resize(size);
        const auto list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes_.data());
        if (!::InitializeProcThreadAttributeList(list, 1, 0, &size)) {
            return false;
        }
        list_ = list;
        return ::UpdateProcThreadAttribute(list_, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                           handles.data(), handles.size() * sizeof(HANDLE), nullptr, nullptr) != FALSE;
    }

    LPPROC_THREAD_ATTRIBUTE_LIST get() const noexcept { return list_; }

private:
    static bool invalidHandle(HANDLE handle) noexcept { return !handle || handle == INVALID_HANDLE_VALUE; }

    std::vector<unsigned char> bytes_;
    LPPROC_THREAD_ATTRIBUTE_LIST list_ = nullptr;
};

class CapturedStream {
public:
    ~CapturedStream()
    {
        abandon();
    }

    bool open() noexcept
    {
        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        HANDLE read = nullptr;
        HANDLE write = nullptr;
        if (!::CreatePipe(&read, &write, &inherit, 0)) {
            return false;
        }
        reader_.reset(read);
        writer_.reset(write);
        return ::SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0) != FALSE;
    }

    HANDLE writer() const noexcept { return writer_.get(); }
    void closeWriter() noexcept { writer_.reset(); }

    bool start() noexcept
    {
        try {
            readerThread_ = std::thread(&CapturedStream::read, this);
            return true;
        } catch (...) {
            return false;
        }
    }

    bool finish(Clock::time_point deadline) noexcept
    {
        if (!readerThread_.joinable() || !waitUntil(readerThread_.native_handle(), deadline)) {
            return false;
        }
        readerThread_.join();
        return eof_ && !overflow_;
    }

    StreamEvidence inspect(ProcessRole role, Stream stream) const
    {
        const auto expected = streamMarker(role, stream, WritePath::System) + streamMarker(role, stream, WritePath::Crt);
        const std::string_view actual(buffer_.data(), used_);
        return {used_, eof_, overflow_, eof_ && !overflow_ && actual == expected, containsMarker(actual)};
    }

private:
    void read() noexcept
    {
        std::array<char, 4096> chunk{};
        while (!abandoned_.load(std::memory_order_relaxed)) {
            DWORD size = 0;
            if (!::ReadFile(reader_.get(), chunk.data(), static_cast<DWORD>(chunk.size()), &size, nullptr)) {
                eof_ = ::GetLastError() == ERROR_BROKEN_PIPE;
                return;
            }
            if (!size) {
                eof_ = true;
                return;
            }
            const auto copied = std::min<std::size_t>(size, buffer_.size() - used_);
            std::copy_n(chunk.begin(), copied, buffer_.begin() + used_);
            used_ += copied;
            overflow_ |= copied < size;
        }
    }

    void abandon() noexcept
    {
        if (!readerThread_.joinable()) {
            return;
        }
        abandoned_.store(true, std::memory_order_relaxed);
        while (::WaitForSingleObject(readerThread_.native_handle(), 0) != WAIT_OBJECT_0) {
            ::CancelSynchronousIo(readerThread_.native_handle());
            ::WaitForSingleObject(readerThread_.native_handle(), 1);
        }
        readerThread_.join();
    }

    Handle reader_;
    Handle writer_;
    std::thread readerThread_;
    std::atomic<bool> abandoned_{false};
    std::array<char, kStreamLimit> buffer_{};
    std::size_t used_ = 0;
    bool eof_ = false;
    bool overflow_ = false;
};

class ChildEnvironment {
public:
    ChildEnvironment() : strings_(::GetEnvironmentStringsW()) {}
    ~ChildEnvironment()
    {
        if (strings_) {
            ::FreeEnvironmentStringsW(strings_);
        }
    }

    bool prepare(ProcessRole role)
    {
        if (!strings_) {
            return false;
        }
        constexpr std::array<std::wstring_view, 7> controlled{
            L"QT_QPA_PLATFORM", L"QT_QPA_PLATFORM_PLUGIN_PATH", L"QT_FATAL_WARNINGS", L"QT_FATAL_CRITICALS",
            L"QT_DEBUG_PLUGINS", L"QT_PLUGIN_PATH", L"QT_LOGGING_RULES"
        };
        std::vector<std::wstring_view> variables;
        for (const wchar_t* value = strings_; *value;) {
            const std::wstring_view entry(value);
            const auto name = entry.substr(0, entry.find(L'=', 1));
            if (std::none_of(controlled.begin(), controlled.end(), NameMatches{name})) {
                variables.push_back(entry);
            }
            value += entry.size() + 1;
        }
        if (role == ProcessRole::Widget) {
            variables.emplace_back(L"QT_QPA_PLATFORM=offscreen");
            variables.emplace_back(L"QT_QPA_PLATFORM_PLUGIN_PATH=" MOTEDECK_TEST_QT_PREFIX L"/plugins/platforms");
        }
        std::sort(variables.begin(), variables.end(), compareNames);
        for (const auto variable : variables) {
            block_.append(variable);
            block_.push_back(L'\0');
        }
        block_.push_back(L'\0');
        return true;
    }

    wchar_t* get() noexcept { return block_.data(); }

private:
    struct NameMatches {
        std::wstring_view name;
        bool operator()(std::wstring_view other) const noexcept
        {
            return ::CompareStringOrdinal(name.data(), static_cast<int>(name.size()), other.data(),
                                          static_cast<int>(other.size()), TRUE) == CSTR_EQUAL;
        }
    };

    static bool compareNames(std::wstring_view left, std::wstring_view right) noexcept
    {
        return ::CompareStringOrdinal(left.data(), static_cast<int>(left.size()), right.data(),
                                      static_cast<int>(right.size()), TRUE) == CSTR_LESS_THAN;
    }

    wchar_t* strings_;
    std::wstring block_;
};

template<std::size_t Size>
bool copyField(std::array<wchar_t, Size>& output, const QString& input)
{
    const auto text = input.toStdWString();
    if (text.empty() || text.size() >= output.size()) {
        return false;
    }
    std::copy(text.begin(), text.end(), output.begin());
    return true;
}

} // namespace

ChildRun runChild(ProcessRole role, Image image, const diagnostics::test::Sandbox& sandbox,
                  Clock::time_point deadline, ExitScenario exitScenario, InvalidDescription invalid,
                  TranslationScenario translationScenario)
{
    ChildRun observed;
    const auto executable = imagePath(role, image);
    if (executable.empty() || !std::filesystem::is_regular_file(executable)) {
        observed.status = LaunchStatus::InvalidPath;
        return observed;
    }

    CapturedStream output;
    CapturedStream errors;
    auto job = createJob();
    Handle stop{::CreateEventW(nullptr, TRUE, TRUE, nullptr)};
    Handle root{::CreateFileW(sandbox.base().toStdWString().c_str(), FILE_READ_ATTRIBUTES,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    Handle descriptionMapping{::CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                                    0, sizeof(LaunchDescription), nullptr)};
    Handle resultMapping{::CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                               0, sizeof(FixtureResult), nullptr)};
    MappedView<LaunchDescription> description;
    MappedView<FixtureResult> result;
    ChildEnvironment environment;
    observed.status = LaunchStatus::SetupFailed;
    if (!job || !stop || !root || !descriptionMapping || !resultMapping || !sandbox.valid() || !output.open() || !errors.open()
        || !description.open(descriptionMapping.get(), FILE_MAP_WRITE) || !result.open(resultMapping.get(), FILE_MAP_READ)
        || !environment.prepare(role)) {
        return observed;
    }

    auto childDescription = duplicateForChild(descriptionMapping.get(), FILE_MAP_READ);
    auto childResult = duplicateForChild(resultMapping.get(), FILE_MAP_WRITE);
    auto childRoot = duplicateForChild(root.get(), FILE_READ_ATTRIBUTES);
    Handle semaphore;
    if (invalid == InvalidDescription::StopIsSemaphore) {
        semaphore.reset(::CreateSemaphoreW(nullptr, 1, 1, nullptr));
        if (!semaphore) {
            return observed;
        }
    }
    const auto childSignal = semaphore ? semaphore.get() : stop.get();
    auto childStop = duplicateForChild(childSignal, SYNCHRONIZE | EVENT_MODIFY_STATE);
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    Handle input{::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    auto& fields = *new (&description.get()) LaunchDescription{
        kVersion, sizeof(LaunchDescription), sizeof(FixtureResult), role, image, exitScenario, translationScenario,
        reinterpret_cast<std::uintptr_t>(childResult.get()), reinterpret_cast<std::uintptr_t>(childStop.get()),
        reinterpret_cast<std::uintptr_t>(childRoot.get()), {}, {}
    };
    std::optional<diagnostics::test::Sandbox> foreignRoot;
    if (invalid == InvalidDescription::ForeignRoot) {
        foreignRoot.emplace();
        if (!foreignRoot->valid()) {
            return observed;
        }
    }
    const auto testRoot = foreignRoot ? foreignRoot->base() : sandbox.base();
    const auto prefix = invalid == InvalidDescription::InvalidPrefix ? QStringLiteral("Local\\MoteDeck") : sandbox.prefix();
    if (!copyField(fields.root, testRoot) || !copyField(fields.prefix, prefix)) {
        return observed;
    }
    description.reset();
    std::array handles{childDescription.get(), childResult.get(), childStop.get(), childRoot.get(),
                       input.get(), output.writer(), errors.writer()};
    AttributeList attributes;
    if (!attributes.setHandles(handles)) {
        return observed;
    }

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.StartupInfo.wShowWindow = SW_HIDE;
    startup.StartupInfo.hStdInput = input.get();
    startup.StartupInfo.hStdOutput = output.writer();
    startup.StartupInfo.hStdError = errors.writer();
    startup.lpAttributeList = attributes.get();
    std::wstring command = L"\"" + executable.native() + L"\" "
        + std::to_wstring(reinterpret_cast<std::uintptr_t>(childDescription.get()));
    PROCESS_INFORMATION created{};
    const auto flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW;
    const bool spawned = ::CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE, flags,
                                          environment.get(), executable.parent_path().c_str(), &startup.StartupInfo, &created);
    output.closeWriter();
    errors.closeWriter();
    input.reset();
    childDescription.reset();
    childResult.reset();
    childStop.reset();
    childRoot.reset();
    if (!spawned) {
        observed.status = LaunchStatus::SpawnFailed;
        return observed;
    }

    Handle process{created.hProcess};
    Handle thread{created.hThread};
    if (!::AssignProcessToJobObject(job.get(), process.get())) {
        ::TerminateProcess(process.get(), EXIT_FAILURE);
        waitUntil(process.get(), Clock::now() + kRecoveryTime);
        observed.status = LaunchStatus::JobFailed;
        return observed;
    }

    const auto recoveryDeadline = deadline + kRecoveryTime;
    if (!output.start() || !errors.start() || ::ResumeThread(thread.get()) == static_cast<DWORD>(-1)) {
        observed.status = LaunchStatus::CaptureFailed;
        ::TerminateJobObject(job.get(), EXIT_FAILURE);
        waitUntil(process.get(), recoveryDeadline);
    } else if (!waitUntil(process.get(), deadline)) {
        observed.status = LaunchStatus::TimedOut;
        ::SetEvent(stop.get());
        if (!waitUntil(process.get(), std::min(recoveryDeadline, Clock::now() + std::chrono::seconds{2}))) {
            ::TerminateJobObject(job.get(), EXIT_FAILURE);
            waitUntil(process.get(), recoveryDeadline);
        }
    } else {
        observed.status = LaunchStatus::Exited;
    }

    thread.reset();
    if (waitUntil(process.get(), Clock::now())) {
        readExit(process.get(), result.get(), observed);
        // Job accounting may still include the exited child while its process object has references.
        process.reset();
    }
    const auto jobDeadline = observed.status == LaunchStatus::Exited ? deadline : Clock::now();
    observed.jobEmpty = waitForEmptyJob(job.get(), jobDeadline);
    if (!observed.jobEmpty) {
        job.reset();
        if (process) {
            waitUntil(process.get(), recoveryDeadline);
        }
    }
    const bool outputComplete = output.finish(recoveryDeadline);
    const bool errorComplete = errors.finish(recoveryDeadline);
    if (!outputComplete || !errorComplete) {
        observed.status = LaunchStatus::CaptureFailed;
    } else {
        observed.streams[0] = output.inspect(role, Stream::Output);
        observed.streams[1] = errors.inspect(role, Stream::Error);
    }
    if (process) {
        readExit(process.get(), result.get(), observed);
    }
    return observed;
}

namespace {

HANDLE asHandle(std::uint64_t value) noexcept
{
    return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
}

std::uint64_t asValue(HANDLE handle) noexcept
{
    return reinterpret_cast<std::uintptr_t>(handle);
}

bool needsGate(ProcessRole role, ChannelScenario scenario, ChannelGate gate) noexcept
{
    if (stopOpenProbe(scenario)) {
        return role == ProcessRole::Watchdog && stopProbeHasHealth(scenario)
            && (gate == ChannelGate::ServiceStop || needsGate(ProcessRole::Service, ChannelScenario::Normal, gate));
    }
    switch (role) {
    case ProcessRole::Widget:
        return gate == ChannelGate::Query || gate == ChannelGate::QueryDone
            || (scenario != ChannelScenario::Absent && (gate == ChannelGate::Pulse || gate == ChannelGate::PulseDone));
    case ProcessRole::Service:
        return gate == ChannelGate::ServiceReady || gate == ChannelGate::Pulse || gate == ChannelGate::PulseDone
            || (scenario == ChannelScenario::Business && (gate == ChannelGate::StateChange || gate == ChannelGate::StateChanged));
    case ProcessRole::Watchdog:
        return gate == ChannelGate::WatchdogReady || (scenario != ChannelScenario::Absent
            && (gate == ChannelGate::ServiceStop || gate == ChannelGate::ServiceExited
                || needsGate(ProcessRole::Service, scenario, gate)));
    default:
        return false;
    }
}

bool reusableName(const std::wstring& prefix, ProcessRole role, ipc::Channel channel)
{
    auto endpoint = ipc::test::makeWindowsIntegrationEndpoint(prefix, role, channel, ipc::EndpointSide::Creator);
    if (!endpoint) {
        return false;
    }
    const auto opened = endpoint->transport->open({1, 1});
    return endpoint->transport->cancelAndDrain() == ERROR_SUCCESS
        && (opened.status == ipc::IoStatus::Pending || opened.status == ipc::IoStatus::Complete);
}

} // namespace

struct ChannelChild::State {
    CapturedStream output;
    CapturedStream errors;
    Handle process;
};

ChannelChild::ChannelChild() : state_(std::make_unique<State>()) {}
ChannelChild::~ChannelChild() = default;

HANDLE ChannelChild::process() const noexcept
{
    return state_->process.get();
}

void ChannelChild::releaseProcess() noexcept
{
    state_->process.reset();
}

bool ChannelChild::start(LaunchDescription fields, HANDLE result, HANDLE stop, HANDLE job)
{
    const auto executable = imagePath(fields.role, Image::Regular);
    // The Watchdog itself is in process/. Its child is a sibling, not process/process/.
    const auto sibling = executable.parent_path().parent_path() / executable.filename();
    const auto& image = job ? executable : sibling;
    if (image.empty() || !std::filesystem::is_regular_file(image)
        || !state_->output.open() || !state_->errors.open()) {
        return false;
    }
    Handle root{::CreateFileW(fields.root.data(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr)};
    Handle mapping{::CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(fields), nullptr)};
    MappedView<LaunchDescription> description;
    ChildEnvironment environment;
    if (!root || !mapping || !description.open(mapping.get(), FILE_MAP_WRITE) || !environment.prepare(fields.role)) {
        return false;
    }
    auto childDescription = duplicateForChild(mapping.get(), FILE_MAP_READ);
    auto childResult = duplicateForChild(result, FILE_MAP_WRITE);
    auto childRoot = duplicateForChild(root.get(), FILE_READ_ATTRIBUTES);
    auto childStop = duplicateForChild(stop, SYNCHRONIZE | EVENT_MODIFY_STATE);
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    Handle input{::CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    std::vector handles{childDescription.get(), childResult.get(), childRoot.get(), childStop.get(), input.get(),
                        state_->output.writer(), state_->errors.writer()};
    std::vector<Handle> extras;
    fields.resultMapping = asValue(childResult.get());
    fields.sandboxRoot = asValue(childRoot.get());
    fields.stopEvent = asValue(childStop.get());
    for (std::size_t index = 0; index < fields.channel.gates.size(); ++index) {
        auto& gate = fields.channel.gates[index];
        if (needsGate(fields.role, fields.channel.scenario, static_cast<ChannelGate>(index))) {
            extras.push_back(duplicateForChild(asHandle(gate), SYNCHRONIZE | EVENT_MODIFY_STATE));
            handles.push_back(extras.back().get());
            gate = asValue(extras.back().get());
        } else {
            gate = 0;
        }
    }
    if (fields.channel.serviceResult) {
        extras.push_back(duplicateForChild(asHandle(fields.channel.serviceResult), FILE_MAP_WRITE));
        handles.push_back(extras.back().get());
        fields.channel.serviceResult = asValue(extras.back().get());
    }
    if (fields.channel.watchdogPeer) {
        extras.push_back(duplicateForChild(asHandle(fields.channel.watchdogPeer), PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE));
        handles.push_back(extras.back().get());
        fields.channel.watchdogPeer = asValue(extras.back().get());
    }
    description.get() = fields;
    description.reset();
    AttributeList attributes;
    if (!attributes.setHandles(handles)) {
        return false;
    }
    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.StartupInfo.wShowWindow = SW_HIDE;
    startup.StartupInfo.hStdInput = input.get();
    startup.StartupInfo.hStdOutput = state_->output.writer();
    startup.StartupInfo.hStdError = state_->errors.writer();
    startup.lpAttributeList = attributes.get();
    std::wstring command = L"\"" + image.native() + L"\" " + std::to_wstring(asValue(childDescription.get()));
    PROCESS_INFORMATION created{};
    const auto flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW;
    const auto spawned = ::CreateProcessW(image.c_str(), command.data(), nullptr, nullptr, TRUE, flags,
                                          environment.get(), image.parent_path().c_str(), &startup.StartupInfo, &created);
    state_->output.closeWriter();
    state_->errors.closeWriter();
    if (!spawned) {
        return false;
    }
    state_->process.reset(created.hProcess);
    Handle thread{created.hThread};
    if ((job && !::AssignProcessToJobObject(job, process())) || !state_->output.start() || !state_->errors.start()
        || ::ResumeThread(thread.get()) == static_cast<DWORD>(-1)) {
        ::TerminateProcess(process(), EXIT_FAILURE);
        return false;
    }
    return true;
}

bool ChannelChild::finish(ProcessRole role, Clock::time_point deadline, std::array<StreamEvidence, 2>& streams) noexcept
{
    if (!process() || !waitUntil(process(), deadline)
        || !state_->output.finish(deadline) || !state_->errors.finish(deadline)) {
        return false;
    }
    try {
        streams = {state_->output.inspect(role, Stream::Output), state_->errors.inspect(role, Stream::Error)};
        return true;
    } catch (...) {
        return false;
    }
}

ChannelRun runChannels(ChannelScenario scenario, const diagnostics::test::Sandbox& sandbox, Clock::time_point deadline)
{
    ChannelRun run;
    if (Clock::now() >= deadline) {
        return run;
    }
    const auto prefix = ipc::test::randomTestPipeNamespace();
    auto job = createJob();
    if (!job || !prefix || !sandbox.valid()) {
        return run;
    }
    LaunchDescription fields{kVersion, sizeof(LaunchDescription), sizeof(FixtureResult), ProcessRole::Watchdog,
                             Image::Regular, ExitScenario::Idle, TranslationScenario::Normal, 0, 0, 0, {}, {}, {}};
    fields.channel.scenario = scenario;
    if (!copyField(fields.root, sandbox.base()) || !copyField(fields.prefix, sandbox.prefix())
        || !copyField(fields.channel.pipePrefix, QString::fromStdWString(*prefix))) {
        return run;
    }
    std::array<Handle, 3> mappings;
    for (auto& mapping : mappings) {
        mapping.reset(::CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(FixtureResult), nullptr));
        if (!mapping) {
            return run;
        }
    }
    std::array<Handle, static_cast<std::size_t>(ChannelGate::Count)> gates;
    for (std::size_t index = 0; index < gates.size(); ++index) {
        gates[index].reset(::CreateEventW(nullptr, TRUE, index == static_cast<std::size_t>(ChannelGate::ServiceStop), nullptr));
        if (!gates[index]) {
            return run;
        }
        fields.channel.gates[index] = asValue(gates[index].get());
    }
    Handle watchdogStop{::CreateEventW(nullptr, TRUE, TRUE, nullptr)};
    Handle widgetStop{::CreateEventW(nullptr, TRUE, TRUE, nullptr)};
    ChannelChild watchdog;
    ChannelChild widget;
    const bool probe = stopOpenProbe(scenario);
    const bool hasService = probe ? stopProbeHasHealth(scenario) : scenario != ChannelScenario::Absent;
    fields.channel.serviceResult = hasService ? asValue(mappings[1].get()) : 0;
    const auto gate = [&gates](ChannelGate slot) { return gates[static_cast<std::size_t>(slot)].get(); };
    const auto rounds = scenario == ChannelScenario::Business ? 3u : 1u;
    bool success = watchdogStop && widgetStop && watchdog.start(fields, mappings[2].get(), watchdogStop.get(), job.get());
    if (success && probe) {
        run.checkpoint = 1;
        success = waitUntil(watchdog.process(), deadline);
    }
    if (success && !probe) {
        run.checkpoint = 1;
        success = waitUntil(gate(ChannelGate::WatchdogReady), deadline)
            && (!hasService || waitUntil(gate(ChannelGate::ServiceReady), deadline));
    }
    if (success && !probe) {
        run.checkpoint = 2;
        fields.role = ProcessRole::Widget;
        fields.channel.serviceResult = 0;
        fields.channel.watchdogPeer = asValue(watchdog.process());
        success = widget.start(fields, mappings[0].get(), widgetStop.get(), job.get());
    }
    for (unsigned round = 0; success && !probe && round < rounds; ++round) {
        run.checkpoint = 3 + round;
        if (round != 0) {
            success = ::ResetEvent(gate(ChannelGate::StateChanged)) && ::SetEvent(gate(ChannelGate::StateChange))
                && waitUntil(gate(ChannelGate::StateChanged), deadline);
        }
        success = success && ::ResetEvent(gate(ChannelGate::QueryDone)) && ::SetEvent(gate(ChannelGate::Query))
            && waitUntil(gate(ChannelGate::QueryDone), deadline);
    }
    if (success && !probe) {
        run.checkpoint = 6;
        success = ::SetEvent(widgetStop.get()) && waitUntil(widget.process(), deadline)
            && (!hasService || (::SetEvent(gate(ChannelGate::ServiceStop)) && waitUntil(gate(ChannelGate::ServiceExited), deadline)))
            && ::SetEvent(watchdogStop.get()) && waitUntil(watchdog.process(), deadline);
    }
    const auto recovery = std::min(deadline + kRecoveryTime, Clock::now() + kRecoveryTime);
    if (!success) {
        ::SetEvent(widgetStop.get());
        ::SetEvent(gate(ChannelGate::ServiceStop));
        ::SetEvent(watchdogStop.get());
        const auto grace = std::min(recovery, Clock::now() + std::chrono::seconds{2});
        if ((widget.process() && !waitUntil(widget.process(), grace))
            || (watchdog.process() && !waitUntil(watchdog.process(), grace))) {
            ::TerminateJobObject(job.get(), EXIT_FAILURE);
        }
    }
    std::array<ChannelChild*, 2> direct{&widget, &watchdog};
    constexpr std::array roles{ProcessRole::Widget, ProcessRole::Watchdog};
    for (std::size_t index = 0; index < direct.size(); ++index) {
        auto& child = run.children[2 * index];
        if (direct[index]->finish(roles[index], recovery, child.streams)) {
            child.status = LaunchStatus::Exited;
            ::GetExitCodeProcess(direct[index]->process(), &child.exitCode);
        }
        direct[index]->releaseProcess();
    }
    // Clear direct handles before checking job accounting.
    run.finished = success;
    for (std::size_t index = 0; index < mappings.size(); ++index) {
        if ((!success && index == 1) || (index != 1 && run.children[index].status != LaunchStatus::Exited)) {
            continue;
        }
        MappedView<const FixtureResult> result;
        if (result.open(mappings[index].get(), FILE_MAP_READ)) {
            run.children[index].evidence = result.get();
        }
    }
    run.children[1].exitCode = run.children[2].evidence.channels.serviceExitCode;
    run.jobEmpty = waitForEmptyJob(job.get(), recovery);
    run.namesReusable = run.jobEmpty && reusableName(*prefix, ProcessRole::Watchdog, ipc::Channel::Management)
        && (!hasService || (reusableName(*prefix, ProcessRole::Watchdog, ipc::Channel::ServiceHealth)
                            && reusableName(*prefix, ProcessRole::Service, ipc::Channel::Settings)));
    return run;
}

} // namespace motedeck::process::test
