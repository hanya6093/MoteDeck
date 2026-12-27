#include "config/snapshot_internal.h"

#include "core/remote_profile.h"

#include <algorithm>
#include <utility>

namespace motedeck::config {
namespace detail {

Snapshot SnapshotAccess::make(std::shared_ptr<const SnapshotState> state)
{
    return Snapshot(std::move(state));
}

const SnapshotState& SnapshotAccess::get(const Snapshot& snapshot) noexcept
{
    return *snapshot.state_;
}

const Json& root(const SnapshotState& snapshot, FileKind file)
{
    return snapshot.roots[static_cast<std::size_t>(file)];
}

namespace {

bool runtimeFields(const Json& rootNode)
{
    static constexpr std::array<std::string_view, 5> fields{
        "_remote_settings_owner", "_legacy_voice_trigger_mode", "_removed_voice_bindings",
        "_removed_windows_dictation", "_configuration_read_only"
    };
    return std::any_of(fields.begin(), fields.end(), [&rootNode](std::string_view field) {
        return rootNode.find(field) != nullptr;
    });
}

std::optional<Issue> validateRoot(FileKind file, const Json& node, bool missing)
{
    const auto invalid = Issue{file, Stage::Validate, Reason::InvalidDocument};
    if (forbiddenIdentity(node)) {
        return Issue{file, Stage::Validate, Reason::ForbiddenIdentity};
    }
    if (node.type != JsonType::Object) {
        return invalid;
    }
    const auto* versionNode = node.find("schema_version");
    if (versionNode || (file == FileKind::Profiles && !missing)) {
        if (!hasType(versionNode, JsonType::Integer)) {
            return invalid;
        }
        const auto version = integerValue(versionNode);
        const auto minimum = file == FileKind::Profiles ? 4 : 1;
        const auto maximum = file == FileKind::Profiles ? 6 : 18;
        if (!version || *version < minimum || *version > maximum) {
            return Issue{file, Stage::Validate, Reason::UnsupportedVersion};
        }
    }
    if (runtimeFields(node)
        || (file == FileKind::Bindings && (node.find("remote_selection") || node.find("selected_device_profile")))) {
        return invalid;
    }
    return std::nullopt;
}

struct DecodeSlot {
    std::optional<Issue> issue;
    bool trustedRoot = false;
};

DecodeSlot decodeSlot(SnapshotState& state, FileKind file)
{
    auto parsed = parse(file, state.documents[file]);
    if (const auto* issue = std::get_if<Issue>(&parsed)) {
        return {*issue, false};
    }
    auto& node = state.roots[static_cast<std::size_t>(file)];
    node = std::move(std::get<Json>(parsed));
    try {
        const bool missing = std::holds_alternative<Missing>(state.documents[file]);
        if (const auto issue = validateRoot(file, node, missing)) {
            return {issue, false};
        }
        if (file == FileKind::Profiles) {
            return {missing ? std::nullopt : validateLibrary(node), true};
        }
        if (file == FileKind::Settings) {
            auto selection = readSelection(node);
            const auto* selectionIssue = std::get_if<Issue>(&selection);
            if (selectionIssue && selectionIssue->stage == Stage::Validate) {
                return {*selectionIssue, true};
            }
            const auto recordsIssue = validateRecords(file, node);
            if (!selectionIssue) {
                state.selection = std::move(std::get<Selection>(selection));
            }
            return {recordsIssue ? recordsIssue : (selectionIssue ? std::optional<Issue>(*selectionIssue)
                                                                  : std::nullopt), true};
        }
        return {validateRecords(file, node), true};
    } catch (const std::bad_alloc&) {
        return {Issue{file, Stage::Validate, Reason::Capacity}, false};
    } catch (const Reason reason) {
        return {Issue{file, Stage::Validate, reason}, false};
    }
}

void projectPreviewSettings(const SnapshotState& state, Preview& preview)
{
    preview.desktop = readDesktop(root(state, FileKind::Settings));
    projectSelection(state.selection, preview.available, preview.active);
}

void projectPreviewBindings(const SnapshotState& state, Preview& preview)
{
    if (const auto* row = record(root(state, FileKind::Bindings), preview.active->text)) {
        preview.entityMapping = projectMapping(row, false, true);
    }
}

void projectPreviewLibrary(const SnapshotState& state, Preview& preview)
{
    preview.library = readLibrary(root(state, FileKind::Profiles), true);
}

bool shouldProject(FileKind file, const DecodeSlot& check, const Preview& partial)
{
    switch (file) {
    case FileKind::Settings: return check.trustedRoot;
    case FileKind::Bindings: return check.trustedRoot && partial.active.has_value();
    case FileKind::Profiles: return !check.issue;
    }
    return false;
}

void insertPreviewIssue(std::vector<Issue>& issues, FileKind file, Reason reason)
{
    const auto next = std::lower_bound(issues.begin(), issues.end(), file,
        [](const Issue& issue, FileKind source) { return *issue.file < source; });
    if (next == issues.end() || next->file != file) {
        issues.insert(next, Issue{file, Stage::Project, reason});
    }
}

void fillPreview(const SnapshotState& state, const std::array<DecodeSlot, 3>& checks,
                 const PreviewProjection& projection, LoadFailure& failure)
{
    Preview working;
    for (const auto file : kInputOrder) {
        const auto index = static_cast<std::size_t>(file);
        if (!shouldProject(file, checks[index], working)) {
            continue;
        }
        try {
            projection.stages[index](state, working);
        } catch (const std::bad_alloc&) {
            insertPreviewIssue(failure.issues, file, Reason::Capacity);
            return;
        } catch (const Reason reason) {
            insertPreviewIssue(failure.issues, file, reason);
            return;
        }
    }
    failure.preview = std::move(working);
}

} // namespace

PreviewProjection defaultPreviewProjection()
{
    return {{projectPreviewSettings, projectPreviewBindings, projectPreviewLibrary}};
}

} // namespace detail

Snapshot::Snapshot(std::shared_ptr<const detail::SnapshotState> state) noexcept
    : state_(std::move(state))
{
}

const SnapshotView& Snapshot::view() const noexcept
{
    return state_->view;
}

DecodeResult detail::decodeWithPreviewProjection(const DocumentSet& documents, std::string_view profileId,
                                                  const PreviewProjection& projection)
{
    using namespace detail;
    if (!isTargetProfile(profileId)) {
        return LoadFailure{{}, {Issue{std::nullopt, Stage::Validate, Reason::ProfileMismatch}}};
    }
    std::shared_ptr<SnapshotState> state;
    std::optional<FileKind> currentFile;
    Stage currentStage = Stage::Read;
    try {
        state = std::make_shared<SnapshotState>();
        for (const auto file : kInputOrder) {
            currentFile = file;
            const auto* present = std::get_if<Present>(&documents[file]);
            state->documents[file] = present && present->bytes.size() > byteLimit(file)
                ? FileImage(TooLarge{}) : documents[file];
        }
        std::array<DecodeSlot, 3> checks;
        LoadFailure failure;
        failure.issues.reserve(kInputOrder.size());
        for (const auto file : kInputOrder) {
            currentFile = file;
            currentStage = Stage::Decode;
            auto& slot = checks[static_cast<std::size_t>(file)];
            slot = decodeSlot(*state, file);
            if (slot.issue) {
                failure.issues.push_back(*slot.issue);
            }
        }
        currentStage = Stage::Project;
        if (!failure.issues.empty()) {
            fillPreview(*state, checks, projection, failure);
            return failure;
        }
        currentFile = FileKind::Settings;
        auto& view = state->view;
        view.profileId = kRemoteProfileId;
        view.desktop = readDesktop(root(*state, FileKind::Settings));
        projectSelection(state->selection, view.available, view.active);
        currentFile = FileKind::Bindings;
        if (view.active) {
            view.entityMapping = projectMapping(record(root(*state, FileKind::Bindings), view.active->text), true);
        }
        view.profileTemplate = projectMapping(nullptr, true);
        currentFile = FileKind::Profiles;
        view.library = readLibrary(root(*state, FileKind::Profiles));
        return SnapshotAccess::make(std::move(state));
    } catch (const std::bad_alloc&) {
        return LoadFailure{{}, {Issue{currentFile, currentStage, Reason::Capacity}}};
    } catch (const Reason reason) {
        return LoadFailure{{}, {Issue{currentFile, currentStage, reason}}};
    }
}

DecodeResult decode(const DocumentSet& documents, std::string_view profileId)
{
    return detail::decodeWithPreviewProjection(documents, profileId, detail::defaultPreviewProjection());
}

} // namespace motedeck::config
