#include "platform/windows/diagnostics/windows_archive.h"
#include "common/diagnostics/local_destination.h"

#include <objbase.h>

#include <limits>
#include <utility>

namespace motedeck::windows::diagnostics_detail {
namespace {

using namespace motedeck::diagnostics;

constexpr auto kNeverCreate = std::numeric_limits<std::size_t>::max();

std::wstring joinPath(std::wstring path, const LocalPath& source, std::size_t first)
{
    for (std::size_t index = first; index < source.components.size(); ++index) {
        path = childPath(path, source.components[index]);
    }
    return path;
}

std::wstring temporaryName()
{
    GUID value{};
    std::array<wchar_t, 39> text{};
    if (FAILED(::CoCreateGuid(&value)) || ::StringFromGUID2(value, text.data(), static_cast<int>(text.size())) == 0) {
        return {};
    }
    return std::wstring{L".motedeck-"} + text.data() + L".tmp";
}

class WindowsArchiveTarget final : public ArchiveTarget {
public:
    WindowsArchiveTarget(DirectoryChain directory, std::wstring name, std::optional<FileIdentity> original)
        : directories_(std::move(directory)), name_(std::move(name)), original_(std::move(original))
    {
    }

    ~WindowsArchiveTarget() override
    {
        discard();
    }

    bool createTemporary() override
    {
        if (!directories_.verify()) {
            return false;
        }
        tempName_ = temporaryName();
        if (tempName_.empty()) {
            return false;
        }
        auto file = openFile(directories_.parent(), tempName_, FILE_WRITE_DATA | DELETE, CREATE_NEW, 0);
        temp_ = std::move(file.handle);
        if (file.status != PathStatus::Ready) {
            return false;
        }
        identity_ = std::move(file.identity);
        return true;
    }

    bool write(std::string_view bytes) override
    {
        return temp_ && writeFile(temp_.get(), bytes) == ERROR_SUCCESS;
    }

    bool flush() override
    {
        return temp_ && flushFile(temp_.get()) == ERROR_SUCCESS;
    }

    PublishStatus publish(const CancelFlag& stop) override
    {
        if (stop && stop->load(std::memory_order_acquire)) {
            return PublishStatus::Cancelled;
        }
        if (!temp_ || !directories_.verify()) {
            return PublishStatus::Failed;
        }
        const auto& directory = directories_.parent();
        const auto currentTemp = identifyFile(temp_.get(), false);
        if (!currentTemp || !sameFile(identity_, *currentTemp) || !stillNamed(directory, tempName_, temp_.get())) {
            return PublishStatus::Failed;
        }
        auto target = openFile(directory, name_, 0);
        if (!original_ && target.status != PathStatus::Missing) {
            return PublishStatus::Failed;
        }
        if (original_ && (target.status != PathStatus::Ready || !sameFile(*original_, target.identity)
                          || !sameStamp(original_->stamp, target.identity.stamp))) {
            return PublishStatus::Failed;
        }
        target.handle.reset();
        const auto outcome = renameFile(temp_.get(), directory, name_, original_.has_value(), stop);
        if (outcome.cancelled) {
            return PublishStatus::Cancelled;
        }
        if (outcome.error != ERROR_SUCCESS) {
            return PublishStatus::Failed;
        }
        temp_.reset();
        return PublishStatus::Published;
    }

    bool discard() noexcept override
    {
        if (!temp_) {
            return true;
        }
        const auto removed = deleteFile(temp_.get());
        if (!removed) {
            truncateFile(temp_.get(), 0);
        }
        temp_.reset();
        return removed;
    }

private:
    DirectoryChain directories_;
    std::wstring name_;
    std::optional<FileIdentity> original_;
    Handle temp_;
    FileIdentity identity_;
    std::wstring tempName_;
};

} // namespace

ArchiveDestination prepareArchive(const LogEnvironment& environment, const std::filesystem::path& target)
{
    auto destination = parseLocalPath(target);
    if (!destination || !detail::hasZipDestinationSyntax(target.native())) {
        return {DestinationStatus::Invalid, {}};
    }
    const auto root = environment.managedRoot();
    if (!root) {
        return {DestinationStatus::Unavailable, {}};
    }
    const auto managed = joinPath(root->root, *root, 0);
    if (insidePath(joinPath(destination->root, *destination, 0), managed)) {
        return {DestinationStatus::Invalid, {}};
    }
    auto name = std::move(destination->components.back());
    destination->components.pop_back();
    auto directory = pinDirectories(*destination, kNeverCreate);
    if (directory.status != PathStatus::Ready) {
        return {directory.status == PathStatus::Invalid ? DestinationStatus::Invalid : DestinationStatus::Unavailable, {}};
    }
    const auto managedRoot = pinDirectories(*root, kNeverCreate);
    if (managedRoot.status != PathStatus::Ready && managedRoot.status != PathStatus::Missing) {
        return {DestinationStatus::Unavailable, {}};
    }
    const auto canonicalManaged = joinPath(managedRoot.parent().identity.canonicalPath,
                                           *root, managedRoot.directories.size() - 1);
    const auto& parent = directory.parent();
    if (insidePath(childPath(parent.identity.canonicalPath, name), canonicalManaged)) {
        return {DestinationStatus::Invalid, {}};
    }
    if (managedRoot.status == PathStatus::Ready) {
        const auto& anchor = managedRoot.parent().identity.stamp;
        for (const auto& entry : directory.directories) {
            const auto& stamp = entry.identity.stamp;
            if (stamp.volume == anchor.volume && stamp.id == anchor.id) {
                return {DestinationStatus::Invalid, {}};
            }
        }
    }
    auto file = openFile(parent, name, 0);
    if (file.status != PathStatus::Ready && file.status != PathStatus::Missing) {
        return {file.status == PathStatus::Invalid ? DestinationStatus::Invalid : DestinationStatus::Unavailable, {}};
    }
    auto original = file.status == PathStatus::Ready ? std::optional{std::move(file.identity)} : std::nullopt;
    return {DestinationStatus::Ready,
            std::make_unique<WindowsArchiveTarget>(std::move(directory), std::move(name), std::move(original))};
}

} // namespace motedeck::windows::diagnostics_detail
