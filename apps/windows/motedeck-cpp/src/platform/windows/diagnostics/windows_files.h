#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include "common/diagnostics/log_platform.h"

namespace motedeck::windows::diagnostics_detail {

class Handle {
public:
    Handle() noexcept = default;
    explicit Handle(HANDLE handle) noexcept;
    ~Handle();
    Handle(Handle&& other) noexcept;
    Handle& operator=(Handle&& other) noexcept;
    explicit operator bool() const noexcept;
    HANDLE get() const noexcept;
    void reset(HANDLE replacement = nullptr) noexcept;

private:
    HANDLE handle_ = nullptr;
};

enum class PathStatus { Ready, Missing, Invalid, Unavailable };

struct FileIdentity {
    diagnostics::SlotStamp stamp;
    std::wstring canonicalPath;
};

struct Directory {
    Handle handle;
    FileIdentity identity;
    std::wstring openedPath;
};

struct DirectoryChain {
    PathStatus status = PathStatus::Unavailable;
    DWORD error = ERROR_SUCCESS;
    std::vector<Directory> directories;

    const Directory& parent() const noexcept;
    bool verify() const;
};

struct LocalPath {
    std::wstring root;
    std::vector<std::wstring> components;
};

struct OpenFile {
    Handle handle;
    FileIdentity identity;
    PathStatus status = PathStatus::Unavailable;
    DWORD error = ERROR_SUCCESS;
};

inline constexpr DWORD kFileShare = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

std::optional<LocalPath> parseLocalPath(const std::filesystem::path& path);
DirectoryChain pinDirectories(const LocalPath& path, std::size_t createFrom);
PathStatus pinChildDirectory(DirectoryChain& chain, std::wstring_view name, bool create, DWORD access = 0);
OpenFile openFile(const Directory& directory, std::wstring_view name, DWORD access,
                  DWORD disposition = OPEN_EXISTING, DWORD share = kFileShare);
std::optional<FileIdentity> identifyFile(HANDLE file, bool directory);
bool sameFile(const FileIdentity& first, const FileIdentity& second) noexcept;
bool sameStamp(const diagnostics::SlotStamp& first, const diagnostics::SlotStamp& second) noexcept;
bool samePath(std::wstring_view first, std::wstring_view second) noexcept;
bool insidePath(std::wstring_view path, std::wstring_view parent) noexcept;
std::wstring childPath(std::wstring_view parent, std::wstring_view name);
bool ownedBy(HANDLE handle, PSID sid) noexcept;
bool ownedDirectory(const Directory& directory, PSID sid);
bool stillNamed(const Directory& directory, std::wstring_view name, HANDLE handle);
DWORD seekFile(HANDLE file, std::uint64_t position) noexcept;
DWORD writeFile(HANDLE file, std::string_view bytes) noexcept;
DWORD truncateFile(HANDLE file, std::uint64_t length) noexcept;
DWORD flushFile(HANDLE file) noexcept;
struct RenameOutcome {
    DWORD error;
    bool cancelled;
};

RenameOutcome renameFile(HANDLE file, const Directory& directory, std::wstring_view name, bool replace,
                         const diagnostics::CancelFlag& stop = {});
bool deleteFile(HANDLE file) noexcept;
std::wstring logName(ProcessRole role, diagnostics::LogSlot slot);
diagnostics::LogFailure failure(DWORD error) noexcept;

} // namespace motedeck::windows::diagnostics_detail
