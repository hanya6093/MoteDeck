#include "app/resources/catalog_source.h"
#include "app/resources/catalog_path.h"

#include <QCoreApplication>

#include <climits>
#include <utility>
#include <windows.h>

namespace motedeck::resources {
namespace {

class FileHandle
{
public:
    explicit FileHandle(HANDLE handle) noexcept
        : handle_(handle)
    {
    }

    ~FileHandle()
    {
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
        }
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    HANDLE get() const noexcept { return handle_; }

private:
    HANDLE handle_;
};

CatalogReadStatus openError(DWORD error)
{
    switch (error) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:
        return CatalogReadStatus::Missing;
    case ERROR_ACCESS_DENIED:
    case ERROR_SHARING_VIOLATION:
    case ERROR_LOCK_VIOLATION:
    case ERROR_NETWORK_ACCESS_DENIED:
    case ERROR_PRIVILEGE_NOT_HELD:
        return CatalogReadStatus::Access;
    default:
        return CatalogReadStatus::Io;
    }
}

class DeployedCatalogSource final : public CatalogSource
{
public:
    explicit DeployedCatalogSource(QString directory)
        : directory_(std::move(directory))
    {
    }

    CatalogRead read(CatalogId id) override
    {
        const auto path = detail::deployedCatalogPath(directory_, id);
        if (path.isEmpty()) {
            return {CatalogReadStatus::Io, {}};
        }

        const FileHandle file(CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, FILE_SHARE_READ,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (file.get() == INVALID_HANDLE_VALUE) {
            const auto error = GetLastError();
            return {openError(error), {}};
        }
        if (GetFileType(file.get()) != FILE_TYPE_DISK) {
            return {CatalogReadStatus::Format, {}};
        }

        LARGE_INTEGER sizeBefore{};
        if (!GetFileSizeEx(file.get(), &sizeBefore)) {
            return {CatalogReadStatus::Io, {}};
        }
        if (sizeBefore.QuadPart <= 0 || sizeBefore.QuadPart >= INT_MAX) {
            return {CatalogReadStatus::Format, {}};
        }

        QByteArray bytes(static_cast<int>(sizeBefore.QuadPart), Qt::Uninitialized);
        int offset = 0;
        while (offset < bytes.size()) {
            DWORD count = 0;
            const auto remaining = static_cast<DWORD>(bytes.size() - offset);
            if (!ReadFile(file.get(), bytes.data() + offset, remaining, &count, nullptr)
                || count == 0 || count > remaining) {
                return {CatalogReadStatus::Io, {}};
            }
            offset += static_cast<int>(count);
        }

        LARGE_INTEGER sizeAfter{};
        if (!GetFileSizeEx(file.get(), &sizeAfter) || sizeAfter.QuadPart != sizeBefore.QuadPart) {
            return {CatalogReadStatus::Io, {}};
        }
        return {CatalogReadStatus::Ok, std::move(bytes)};
    }

private:
    const QString directory_;
};

} // namespace

std::unique_ptr<CatalogSource> makeCatalogSource()
{
    return std::make_unique<DeployedCatalogSource>(QCoreApplication::applicationDirPath());
}

} // namespace motedeck::resources
