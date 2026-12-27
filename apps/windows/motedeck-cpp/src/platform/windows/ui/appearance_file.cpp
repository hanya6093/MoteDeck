#include "platform/windows/ui/appearance_file.h"

#include <windows.h>

namespace motedeck::ui {
namespace {

class FileHandle {
public:
    explicit FileHandle(HANDLE value) noexcept : value_(value) {}
    ~FileHandle()
    {
        if (value_ != INVALID_HANDLE_VALUE) {
            ::CloseHandle(value_);
        }
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    HANDLE get() const noexcept { return value_; }

private:
    HANDLE value_;
};

class WindowsAppearanceFile final : public AppearanceFile {
public:
    explicit WindowsAppearanceFile(const QString& path)
        : file_(::CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ,
              FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)),
          error_(file_.get() == INVALID_HANDLE_VALUE ? ::GetLastError() : ERROR_SUCCESS)
    {
    }

    DWORD openError() const noexcept { return error_; }

    std::optional<std::uint64_t> size() noexcept override
    {
        BY_HANDLE_FILE_INFORMATION info{};
        if (::GetFileType(file_.get()) != FILE_TYPE_DISK
            || !::GetFileInformationByHandle(file_.get(), &info)
            || (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            return std::nullopt;
        }
        return (static_cast<std::uint64_t>(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    }

    std::optional<unsigned> read(char* buffer, unsigned capacity) noexcept override
    {
        DWORD bytesRead = 0;
        if (!::ReadFile(file_.get(), buffer, capacity, &bytesRead, nullptr)) {
            return std::nullopt;
        }
        return bytesRead;
    }

private:
    FileHandle file_;
    DWORD error_;
};

} // namespace

AppearanceStatus appearanceOpenError(unsigned long error) noexcept
{
    switch (error) {
    case ERROR_PATH_NOT_FOUND:
        return AppearanceStatus::MissingDirectory;
    case ERROR_FILE_NOT_FOUND:
        return AppearanceStatus::MissingFile;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
        return AppearanceStatus::Access;
    default:
        return AppearanceStatus::Io;
    }
}

std::unique_ptr<AppearanceFile> openAppearanceFile(const QString& path, AppearanceStatus& error)
{
    auto file = std::make_unique<WindowsAppearanceFile>(path);
    if (file->openError() != ERROR_SUCCESS) {
        error = appearanceOpenError(file->openError());
        return {};
    }
    return file;
}

} // namespace motedeck::ui
