#include "platform/windows/diagnostics/windows_files.h"
#include "common/diagnostics/local_destination.h"

#include <aclapi.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <new>
#include <utility>

namespace motedeck::windows::diagnostics_detail {
namespace {

constexpr DWORD kDirectoryShare = FILE_SHARE_READ | FILE_SHARE_WRITE;
constexpr DWORD kDirectoryFlags = FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT;

bool missing(DWORD error) noexcept
{
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

std::wstring finalPath(HANDLE file)
{
    constexpr DWORD kMode = FILE_NAME_NORMALIZED | VOLUME_NAME_GUID;
    const auto length = ::GetFinalPathNameByHandleW(file, nullptr, 0, kMode);
    if (length == 0 || length > 32768) {
        return {};
    }
    std::wstring path(length, L'\0');
    const auto actual = ::GetFinalPathNameByHandleW(file, path.data(), length, kMode);
    if (actual == 0 || actual >= length) {
        return {};
    }
    path.resize(actual);
    return path;
}

Handle openDirectory(const std::wstring& path, DWORD access = 0, DWORD share = kDirectoryShare)
{
    return Handle{::CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES | access, share, nullptr,
                                OPEN_EXISTING, kDirectoryFlags, nullptr)};
}

bool directChild(std::wstring_view path, std::wstring_view parent) noexcept
{
    if (samePath(path, parent) || !insidePath(path, parent)) {
        return false;
    }
    auto suffix = path.substr(parent.size());
    if (suffix.front() == L'\\') {
        suffix.remove_prefix(1);
    }
    return !suffix.empty() && suffix.find(L'\\') == std::wstring_view::npos;
}

} // namespace

Handle::Handle(HANDLE handle) noexcept
    : handle_(handle)
{
}

Handle::~Handle()
{
    reset();
}

Handle::Handle(Handle&& other) noexcept
    : handle_(std::exchange(other.handle_, nullptr))
{
}

Handle& Handle::operator=(Handle&& other) noexcept
{
    if (this != &other) {
        reset(std::exchange(other.handle_, nullptr));
    }
    return *this;
}

Handle::operator bool() const noexcept
{
    return handle_ && handle_ != INVALID_HANDLE_VALUE;
}

HANDLE Handle::get() const noexcept
{
    return handle_;
}

void Handle::reset(HANDLE replacement) noexcept
{
    if (*this) {
        ::CloseHandle(handle_);
    }
    handle_ = replacement;
}

bool samePath(std::wstring_view first, std::wstring_view second) noexcept
{
    return first.size() == second.size()
        && ::CompareStringOrdinal(first.data(), static_cast<int>(first.size()),
                                  second.data(), static_cast<int>(second.size()), TRUE) == CSTR_EQUAL;
}

bool insidePath(std::wstring_view path, std::wstring_view parent) noexcept
{
    if (parent.empty() || path.size() < parent.size() || !samePath(path.substr(0, parent.size()), parent)) {
        return false;
    }
    return path.size() == parent.size() || parent.back() == L'\\' || path[parent.size()] == L'\\';
}

std::wstring childPath(std::wstring_view parent, std::wstring_view name)
{
    std::wstring path{parent};
    if (!path.empty() && path.back() != L'\\') {
        path.push_back(L'\\');
    }
    path.append(name);
    return path;
}

std::optional<LocalPath> parseLocalPath(const std::filesystem::path& path)
{
    const auto& spelling = path.native();
    if (!diagnostics::detail::hasLocalPathSyntax(spelling)) {
        return std::nullopt;
    }
    LocalPath result{std::wstring{spelling, 0, 2} + L"\\", {}};
    std::size_t first = 3;
    while (first < spelling.size()) {
        const auto last = spelling.find_first_of(L"/\\", first);
        const auto component = std::wstring_view{spelling}.substr(first, last - first);
        result.components.emplace_back(component);
        first = last == std::wstring::npos ? spelling.size() : last + 1;
    }
    return result;
}

std::optional<FileIdentity> identifyFile(HANDLE file, bool directory)
{
    FILE_ID_INFO id{};
    FILE_STANDARD_INFO standard{};
    FILE_BASIC_INFO basic{};
    if (::GetFileType(file) != FILE_TYPE_DISK
        || !::GetFileInformationByHandleEx(file, FileIdInfo, &id, sizeof(id))
        || !::GetFileInformationByHandleEx(file, FileStandardInfo, &standard, sizeof(standard))
        || !::GetFileInformationByHandleEx(file, FileBasicInfo, &basic, sizeof(basic))
        || (basic.FileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE))
        || (standard.Directory != 0) != directory || standard.DeletePending
        || (!directory && standard.NumberOfLinks != 1) || standard.EndOfFile.QuadPart < 0) {
        return std::nullopt;
    }
    auto canonical = finalPath(file);
    if (canonical.empty()) {
        return std::nullopt;
    }
    diagnostics::SlotStamp stamp;
    stamp.status = diagnostics::SlotStatus::Ready;
    stamp.volume = id.VolumeSerialNumber;
    std::copy(std::begin(id.FileId.Identifier), std::end(id.FileId.Identifier), stamp.id.begin());
    stamp.length = static_cast<std::uint64_t>(standard.EndOfFile.QuadPart);
    stamp.modified = static_cast<std::uint64_t>(basic.LastWriteTime.QuadPart);
    return FileIdentity{stamp, std::move(canonical)};
}

bool sameStamp(const diagnostics::SlotStamp& first, const diagnostics::SlotStamp& second) noexcept
{
    return first.status == second.status && first.volume == second.volume && first.id == second.id
        && first.length == second.length && first.modified == second.modified;
}

bool sameFile(const FileIdentity& first, const FileIdentity& second) noexcept
{
    return first.stamp.volume == second.stamp.volume && first.stamp.id == second.stamp.id
        && samePath(first.canonicalPath, second.canonicalPath);
}

const Directory& DirectoryChain::parent() const noexcept
{
    return directories.back();
}

bool DirectoryChain::verify() const
{
    if (status != PathStatus::Ready) {
        return false;
    }
    for (const auto& directory : directories) {
        const auto held = identifyFile(directory.handle.get(), true);
        const auto named = openDirectory(directory.openedPath, 0, kFileShare);
        const auto current = named ? identifyFile(named.get(), true) : std::nullopt;
        if (!held || !current || !sameFile(directory.identity, *held) || !sameFile(*held, *current)) {
            return false;
        }
    }
    return true;
}

PathStatus pinChildDirectory(DirectoryChain& chain, std::wstring_view name, bool create, DWORD access)
{
    const auto& parent = chain.parent();
    auto path = childPath(parent.identity.canonicalPath, name);
    auto handle = openDirectory(path, access);
    if (!handle && missing(::GetLastError()) && create) {
        if (::CreateDirectoryW(path.c_str(), nullptr) || ::GetLastError() == ERROR_ALREADY_EXISTS) {
            handle = openDirectory(path, access);
        }
    }
    if (!handle) {
        chain.error = ::GetLastError();
        return chain.status = missing(chain.error) ? PathStatus::Missing : PathStatus::Unavailable;
    }
    auto identity = identifyFile(handle.get(), true);
    if (!identity || identity->stamp.volume != parent.identity.stamp.volume
        || !directChild(identity->canonicalPath, parent.identity.canonicalPath)) {
        chain.error = ERROR_INVALID_NAME;
        return chain.status = PathStatus::Invalid;
    }
    chain.directories.push_back({std::move(handle), std::move(*identity), std::move(path)});
    return chain.status = PathStatus::Ready;
}

DirectoryChain pinDirectories(const LocalPath& path, std::size_t createFrom)
{
    DirectoryChain chain;
    const auto drive = ::GetDriveTypeW(path.root.c_str());
    if (drive == DRIVE_REMOTE) {
        chain.error = ERROR_INVALID_NAME;
        chain.status = PathStatus::Invalid;
        return chain;
    }
    if (drive == DRIVE_UNKNOWN || drive == DRIVE_NO_ROOT_DIR) {
        chain.error = ERROR_NOT_READY;
        return chain;
    }
    auto rootPath = L"\\\\?\\" + path.root;
    auto handle = openDirectory(rootPath);
    if (!handle) {
        chain.error = ::GetLastError();
        return chain;
    }
    auto identity = identifyFile(handle.get(), true);
    if (!identity || identity->canonicalPath.rfind(L"\\\\?\\Volume{", 0) != 0
        || identity->canonicalPath.find(L'\\', 4) != identity->canonicalPath.size() - 1) {
        chain.error = ERROR_INVALID_NAME;
        chain.status = PathStatus::Invalid;
        return chain;
    }
    chain.directories.push_back({std::move(handle), std::move(*identity), std::move(rootPath)});
    chain.status = PathStatus::Ready;
    for (std::size_t index = 0; index < path.components.size(); ++index) {
        if (pinChildDirectory(chain, path.components[index], index >= createFrom) != PathStatus::Ready) {
            break;
        }
    }
    return chain;
}

OpenFile openFile(const Directory& directory, std::wstring_view name, DWORD access, DWORD disposition, DWORD share)
{
    const auto path = childPath(directory.identity.canonicalPath, name);
    Handle handle{::CreateFileW(path.c_str(), access | FILE_READ_ATTRIBUTES, share, nullptr,
                                disposition, kDirectoryFlags, nullptr)};
    if (!handle) {
        const auto error = ::GetLastError();
        return {{}, {}, missing(error) ? PathStatus::Missing : PathStatus::Unavailable, error};
    }
    auto identity = identifyFile(handle.get(), false);
    if (!identity || identity->stamp.volume != directory.identity.stamp.volume
        || !directChild(identity->canonicalPath, directory.identity.canonicalPath)) {
        return {disposition == CREATE_NEW ? std::move(handle) : Handle{}, {},
                PathStatus::Invalid, ERROR_INVALID_NAME};
    }
    return {std::move(handle), std::move(*identity), PathStatus::Ready, ERROR_SUCCESS};
}

bool ownedBy(HANDLE handle, PSID sid) noexcept
{
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const auto result = ::GetSecurityInfo(handle, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION,
                                          &owner, nullptr, nullptr, nullptr, &descriptor);
    const bool matches = result == ERROR_SUCCESS && owner && ::EqualSid(owner, sid);
    if (descriptor) {
        ::LocalFree(descriptor);
    }
    return matches;
}

bool ownedDirectory(const Directory& directory, PSID sid)
{
    const auto handle = openDirectory(directory.openedPath, READ_CONTROL, kFileShare);
    const auto identity = handle ? identifyFile(handle.get(), true) : std::nullopt;
    return identity && sameFile(directory.identity, *identity) && ownedBy(handle.get(), sid);
}

bool stillNamed(const Directory& directory, std::wstring_view name, HANDLE handle)
{
    const auto held = identifyFile(handle, false);
    const auto current = openFile(directory, name, 0);
    return held && current.status == PathStatus::Ready && sameFile(*held, current.identity);
}

DWORD seekFile(HANDLE file, std::uint64_t position) noexcept
{
    LARGE_INTEGER offset{};
    offset.QuadPart = static_cast<LONGLONG>(position);
    return ::SetFilePointerEx(file, offset, nullptr, FILE_BEGIN) ? ERROR_SUCCESS : ::GetLastError();
}

DWORD writeFile(HANDLE file, std::string_view bytes) noexcept
{
    DWORD written = 0;
    const auto length = static_cast<DWORD>(bytes.size());
    if (!::WriteFile(file, bytes.data(), length, &written, nullptr)) {
        return ::GetLastError();
    }
    return written == length ? ERROR_SUCCESS : ERROR_WRITE_FAULT;
}

DWORD truncateFile(HANDLE file, std::uint64_t length) noexcept
{
    const auto seek = seekFile(file, length);
    if (seek != ERROR_SUCCESS) {
        return seek;
    }
    return ::SetEndOfFile(file) ? ERROR_SUCCESS : ::GetLastError();
}

DWORD flushFile(HANDLE file) noexcept
{
    return ::FlushFileBuffers(file) ? ERROR_SUCCESS : ::GetLastError();
}

RenameOutcome renameFile(HANDLE file, const Directory& directory, std::wstring_view name, bool replace,
                         const diagnostics::CancelFlag& stop)
{
    const auto destination = childPath(directory.identity.canonicalPath, name);
    const auto bytes = destination.size() * sizeof(wchar_t);
    const auto total = offsetof(FILE_RENAME_INFO, FileName) + bytes + sizeof(wchar_t);
    std::vector<std::max_align_t> memory((total + sizeof(std::max_align_t) - 1) / sizeof(std::max_align_t));
    auto* information = new (memory.data()) FILE_RENAME_INFO{};
    information->ReplaceIfExists = replace ? TRUE : FALSE;
    information->RootDirectory = nullptr;
    information->FileNameLength = static_cast<DWORD>(bytes);
    std::memcpy(information->FileName, destination.data(), bytes);
    if (stop && stop->load(std::memory_order_acquire)) {
        return {ERROR_SUCCESS, true};
    }
    return {::SetFileInformationByHandle(file, FileRenameInfo, information, static_cast<DWORD>(total))
        ? ERROR_SUCCESS : ::GetLastError(), false};
}

bool deleteFile(HANDLE file) noexcept
{
    FILE_DISPOSITION_INFO disposition{TRUE};
    return ::SetFileInformationByHandle(file, FileDispositionInfo, &disposition, sizeof(disposition)) != FALSE;
}

std::wstring logName(ProcessRole role, diagnostics::LogSlot slot)
{
    const auto name = processRoleName(role);
    if (name.empty() || (slot != diagnostics::LogSlot::Current && slot != diagnostics::LogSlot::Backup)) {
        return {};
    }
    return std::wstring{name.begin(), name.end()}
        + (slot == diagnostics::LogSlot::Current ? L".log" : L".log.1");
}

diagnostics::LogFailure failure(DWORD error) noexcept
{
    using diagnostics::Reason;
    switch (error) {
    case ERROR_ACCESS_DENIED: return {Reason::Access, error};
    case ERROR_INVALID_NAME: return {Reason::Identity, error};
    case ERROR_LOCK_VIOLATION:
    case ERROR_SHARING_VIOLATION:
    case ERROR_BUSY: return {Reason::Busy, error};
    case ERROR_OPERATION_ABORTED: return {Reason::Interrupted, error};
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
    case ERROR_NOT_READY: return {Reason::Unavailable, error};
    default: return {Reason::Io, error};
    }
}

} // namespace motedeck::windows::diagnostics_detail
