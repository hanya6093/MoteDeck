#include "platform/windows/diagnostics/log_platform.h"
#include "platform/windows/diagnostics/windows_log_platform.h"

#include <algorithm>
#include <limits>
#include <mutex>
#include <random>
#include <utility>

#include "common/diagnostics/event_codec.h"
#include "platform/windows/diagnostics/windows_archive.h"
#include "platform/windows/diagnostics/windows_queue.h"

namespace motedeck::windows::diagnostics_detail {
namespace {

using namespace motedeck::diagnostics;

constexpr auto kNeverCreate = std::numeric_limits<std::size_t>::max();
constexpr DWORD kReadAccess = FILE_READ_DATA | READ_CONTROL;
constexpr DWORD kWriteAccess = kReadAccess | FILE_WRITE_DATA | DELETE;

struct ShortWrite {
    FileIdentity identity;
    std::size_t previousSize;
    std::size_t attemptedSize;
};

DirectoryChain pinGroup(const LogContext& context, PSID user, bool create)
{
    if (context.root.components.size() < 3 || !user) {
        return {};
    }
    const auto parentCount = context.root.components.size() - 3;
    const auto& components = context.root.components;
    const LocalPath anchor{context.root.root, {components.begin(), components.begin() + parentCount}};
    auto chain = pinDirectories(anchor, kNeverCreate);
    for (std::size_t index = parentCount; chain.status == PathStatus::Ready; ++index) {
        if (!ownedDirectory(chain.parent(), user)) {
            chain.status = PathStatus::Invalid;
            chain.error = ERROR_INVALID_NAME;
            break;
        }
        if (index > components.size()) {
            break;
        }
        const auto name = index < components.size() ? components[index] : groupName(context.current);
        pinChildDirectory(chain, name, create);
    }
    return chain;
}

std::filesystem::path groupPath(const LogContext& context)
{
    auto path = context.root.root;
    for (const auto& component : context.root.components) {
        path = childPath(path, component);
    }
    return childPath(path, groupName(context.current));
}

SlotStamp unavailableStamp(PathStatus status) noexcept
{
    SlotStamp stamp;
    stamp.status = status == PathStatus::Missing ? SlotStatus::Missing : SlotStatus::Unreadable;
    return stamp;
}

bool writerOwns(const OpenFile& file, PSID user) noexcept
{
    return file.status == PathStatus::Ready && ownedBy(file.handle.get(), user);
}

bool sameRoot(const LocalPath& first, const LocalPath& second) noexcept
{
    return samePath(first.root, second.root) && first.components.size() == second.components.size()
        && std::equal(first.components.begin(), first.components.end(), second.components.begin(), samePath);
}

std::optional<SourceKey> sourceKey(const LogContext& context, PSID user, const DirectoryChain& chain)
{
    if ((chain.status != PathStatus::Ready && chain.status != PathStatus::Missing) || chain.directories.empty() || !user) {
        return {};
    }
    const auto* sid = static_cast<const unsigned char*>(user);
    SourceKey key{{sid, sid + ::GetLengthSid(user)}, context.current.number, context.current.logon, context.mutexPrefix, {}, {}};
    for (const auto& directory : chain.directories) {
        const auto& stamp = directory.identity.stamp;
        key.directories.push_back({directory.identity.canonicalPath, stamp.volume, stamp.id});
    }
    if (chain.status == PathStatus::Missing) {
        auto components = context.root.components;
        components.push_back(groupName(context.current));
        key.missing.assign(components.begin() + (chain.directories.size() - 1), components.end());
    }
    return key;
}

SlotStamp inspectFile(const DirectoryChain& chain, PSID user, ProcessRole role, LogSlot slot)
{
    if (chain.status != PathStatus::Ready) {
        return unavailableStamp(chain.status);
    }
    const auto name = logName(role, slot);
    if (name.empty()) {
        return {};
    }
    const auto file = openFile(chain.parent(), name, READ_CONTROL);
    return writerOwns(file, user) ? file.identity.stamp : unavailableStamp(file.status);
}

SlotRead readFile(const DirectoryChain& chain, PSID user, ProcessRole role, LogSlot slot)
{
    if (chain.status != PathStatus::Ready) {
        return {unavailableStamp(chain.status), {}};
    }
    const auto name = logName(role, slot);
    if (name.empty()) {
        return {};
    }
    const auto file = openFile(chain.parent(), name, kReadAccess);
    if (!writerOwns(file, user)) {
        return {unavailableStamp(file.status), {}};
    }
    const auto stamp = file.identity.stamp;
    const auto bytes = static_cast<DWORD>((std::min)(stamp.length, static_cast<std::uint64_t>(detail::kFileLimit)));
    if (seekFile(file.handle.get(), stamp.length - bytes) != ERROR_SUCCESS) {
        return {};
    }
    std::string contents(bytes, '\0');
    DWORD read = 0;
    if (bytes && (!::ReadFile(file.handle.get(), contents.data(), bytes, &read, nullptr) || read != bytes)) {
        return {};
    }
    return {stamp, std::move(contents)};
}

WriterState queryWriterState(const LogContext& context, ProcessRole role, PSID user)
{
    if (processRoleName(role).empty()) {
        return WriterState::Unknown;
    }
    WriterLock lock;
    switch (lock.acquire(writerMutex(context, context.current, role), user, false)) {
    case LockState::Acquired:
    case LockState::Missing:
        return WriterState::Offline;
    case LockState::Busy:
        return WriterState::Occupied;
    case LockState::Abandoned:
    case LockState::Unavailable:
        return WriterState::Unknown;
    }
    return WriterState::Unknown;
}

class WindowsSnapshotSource final : public SnapshotSource {
public:
    WindowsSnapshotSource(std::shared_ptr<const LogEnvironment> environment, LogContext context,
                          DirectoryChain chain, SourceKey key)
        : environment_(std::move(environment)), context_(std::move(context)), chain_(std::move(chain)), key_(std::move(key))
    {
    }

    const SourceKey& key() const noexcept override
    {
        return key_;
    }

    bool verify() const override
    {
        const auto live = environment_->context();
        if (!live || !(live->current == context_.current) || live->mutexPrefix != context_.mutexPrefix
            || !sameRoot(live->root, context_.root)) {
            return false;
        }
        const auto checked = pinGroup(*live, environment_->user(), false);
        return sourceKey(*live, environment_->user(), checked) == std::optional{key_};
    }

    WriterState writerState(ProcessRole role) const override
    {
        return queryWriterState(context_, role, environment_->user());
    }

    SlotStamp inspectSlot(ProcessRole role, LogSlot slot) const override
    {
        return inspectFile(chain_, environment_->user(), role, slot);
    }

    SlotRead readSlot(ProcessRole role, LogSlot slot) const override
    {
        return readFile(chain_, environment_->user(), role, slot);
    }

    void bindProbeThread() noexcept override
    {
        HANDLE thread = nullptr;
        if (::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(), ::GetCurrentProcess(),
                              &thread, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            const std::lock_guard lock{probeMutex_};
            probeThread_.reset(thread);
        }
    }

    void cancelProbeIo() noexcept override
    {
        const std::lock_guard lock{probeMutex_};
        if (probeThread_) {
            ::CancelSynchronousIo(probeThread_.get());
        }
    }

private:
    std::shared_ptr<const LogEnvironment> environment_;
    LogContext context_;
    DirectoryChain chain_;
    SourceKey key_;
    std::mutex probeMutex_;
    Handle probeThread_;
};

class WindowsLogPlatform final : public LogPlatform {
public:
    explicit WindowsLogPlatform(std::unique_ptr<LogEnvironment> environment)
        : environment_(std::move(environment))
    {
    }

    UtcTime utcNow() const noexcept override
    {
        return std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now());
    }

    std::chrono::steady_clock::time_point steadyNow() const noexcept override
    {
        return environment_->steadyNow();
    }

    std::uint64_t newRunId() override
    {
        std::random_device random;
        std::uint64_t number = 0;
        while (number == 0) {
            const auto upper = static_cast<std::uint64_t>(random()) << 32;
            number = upper | random();
        }
        return number;
    }

    std::unique_ptr<LogQueue> createQueue() override
    {
        return makeQueue();
    }

    void bindWriterThread() noexcept override
    {
        HANDLE thread = nullptr;
        if (::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(), ::GetCurrentProcess(),
                              &thread, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            const std::lock_guard lock{workerMutex_};
            worker_.reset(thread);
        }
    }

    void cancelWriterIo() noexcept override
    {
        const std::lock_guard lock{workerMutex_};
        if (worker_) {
            ::CancelSynchronousIo(worker_.get());
        }
    }

    IoStatus openWriter(ProcessRole role) override
    {
        auto context = environment_->context();
        if (!context || context->root.components.size() < 3 || processRoleName(role).empty()) {
            return LogFailure{Reason::Unavailable, std::nullopt};
        }
        if (writerContext_) {
            if (!(writerContext_->current == context->current) || role != writerRole_
                || writerContext_->mutexPrefix != context->mutexPrefix || !sameRoot(writerContext_->root, context->root)) {
                return LogFailure{Reason::Identity, std::nullopt};
            }
        } else {
            const auto lock = writerLock_.acquire(writerMutex(*context, context->current, role), environment_->user(), true);
            if (lock != LockState::Acquired && lock != LockState::Abandoned) {
                return LogFailure{lock == LockState::Busy ? Reason::Busy : Reason::Unavailable, std::nullopt};
            }
            const auto checked = environment_->context();
            if (!checked || !(checked->current == context->current) || checked->mutexPrefix != context->mutexPrefix
                || !sameRoot(checked->root, context->root)) {
                writerLock_.reset();
                return LogFailure{Reason::Identity, std::nullopt};
            }
            writerContext_ = std::move(context);
            writerRole_ = role;
        }

        directories_ = pinGroup(*writerContext_, environment_->user(), true);
        if (directories_.status != PathStatus::Ready) {
            return failure(directories_.error);
        }
        const auto actual = sourceKey(*writerContext_, environment_->user(), directories_);
        if (!actual || (writerKey_ && !(actual == writerKey_))) {
            return LogFailure{Reason::Identity, std::nullopt};
        }
        writerKey_ = actual;
        const auto opened = openCurrent();
        if (!opened && !maintenanceDone_) {
            maintenanceDone_ = true;
            maintainEndedGroups(*environment_, *writerContext_);
        }
        return opened;
    }

    std::size_t currentSize() const noexcept override
    {
        return size_;
    }

    IoStatus append(std::string_view line) override
    {
        if (!file_ || line.empty() || line.size() > detail::kRecordLimit
            || size_ > detail::kFileLimit - line.size()) {
            return LogFailure{Reason::Capacity, std::nullopt};
        }
        const auto current = identifyFile(file_.get(), false);
        if (!current || current->stamp.length != size_
            || !stillNamed(directories_.parent(), currentName_, file_.get())) {
            return LogFailure{Reason::Identity, std::nullopt};
        }
        const auto seek = seekFile(file_.get(), size_);
        if (seek != ERROR_SUCCESS) {
            return failure(seek);
        }
        const auto written = writeFile(file_.get(), line);
        if (written != ERROR_SUCCESS) {
            if (!stillNamed(directories_.parent(), currentName_, file_.get())
                || truncateFile(file_.get(), size_) != ERROR_SUCCESS) {
                shortWrite_ = ShortWrite{*current, size_, line.size()};
            }
            return failure(written);
        }
        size_ += line.size();
        return std::nullopt;
    }

    IoStatus truncateCurrent(std::size_t length) override
    {
        if (!file_ || length > size_ || !stillNamed(directories_.parent(), currentName_, file_.get())) {
            return LogFailure{Reason::Identity, std::nullopt};
        }
        const auto result = truncateFile(file_.get(), length);
        if (result != ERROR_SUCCESS) {
            return failure(result);
        }
        size_ = length;
        return std::nullopt;
    }

    IoStatus flushWriter() override
    {
        if (!file_) {
            return LogFailure{Reason::Unavailable, std::nullopt};
        }
        const auto result = flushFile(file_.get());
        return result == ERROR_SUCCESS ? std::nullopt : IoStatus{failure(result)};
    }

    IoStatus rotate() override
    {
        if (!file_ || !directories_.verify() || !stillNamed(directories_.parent(), currentName_, file_.get())) {
            return LogFailure{Reason::Identity, std::nullopt};
        }
        const auto name = logName(writerRole_, LogSlot::Backup);
        auto backup = openFile(directories_.parent(), name, READ_CONTROL);
        if (backup.status != PathStatus::Missing && !writerOwns(backup, environment_->user())) {
            return LogFailure{Reason::Identity, std::nullopt};
        }
        const auto replace = backup.status == PathStatus::Ready;
        backup.handle.reset();
        const auto result = renameFile(file_.get(), directories_.parent(), name, replace);
        if (result.error != ERROR_SUCCESS) {
            return failure(result.error);
        }
        file_.reset();
        size_ = 0;
        return openCurrent();
    }

    void suspendWriter() noexcept override
    {
        file_.reset();
        directories_.directories.clear();
    }

    std::optional<SourceKey> writerSource() override
    {
        if (!file_ || !writerContext_ || !writerKey_ || !directories_.verify()) {
            return {};
        }
        const auto live = environment_->context();
        if (!live || !(live->current == writerContext_->current) || live->mutexPrefix != writerContext_->mutexPrefix
            || !sameRoot(live->root, writerContext_->root)) {
            suspendWriter();
            return {};
        }
        return writerKey_;
    }

    void closeWriter() noexcept override
    {
        suspendWriter();
        writerLock_.reset();
        writerContext_.reset();
        const std::lock_guard lock{workerMutex_};
        worker_.reset();
    }

    bool tryDebugOutput(std::string_view line) noexcept override
    {
        if (line.empty() || line.size() > detail::kRecordLimit) {
            return false;
        }
        std::array<wchar_t, detail::kRecordLimit + 1> output{};
        for (std::size_t index = 0; index < line.size(); ++index) {
            output[index] = static_cast<unsigned char>(line[index]);
        }
        ::OutputDebugStringW(output.data());
        return true;
    }

    LogLocation location() override
    {
        const auto context = environment_->context();
        if (!context) {
            return {};
        }
        const auto directories = pinGroup(*context, environment_->user(), false);
        if (directories.status == PathStatus::Ready) {
            return {LocationStatus::Ready, groupPath(*context)};
        }
        if (directories.status == PathStatus::Missing) {
            return {LocationStatus::Missing, groupPath(*context)};
        }
        return {};
    }

    WriterState writerState(ProcessRole role) override
    {
        auto source = openSnapshotSource();
        return source ? source->writerState(role) : WriterState::Unknown;
    }

    SlotStamp inspectSlot(ProcessRole role, LogSlot slot) override
    {
        if (writerContext_) {
            return inspectFile(directories_, environment_->user(), role, slot);
        }
        const auto source = openSnapshotSource();
        return source ? source->inspectSlot(role, slot) : SlotStamp{};
    }

    SlotRead readSlot(ProcessRole role, LogSlot slot) override
    {
        if (writerContext_) {
            return readFile(directories_, environment_->user(), role, slot);
        }
        const auto source = openSnapshotSource();
        return source ? source->readSlot(role, slot) : SlotRead{};
    }

    std::shared_ptr<SnapshotSource> openSnapshotSource() override
    {
        auto context = environment_->context();
        if (!context) {
            return {};
        }
        auto directories = pinGroup(*context, environment_->user(), false);
        auto key = sourceKey(*context, environment_->user(), directories);
        if (!key) {
            return {};
        }
        return std::make_shared<WindowsSnapshotSource>(environment_, std::move(*context), std::move(directories), std::move(*key));
    }

    ArchiveDestination prepareArchive(const std::filesystem::path& target) override
    {
        return diagnostics_detail::prepareArchive(*environment_, target);
    }

private:
    IoStatus openCurrent()
    {
        const auto& parent = directories_.parent();
        currentName_ = logName(writerRole_, LogSlot::Current);
        auto current = openFile(parent, currentName_, kWriteAccess);
        if (current.status == PathStatus::Missing) {
            current = openFile(parent, currentName_, kWriteAccess, CREATE_NEW);
        }
        if (!writerOwns(current, environment_->user())) {
            return failure(current.error == ERROR_SUCCESS ? ERROR_INVALID_NAME : current.error);
        }
        if (current.identity.stamp.length > detail::kFileLimit) {
            return LogFailure{Reason::Capacity, std::nullopt};
        }
        if (shortWrite_) {
            const auto& prior = *shortWrite_;
            if (!sameFile(current.identity, prior.identity) || current.identity.stamp.length < prior.previousSize
                || current.identity.stamp.length - prior.previousSize > prior.attemptedSize
                || !stillNamed(parent, currentName_, current.handle.get())) {
                return LogFailure{Reason::Identity, std::nullopt};
            }
            if (current.identity.stamp.length != prior.previousSize) {
                const auto truncated = truncateFile(current.handle.get(), prior.previousSize);
                if (truncated != ERROR_SUCCESS) {
                    return failure(truncated);
                }
                current.identity.stamp.length = prior.previousSize;
            }
            shortWrite_.reset();
        }
        size_ = static_cast<std::size_t>(current.identity.stamp.length);
        file_ = std::move(current.handle);
        return std::nullopt;
    }

    std::shared_ptr<LogEnvironment> environment_;
    std::mutex workerMutex_;
    Handle worker_;
    std::optional<LogContext> writerContext_;
    std::optional<SourceKey> writerKey_;
    ProcessRole writerRole_{};
    WriterLock writerLock_;
    DirectoryChain directories_;
    Handle file_;
    std::wstring currentName_;
    std::size_t size_ = 0;
    std::optional<ShortWrite> shortWrite_;
    bool maintenanceDone_ = false;
};

} // namespace

std::unique_ptr<LogPlatform> makeWindowsLogPlatform(std::unique_ptr<LogEnvironment> environment)
{
    return std::make_unique<WindowsLogPlatform>(std::move(environment));
}

} // namespace motedeck::windows::diagnostics_detail

namespace motedeck::windows {

std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() noexcept
{
    try {
        auto environment = diagnostics_detail::userLogEnvironment();
        if (environment && environment->user()) {
            return diagnostics_detail::makeWindowsLogPlatform(std::move(environment));
        }
    } catch (...) {
        return {};
    }
    return {};
}

} // namespace motedeck::windows
