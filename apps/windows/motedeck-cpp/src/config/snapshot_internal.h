#pragma once

#include "config/document_codec.h"
#include "config/snapshot.h"

namespace motedeck::config::detail {

struct DeviceRow {
    EntityKey key;
    std::string profile;
};

struct Selection {
    std::vector<DeviceRow> devices;
    std::string savedActive;

    const DeviceRow* find(std::string_view key) const noexcept;
};

struct SnapshotState {
    DocumentSet documents;
    std::array<Json, 3> roots;
    Selection selection;
    SnapshotView view;
};

struct PreviewProjection {
    using Function = void (*)(const SnapshotState&, Preview&);
    std::array<Function, 3> stages;
};

PreviewProjection defaultPreviewProjection();
DecodeResult decodeWithPreviewProjection(const DocumentSet& documents, std::string_view profileId,
                                         const PreviewProjection& projection);

struct SnapshotAccess {
    static Snapshot make(std::shared_ptr<const SnapshotState> state);
    static const SnapshotState& get(const Snapshot& snapshot) noexcept;
};

const Json& root(const SnapshotState& snapshot, FileKind file);
const Json* record(const Json& document, std::string_view key);
std::optional<Issue> validateRecords(FileKind file, const Json& document);
std::variant<Selection, Issue> readSelection(const Json& settings);
DesktopView readDesktop(const Json& settings);
void projectSelection(const Selection& selection, std::vector<EntityKey>& available,
                      std::optional<EntityKey>& active);
bool isTargetProfile(std::string_view profile) noexcept;
Json serializeSelection(const Selection& selection);
bool isRecordField(FileKind file, std::string_view name);
void migrateRecords(Json& document, FileKind file, std::string_view previous, std::string_view next);
Json& writableBindingRecord(Json& root, std::string_view active, bool wasMissing);

std::optional<Issue> validateLibrary(const Json& root);
LibraryView readLibrary(const Json& root, bool preview = false);
void upgradeLibrary(Json& root);
MappingView projectMapping(const Json* row, bool defaults, bool preview = false);

} // namespace motedeck::config::detail
