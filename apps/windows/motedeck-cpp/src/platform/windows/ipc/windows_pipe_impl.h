#pragma once

#include "platform/windows/ipc/windows_ipc.h"
#include "platform/windows/ipc/windows_pipe_policy.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

namespace motedeck::ipc::windows_detail {
namespace {

struct PipeContext {
    Channel channel;
    EndpointSide side;
    std::wstring name;
    std::array<std::wstring, 4> images;

    const std::wstring& image(ProcessRole role) const;
};

constexpr DWORD pipeAccess = FILE_READ_DATA | FILE_WRITE_DATA | FILE_READ_ATTRIBUTES
                           | FILE_WRITE_ATTRIBUTES | SYNCHRONIZE;

#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
#define MOTEDECK_IPC_OBSERVED_HANDLE(kind) , test::ResourceKind::kind
#else
#define MOTEDECK_IPC_OBSERVED_HANDLE(kind)
#endif

class Handle {
public:
    explicit Handle(HANDLE value = nullptr
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
                    , test::ResourceKind kind = test::ResourceKind::Pipe
#endif
                    ) noexcept
        : value_(value)
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
        , observation_(test::recordHandleAcquired(kind, reinterpret_cast<std::uintptr_t>(value)))
#endif
    {}
    ~Handle() { reset(); }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    Handle(Handle&& other) noexcept : value_(std::exchange(other.value_, nullptr))
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
        , observation_(std::exchange(other.observation_, 0))
#endif
    {}
    Handle& operator=(Handle&& other) noexcept
    {
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
        const auto value = std::exchange(other.value_, nullptr);
        const auto observation = std::exchange(other.observation_, 0);
        reset();
        value_ = value;
        observation_ = observation;
#else
        reset(std::exchange(other.value_, nullptr));
#endif
        return *this;
    }

    HANDLE get() const noexcept { return value_; }
    explicit operator bool() const noexcept { return value_ != nullptr && value_ != INVALID_HANDLE_VALUE; }

    DWORD reset(HANDLE value = nullptr) noexcept
    {
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
        const bool hasHandle = static_cast<bool>(*this);
        const bool closed = !hasHandle || CloseHandle(value_) != FALSE;
        const auto error = closed ? ERROR_SUCCESS : GetLastError();
        if (hasHandle) {
            test::recordHandleClosed(observation_, reinterpret_cast<std::uintptr_t>(value_), closed);
        }
        // Only the pipe handle is replaced by reset; other handle types are constructed or moved.
        observation_ = test::recordHandleAcquired(test::ResourceKind::Pipe, reinterpret_cast<std::uintptr_t>(value));
#else
        const auto error = *this && !CloseHandle(value_) ? GetLastError() : ERROR_SUCCESS;
#endif
        value_ = value;
        return error;
    }

private:
    HANDLE value_;
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
    test::ObservationSlot observation_{};
#endif
};

using Sid = std::array<BYTE, SECURITY_MAX_SID_SIZE>;

enum class TokenIdentity { User, Logon };

bool copyTokenSid(HANDLE token, TokenIdentity kind, Sid& destination) noexcept
{
    alignas(TOKEN_GROUPS) std::array<BYTE, 512> buffer{};
    DWORD size{};
    const auto type = kind == TokenIdentity::User ? TokenUser : TokenLogonSid;
    if (!GetTokenInformation(token, type, buffer.data(), static_cast<DWORD>(buffer.size()), &size)) {
        return false;
    }
    PSID sid{};
    if (kind == TokenIdentity::User) {
        sid = reinterpret_cast<const TOKEN_USER*>(buffer.data())->User.Sid;
    } else {
        const auto* groups = reinterpret_cast<const TOKEN_GROUPS*>(buffer.data());
        if (groups->GroupCount != 1 || (groups->Groups[0].Attributes & SE_GROUP_LOGON_ID) != SE_GROUP_LOGON_ID) {
            return false;
        }
        sid = groups->Groups[0].Sid;
    }
    return IsValidSid(sid) && CopySid(static_cast<DWORD>(destination.size()), destination.data(), sid);
}

struct TokenFacts {
    Sid user{};
    Sid logon{};
    DWORD session{};
};

bool tokenFacts(HANDLE process, TokenFacts& facts) noexcept
{
    HANDLE value{};
    if (!OpenProcessToken(process, TOKEN_QUERY, &value)) { return false; }
    Handle token(value MOTEDECK_IPC_OBSERVED_HANDLE(Token));
    DWORD size{};
    TOKEN_ELEVATION elevation{};
    return GetTokenInformation(token.get(), TokenElevation, &elevation, sizeof(elevation), &size)
        && !elevation.TokenIsElevated
        && GetTokenInformation(token.get(), TokenSessionId, &facts.session, sizeof(facts.session), &size)
        && copyTokenSid(token.get(), TokenIdentity::User, facts.user)
        && copyTokenSid(token.get(), TokenIdentity::Logon, facts.logon);
}

std::wstring logonSidText(Sid& sid)
{
    SID_IDENTIFIER_AUTHORITY* authority = GetSidIdentifierAuthority(sid.data());
    std::uint64_t authorityValue{};
    for (const auto byte : authority->Value) { authorityValue = (authorityValue << 8) | byte; }
    std::wstring text = L"S-1-" + std::to_wstring(authorityValue);
    for (DWORD i = 0; i < *GetSidSubAuthorityCount(sid.data()); ++i) {
        text += L"-" + std::to_wstring(*GetSidSubAuthority(sid.data(), i));
    }
    return text;
}

ProcessInstance instanceOf(HANDLE process) noexcept
{
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(process, &created, &exited, &kernel, &user)) { return {}; }
    const auto time = (static_cast<std::uint64_t>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
    return {GetProcessId(process), time};
}

std::wstring processImage(HANDLE process)
{
    std::wstring path(32768, L'\0');
    auto size = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &size) || !size) { return {}; }
    path.resize(size);
    return path;
}

struct ImageFile {
    FILE_ID_INFO id{};
    std::wstring path;
};

std::optional<ImageFile> identifyImage(const std::wstring& path)
{
    const Handle file(CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr)
        MOTEDECK_IPC_OBSERVED_HANDLE(ImageFile));
    if (!file) { return std::nullopt; }

    ImageFile result;
    result.path.resize(32768);
    const auto capacity = static_cast<DWORD>(result.path.size());
    const auto size = GetFinalPathNameByHandleW(file.get(), result.path.data(), capacity, FILE_NAME_NORMALIZED);
    if (!size || size >= capacity
        || !GetFileInformationByHandleEx(file.get(), FileIdInfo, &result.id, sizeof(result.id))) {
        return std::nullopt;
    }
    result.path.resize(size);
    return result;
}

bool matchesImage(HANDLE process, const std::wstring& expected)
{
    const auto target = identifyImage(expected);
    const auto actual = identifyImage(processImage(process));
    if (!target || !actual) { return false; }
    const auto& left = actual->id;
    const auto& right = target->id;
    return CompareStringOrdinal(actual->path.c_str(), -1, target->path.c_str(), -1, TRUE) == CSTR_EQUAL
        && left.VolumeSerialNumber == right.VolumeSerialNumber
        && std::equal(std::begin(left.FileId.Identifier), std::end(left.FileId.Identifier),
                      std::begin(right.FileId.Identifier));
}

class WindowsProof final : public PeerProof {
public:
    WindowsProof(Handle handle, ProcessInstance id) noexcept
        : handle_(std::move(handle)), id_(id) {}

    ProcessInstance instance() const noexcept override { return id_; }
    bool alive() const noexcept override
    {
        return WaitForSingleObject(handle_.get(), 0) == WAIT_TIMEOUT && instanceOf(handle_.get()) == id_;
    }
    HANDLE handle() const noexcept { return handle_.get(); }

private:
    Handle handle_;
    ProcessInstance id_;
};

class WindowsSignal final : public TransportSignal {
public:
    WindowsSignal() noexcept
        : event_(CreateEventW(nullptr, FALSE, FALSE, nullptr) MOTEDECK_IPC_OBSERVED_HANDLE(WakeEvent)) {}
    void wake() noexcept override { SetEvent(event_.get()); }
    HANDLE handle() const noexcept { return event_.get(); }
private:
    Handle event_;
};

class QpcClock final : public IpcClock {
public:
    QpcClock() noexcept
    {
        LARGE_INTEGER frequency{};
        if (QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0) {
            frequency_ = static_cast<CaptureTicks>(frequency.QuadPart);
        }
    }

    std::chrono::steady_clock::time_point monotonic() const noexcept override
    {
        return std::chrono::steady_clock::now();
    }

    std::optional<InputClockSample> sample() const noexcept override
    {
        LARGE_INTEGER count{};
        if (!frequency_ || !QueryPerformanceCounter(&count) || count.QuadPart < 0) {
            return std::nullopt;
        }
        return InputClockSample{static_cast<CaptureTicks>(count.QuadPart), frequency_};
    }
private:
    CaptureTicks frequency_{};
};

class SystemIds final : public IpcIdSource {
public:
    std::optional<std::uint64_t> next() noexcept override
    {
        std::uint64_t value{};
        const auto status = BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&value),
                                           sizeof(value), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        return status >= 0 ? std::optional<std::uint64_t>{value} : std::nullopt;
    }

    std::optional<TraceId> nextTrace() noexcept override
    {
        TraceId trace{};
        const auto status = BCryptGenRandom(nullptr, trace.data(), static_cast<ULONG>(trace.size()),
                                           BCRYPT_USE_SYSTEM_PREFERRED_RNG);
        return status >= 0 ? std::optional<TraceId>{trace} : std::nullopt;
    }
};

class PipeSecurity {
public:
    explicit PipeSecurity(Sid& logon) noexcept
    {
        constexpr auto revision = ACL_REVISION;
        auto* acl = reinterpret_cast<PACL>(acl_.data());
        if (InitializeAcl(acl, static_cast<DWORD>(acl_.size()), revision)
            && AddAccessAllowedAce(acl, revision, pipeAccess, logon.data())
            && InitializeSecurityDescriptor(&descriptor_, SECURITY_DESCRIPTOR_REVISION)
            && SetSecurityDescriptorDacl(&descriptor_, TRUE, acl, FALSE)
            && SetSecurityDescriptorControl(&descriptor_, SE_DACL_PROTECTED, SE_DACL_PROTECTED)) {
            attributes_.lpSecurityDescriptor = &descriptor_;
        }
    }

    SECURITY_ATTRIBUTES* attributes() noexcept
    {
        return attributes_.lpSecurityDescriptor ? &attributes_ : nullptr;
    }
private:
    alignas(ACL) std::array<BYTE, sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) + SECURITY_MAX_SID_SIZE> acl_{};
    SECURITY_DESCRIPTOR descriptor_{};
    SECURITY_ATTRIBUTES attributes_{sizeof(attributes_), nullptr, FALSE};
};

class OverlappedOperation {
public:
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
    explicit OverlappedOperation(test::ResourceKind kind) noexcept : event_(CreateEventW(nullptr, TRUE, FALSE, nullptr), kind) {}
#else
    OverlappedOperation() noexcept : event_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
#endif

    OVERLAPPED* begin(OperationTicket ticket) noexcept
    {
        ticket_ = ticket;
        ResetEvent(event_.get());
        data_ = {};
        data_.hEvent = event_.get();
        return &data_;
    }

    static IoStatus status(DWORD error) noexcept
    {
        switch (error) {
        case ERROR_SUCCESS: return IoStatus::Complete;
        case ERROR_IO_PENDING:
        case ERROR_IO_INCOMPLETE: return IoStatus::Pending;
        case ERROR_MORE_DATA: return IoStatus::Oversize;
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PIPE_BUSY: return IoStatus::Retry;
        case ERROR_NO_DATA:
        case ERROR_BROKEN_PIPE:
        case ERROR_PIPE_NOT_CONNECTED:
        case ERROR_OPERATION_ABORTED: return IoStatus::Disconnected;
        default: return IoStatus::Failed;
        }
    }

    IoCompletion result(IoKind kind, DWORD bytes, DWORD error) noexcept
    {
        const auto value = status(error);
        pending_ = value == IoStatus::Pending;
        return {ticket_, kind, value, bytes, error};
    }

    IoCompletion poll(HANDLE pipe, IoKind kind) noexcept
    {
        if (!pending_) { return {ticket_, kind, IoStatus::Failed, 0, ERROR_INVALID_FUNCTION}; }
        DWORD bytes{};
        const auto success = GetOverlappedResult(pipe, &data_, &bytes, FALSE);
        const auto error = success ? ERROR_SUCCESS : GetLastError();
        const auto completed = success || (!stillPending(error) && HasOverlappedIoCompleted(&data_));
        const auto completion = result(kind, kind == IoKind::Open ? 0 : bytes, error);
        pending_ = !completed;
        return completion;
    }

    DWORD cancel(HANDLE pipe) noexcept
    {
        if (!pending_ || CancelIoEx(pipe, &data_)) { return ERROR_SUCCESS; }
        const auto error = GetLastError();
        return error == ERROR_NOT_FOUND ? ERROR_SUCCESS : error;
    }

    DWORD drain(HANDLE pipe) noexcept
    {
        DWORD firstError{};
        while (pending_) {
            DWORD ignored{};
            const auto success = GetOverlappedResult(pipe, &data_, &ignored, TRUE);
            const auto error = success ? ERROR_SUCCESS : GetLastError();
            if (success || (!stillPending(error) && HasOverlappedIoCompleted(&data_))) {
                pending_ = false;
                if (!firstError && !expectedRetiredResult(error)) { firstError = error; }
                break;
            }

            // An error from the result API does not prove the buffers are safe to release.
            if (!firstError && !stillPending(error)) {
                firstError = error;
            }
            const auto notified = WaitForSingleObject(event_.get(), 50);
            if (notified == WAIT_FAILED && !firstError) { firstError = GetLastError(); }
            if (notified != WAIT_TIMEOUT) { Sleep(1); }
        }
        return firstError;
    }

    bool valid() const noexcept { return static_cast<bool>(event_); }
    HANDLE pendingEvent() const noexcept { return pending_ ? event_.get() : nullptr; }

private:
    static bool stillPending(DWORD error) noexcept
    {
        return error == ERROR_IO_INCOMPLETE || error == ERROR_IO_PENDING;
    }

    static bool expectedRetiredResult(DWORD error) noexcept
    {
        switch (error) {
        case ERROR_SUCCESS:
        case ERROR_OPERATION_ABORTED:
        case ERROR_BROKEN_PIPE:
        case ERROR_NO_DATA:
        case ERROR_PIPE_NOT_CONNECTED:
        case ERROR_MORE_DATA:
            // These are terminal I/O results, including a read racing the peer's orderly close.
            return true;
        default:
            return false;
        }
    }

    Handle event_;
    OVERLAPPED data_{};
    OperationTicket ticket_{};
    bool pending_{};
};

class WindowsPipe final : public LocalTransport {
public:
    WindowsPipe(PipeContext context, TokenFacts local) :
        context_(std::move(context)), localToken_(local), signal_(std::make_shared<WindowsSignal>()),
        local_(instanceOf(GetCurrentProcess()))
    {}

    ~WindowsPipe() override { cancelAndDrain(); }

    bool valid() const noexcept
    {
        return signal_->handle() && connect_.valid() && read_.valid() && write_.valid() && local_.valid();
    }

    std::shared_ptr<TransportSignal> signal() const noexcept override { return signal_; }
    ProcessInstance localInstance() const noexcept override { return local_; }

    IoCompletion open(OperationTicket ticket) noexcept override
    {
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
        if (!workerObserved_) {
            workerObserved_ = true;
            test::recordWorkerOnOpen();
        }
#endif
        auto* overlapped = connect_.begin(ticket);
        if (context_.side == EndpointSide::Connector) {
            pipe_.reset(CreateFileW(context_.name.c_str(), pipeAccess, 0, nullptr, OPEN_EXISTING,
                FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr));
            if (!pipe_) { return connect_.result(IoKind::Open, 0, GetLastError()); }
            DWORD mode = PIPE_READMODE_MESSAGE | PIPE_WAIT;
            if (!SetNamedPipeHandleState(pipe_.get(), &mode, nullptr, nullptr)) {
                const auto error = GetLastError();
                pipe_.reset();
                return connect_.result(IoKind::Open, 0, error);
            }
            return connect_.result(IoKind::Open, 0, ERROR_SUCCESS);
        }

        PipeSecurity security(localToken_.logon);
        if (!security.attributes()) {
            return connect_.result(IoKind::Open, 0, ERROR_INVALID_SECURITY_DESCR);
        }
        pipe_.reset(CreateNamedPipeW(context_.name.c_str(), PIPE_ACCESS_DUPLEX
            | FILE_FLAG_FIRST_PIPE_INSTANCE | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
            1, 65536, 65536, 0, security.attributes()));
        if (!pipe_) { return connect_.result(IoKind::Open, 0, GetLastError()); }
        const auto connected = ConnectNamedPipe(pipe_.get(), overlapped);
        const auto error = connected ? ERROR_SUCCESS : GetLastError();
        return connect_.result(IoKind::Open, 0, error == ERROR_PIPE_CONNECTED ? ERROR_SUCCESS : error);
    }

    std::shared_ptr<const PeerProof> identify(std::optional<ProcessInstance> expected) override
    {
        const auto pid = peerPid();
        if (!pid || (expected && pid != expected->pid)) { return {}; }
        const auto endpoints = *channelEndpoints(context_.channel);
        const auto role = context_.side == EndpointSide::Creator ? endpoints.connector : endpoints.creator;
        peer_ = verify(role, pid, expected);
        if (!peer_ || !revalidate(*peer_)) { peer_.reset(); }
        return peer_;
    }

    bool revalidate(const PeerProof& proof) noexcept override
    {
        return &proof == peer_.get() && proof.alive() && peerPid() == proof.instance().pid;
    }

    std::shared_ptr<const PeerProof> verifyProcess(ProcessRole role, ProcessInstance expected) override
    {
        return expected.valid() ? verify(role, expected.pid, expected) : nullptr;
    }

    IoCompletion read(OperationTicket ticket, std::uint8_t* buffer, std::size_t capacity) noexcept override
    {
        auto* overlapped = read_.begin(ticket);
        DWORD bytes{};
        const auto ok = ReadFile(pipe_.get(), buffer, static_cast<DWORD>(capacity), &bytes, overlapped);
        return read_.result(IoKind::Read, bytes, ok ? ERROR_SUCCESS : GetLastError());
    }

    IoCompletion write(OperationTicket ticket, const std::uint8_t* buffer, std::size_t size) noexcept override
    {
        auto* overlapped = write_.begin(ticket);
        DWORD bytes{};
        const auto ok = WriteFile(pipe_.get(), buffer, static_cast<DWORD>(size), &bytes, overlapped);
        return write_.result(IoKind::Write, bytes, ok ? ERROR_SUCCESS : GetLastError());
    }

    IoCompletion poll(IoKind kind) noexcept override
    {
        switch (kind) {
        case IoKind::Open: return connect_.poll(pipe_.get(), kind);
        case IoKind::Read: return read_.poll(pipe_.get(), kind);
        case IoKind::Write: return write_.poll(pipe_.get(), kind);
        }
        return {{}, kind, IoStatus::Failed, 0, ERROR_INVALID_FUNCTION};
    }

    void wait(std::chrono::milliseconds timeout) noexcept override
    {
        const HANDLE candidates[]{signal_->handle(), connect_.pendingEvent(), read_.pendingEvent(),
                                  write_.pendingEvent(), peer_ ? peer_->handle() : nullptr};
        HANDLE events[5]{};
        DWORD count{};
        for (const auto event : candidates) {
            if (event) { events[count++] = event; }
        }
        const auto delay = timeout == std::chrono::milliseconds::max() ? INFINITE
            : static_cast<DWORD>(timeout.count());
        WaitForMultipleObjects(count, events, FALSE, delay);
    }

    std::uint32_t cancelAndDrain() noexcept override
    {
        DWORD firstError{};
        if (pipe_) {
            const auto pipe = pipe_.get();
            for (auto* operation : {&connect_, &read_, &write_}) {
                const auto error = operation->cancel(pipe);
                if (!firstError) { firstError = error; }
            }
            for (auto* operation : {&connect_, &read_, &write_}) {
                const auto error = operation->drain(pipe);
                if (!firstError) { firstError = error; }
            }
            if (context_.side == EndpointSide::Creator && !DisconnectNamedPipe(pipe)) {
                const auto error = GetLastError();
                if (!firstError && error != ERROR_PIPE_NOT_CONNECTED) { firstError = error; }
            }
            const auto closeError = pipe_.reset();
            if (!firstError) { firstError = closeError; }
        }
        peer_.reset();
        return firstError;
    }

private:
    ULONG peerPid() const noexcept
    {
        ULONG pid{};
        const auto ok = context_.side == EndpointSide::Creator
            ? GetNamedPipeClientProcessId(pipe_.get(), &pid) : GetNamedPipeServerProcessId(pipe_.get(), &pid);
        return ok ? pid : 0;
    }

    std::shared_ptr<const WindowsProof> verify(ProcessRole role, DWORD pid, std::optional<ProcessInstance> expected)
    {
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid)
                       MOTEDECK_IPC_OBSERVED_HANDLE(ProcessEvidence));
        if (!process) { return {}; }
        const auto actual = instanceOf(process.get());
        TokenFacts facts;
        if (!actual.valid() || actual.pid != pid || (expected && actual != *expected)
            || WaitForSingleObject(process.get(), 0) != WAIT_TIMEOUT || !tokenFacts(process.get(), facts)
            || facts.session != localToken_.session || !EqualSid(facts.user.data(), localToken_.user.data())
            || !EqualSid(facts.logon.data(), localToken_.logon.data())
            || !matchesImage(process.get(), context_.image(role))) {
            return {};
        }
        auto proof = std::make_shared<WindowsProof>(std::move(process), actual);
        return proof->alive() ? proof : nullptr;
    }

    PipeContext context_;
    TokenFacts localToken_;
    std::shared_ptr<WindowsSignal> signal_;
    ProcessInstance local_;
    Handle pipe_;
#ifdef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
    OverlappedOperation connect_{test::ResourceKind::ConnectEvent};
    OverlappedOperation read_{test::ResourceKind::ReadEvent};
    OverlappedOperation write_{test::ResourceKind::WriteEvent};
    bool workerObserved_{};
#else
    OverlappedOperation connect_, read_, write_;
#endif
    std::shared_ptr<const WindowsProof> peer_;
};

const std::wstring& PipeContext::image(ProcessRole role) const
{
    static const std::wstring missing;
    switch (role) {
    case ProcessRole::Widget: return images[0];
    case ProcessRole::Service: return images[1];
    case ProcessRole::Receiver: return images[2];
    case ProcessRole::Watchdog: return images[3];
    }
    return missing;
}

std::wstring executablePath()
{
    return processImage(GetCurrentProcess());
}

std::optional<WindowsIpc> makePipe(PipeContext context)
{
    TokenFacts token;
    if (!tokenFacts(GetCurrentProcess(), token)) { return std::nullopt; }
    const auto name = channelName(context.channel);
    if (name.empty()) { return std::nullopt; }
    context.name += logonSidText(token.logon) + L"." + std::wstring(name.begin(), name.end());
    auto pipe = std::make_unique<WindowsPipe>(std::move(context), token);
    if (!pipe->valid()) { return std::nullopt; }
    return WindowsIpc{std::move(pipe), std::make_shared<QpcClock>(), std::make_shared<SystemIds>()};
}

#undef MOTEDECK_IPC_OBSERVED_HANDLE

} // namespace
} // namespace motedeck::ipc::windows_detail

