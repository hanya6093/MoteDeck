#pragma once

#include "config/entity_key.h"
#include "config/mapping_view.h"

#include <memory>

namespace motedeck::config {

enum class CloseBehavior { HideToTray, Quit };
enum class DesktopField {
    LaunchBridgeOnAppStart, DiagnosticTraceEnabled, CloseBehavior, BrandIconMode, OpenMexiaAutoConnect
};

template <typename T>
struct DesktopValue {
    T value{};
    Source source = Source::Default;
};

struct DesktopView {
    DesktopValue<bool> launchBridgeOnAppStart;
    DesktopValue<bool> diagnosticTraceEnabled;
    DesktopValue<CloseBehavior> closeBehavior;
    DesktopValue<int> brandIconMode;
    DesktopValue<bool> openMexiaAutoConnect;
};

struct LibraryView {
    std::string applied = "automatic";
    std::vector<ProfileView> profiles;
};

struct SnapshotView {
    std::string profileId;
    std::vector<EntityKey> available;
    std::optional<EntityKey> active;
    DesktopView desktop;
    std::optional<MappingView> entityMapping;
    MappingView profileTemplate;
    LibraryView library;
};

struct Preview {
    std::optional<DesktopView> desktop;
    std::vector<EntityKey> available;
    std::optional<EntityKey> active;
    std::optional<MappingView> entityMapping;
    std::optional<LibraryView> library;
};

struct LoadFailure {
    Preview preview;
    std::vector<Issue> issues;
};

namespace detail {
struct SnapshotState;
struct SnapshotAccess;
}

class Snapshot {
public:
    const SnapshotView& view() const noexcept;

private:
    explicit Snapshot(std::shared_ptr<const detail::SnapshotState> state) noexcept;
    std::shared_ptr<const detail::SnapshotState> state_;
    friend struct detail::SnapshotAccess;
};

using DecodeResult = std::variant<Snapshot, LoadFailure>;

DecodeResult decode(const DocumentSet& documents, std::string_view profileId);

} // namespace motedeck::config
