#include "config/changes.h"

#include "config/candidate_verification.h"
#include "config/mapping_internal.h"
#include "config/snapshot_internal.h"

#include <algorithm>
#include <set>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace motedeck::config {
namespace {

using namespace detail;
using Roots = std::array<std::optional<Json>, 3>;

struct FailureLocation {
    std::optional<FileKind> file;
    Stage stage = Stage::Merge;
};

struct OperationTarget {
    FileKind file = FileKind::Settings;
    std::string owner;
    std::string_view field;
    std::string_view button;
    Gesture gesture = Gesture::SingleClick;
    bool note = false;

    bool operator<(const OperationTarget& other) const
    {
        return std::tie(file, owner, field, button, gesture, note)
            < std::tie(other.file, other.owner, other.field, other.button, other.gesture, other.note);
    }
};

struct Edit {
    OperationTarget target;
    const FieldChange* request = nullptr;
    const Json* previous = nullptr;
    bool locked = false;
    bool newVoice = false;
    bool mandatory = false;
    std::optional<Json> value;
    bool changes = false;
};

std::string_view desktopName(DesktopField field)
{
    switch (field) {
    case DesktopField::LaunchBridgeOnAppStart: return "launch_bridge_on_app_start";
    case DesktopField::DiagnosticTraceEnabled: return "diagnostic_trace_enabled";
    case DesktopField::CloseBehavior: return "close_behavior";
    case DesktopField::BrandIconMode: return "brand_icon_mode";
    case DesktopField::OpenMexiaAutoConnect: return "openmexia_auto_connect";
    }
    return {};
}

Json desktopValue(const SetDesktop& edit)
{
    const auto& value = edit.value;
    switch (edit.field) {
    case DesktopField::LaunchBridgeOnAppStart: case DesktopField::DiagnosticTraceEnabled:
    case DesktopField::OpenMexiaAutoConnect:
        if (const auto* on = std::get_if<bool>(&value)) {
            return boolean(*on);
        }
        break;
    case DesktopField::CloseBehavior:
        if (const auto* choice = std::get_if<CloseBehavior>(&value)) {
            switch (*choice) {
            case CloseBehavior::HideToTray: return string("hide_to_tray");
            case CloseBehavior::Quit: return string("quit");
            }
        }
        break;
    case DesktopField::BrandIconMode:
        if (const auto* mode = std::get_if<int>(&value); mode && (*mode == 0 || *mode == 1)) {
            return integer(*mode);
        }
        break;
    }
    throw Reason::InvalidChange;
}

const Json* findProfile(const Json& document, std::string_view owner)
{
    if (const auto* profiles = document.find("profiles")) {
        for (const auto& profile : profiles->children) {
            const auto id = canonicalUuid(profile.find("id")->text);
            if (id && *id == owner) {
                return &profile;
            }
        }
    }
    return nullptr;
}

const MappingTarget& mappingTarget(const FieldChange& change)
{
    if (const auto* action = std::get_if<SetAction>(&change)) {
        return action->target;
    }
    if (const auto* action = std::get_if<ClearAction>(&change)) {
        return action->target;
    }
    if (const auto* note = std::get_if<SetNote>(&change)) {
        return note->target;
    }
    return std::get<ClearNote>(change).target;
}

Edit locate(const SnapshotState& state, const FieldChange& request, FailureLocation& location)
{
    Edit edit;
    edit.request = &request;
    if (const auto* desktop = std::get_if<SetDesktop>(&request)) {
        location.file = FileKind::Settings;
        edit.target.field = desktopName(desktop->field);
        if (edit.target.field.empty()) {
            throw Reason::InvalidChange;
        }
        edit.previous = root(state, FileKind::Settings).find(edit.target.field);
        return edit;
    }

    const auto& target = mappingTarget(request);
    const auto* profile = std::get_if<ProfileUuid>(&target.owner);
    edit.target.file = profile ? FileKind::Profiles : FileKind::Bindings;
    location.file = edit.target.file;
    if (!state.view.active || !validGesture(target.gesture)
        || (!ordinaryButton(target.button.text) && target.button.text != "mic")) {
        throw Reason::InvalidChange;
    }
    edit.target.button = target.button.text;
    edit.target.gesture = target.gesture;
    edit.target.note = std::holds_alternative<SetNote>(request) || std::holds_alternative<ClearNote>(request);
    const Json* mapping = nullptr;
    if (profile) {
        edit.target.owner = profile->text;
        const auto* row = findProfile(root(state, FileKind::Profiles), profile->text);
        if (!row) {
            throw Reason::InvalidChange;
        }
        mapping = row->find("mapping");
        edit.mandatory = row->find("scope")->text == "global" && !edit.target.note
            && target.gesture == Gesture::SingleClick;
    } else {
        mapping = record(root(state, FileKind::Bindings), state.view.active->text);
    }
    if (target.button.text == "mic") {
        edit.locked = true;
        return edit;
    }
    if (const auto* action = std::get_if<SetAction>(&request)) {
        edit.newVoice = isUtf8(action->action.kind) && voiceKind(action->action.kind);
    }
    const auto cell = projectCell(mapping, target.button.text, target.gesture, false);
    edit.locked = cell.actionState == ActionState::VoiceReserved;
    if (edit.target.note) {
        edit.target.field = "display_notes";
        edit.previous = storedNote(mapping, target.button.text, target.gesture);
        edit.locked = edit.locked || cell.noteState == NoteState::Invalid;
    } else {
        edit.target.field = target.gesture == Gesture::SingleClick ? "bindings" : "secondary_bindings";
        edit.previous = storedAction(mapping, target.button.text, target.gesture);
        edit.locked = edit.locked || cell.actionState == ActionState::Invalid;
    }
    return edit;
}

Json orderedReplacement(const Json* previous, Json value)
{
    if (!previous || previous->type != value.type || !value.original.empty()) {
        return value;
    }
    if (equal(*previous, value)) {
        return *previous;
    }
    if (value.type == JsonType::Object) {
        auto ordered = object();
        for (const auto& child : previous->children) {
            if (const auto* replacement = value.find(child.name)) {
                auto retained = orderedReplacement(&child, *replacement);
                retained.name = child.name;
                retained.originalName = child.originalName;
                ordered.set(child.name, std::move(retained));
            }
        }
        for (auto& child : value.children) {
            if (!previous->find(child.name)) {
                const auto name = child.name;
                ordered.set(name, std::move(child));
            }
        }
        return ordered;
    }
    if (value.type == JsonType::Array) {
        for (std::size_t index = 0; index < value.children.size() && index < previous->children.size(); ++index) {
            value.children[index] = orderedReplacement(&previous->children[index], std::move(value.children[index]));
        }
    }
    return value;
}

// The encoder supplies the canonical order for other new fields. The top-level
// backend is applied here, after validation, so place a new one in its own slot.
void placeBackendMember(Json& action)
{
    const auto backend = std::find_if(action.children.begin(), action.children.end(), [](const Json& member) {
        return member.name == "inject_mode";
    });
    if (backend == action.children.end()) {
        return;
    }
    const auto position = std::find_if(action.children.begin(), backend, [](const Json& member) {
        return member.name != "kind" && member.name != "keys" && member.name != "uri";
    });
    std::rotate(position, backend, backend + 1);
}

Json actionValue(const Edit& edit, const SetAction& change)
{
    if (change.action.injectMode) {
        throw Reason::InvalidChange;
    }
    auto value = encodeNewAction(change.action);
    if (!validateAction(value, edit.target.gesture, ActionContext::NewAction)) {
        throw Reason::InvalidChange;
    }
    const auto* previousMode = edit.previous ? edit.previous->find("inject_mode") : nullptr;
    if (!change.injectMode) {
        if (previousMode) {
            value.set("inject_mode", *previousMode);
        }
    } else {
        const auto& mode = *change.injectMode;
        if (!validMode(mode)) {
            throw Reason::InvalidChange;
        }
        if (storedMode(previousMode) == mode) {
            value.set("inject_mode", *previousMode);
        } else if (mode != "sendinput") {
            value.set("inject_mode", string(mode));
        }
    }
    placeBackendMember(value);
    return value;
}

void planValue(Edit& edit)
{
    if (const auto* desktop = std::get_if<SetDesktop>(edit.request)) {
        edit.value = desktopValue(*desktop);
    } else if (const auto* action = std::get_if<SetAction>(edit.request)) {
        edit.value = actionValue(edit, *action);
    } else if (const auto* note = std::get_if<SetNote>(edit.request)) {
        if (!isUtf8(note->note)
            || (edit.target.file == FileKind::Profiles && characterCount(note->note) > 256)) {
            throw Reason::InvalidChange;
        }
        edit.value = string(note->note);
    } else if (edit.mandatory) {
        throw Reason::InvalidChange;
    }
    if (edit.value) {
        edit.changes = !edit.previous || !equal(*edit.previous, *edit.value);
        if (edit.changes) {
            edit.value = orderedReplacement(edit.previous, std::move(*edit.value));
        }
    } else {
        edit.changes = edit.previous != nullptr;
    }
}

Json& writableRoot(Roots& roots, const SnapshotState& state, FileKind file)
{
    auto& candidate = roots[static_cast<std::size_t>(file)];
    if (!candidate) {
        candidate = root(state, file);
    }
    return *candidate;
}

Json& writableMapping(Roots& roots, const SnapshotState& state, const OperationTarget& target)
{
    auto& candidate = writableRoot(roots, state, target.file);
    if (target.file == FileKind::Bindings) {
        const bool missing = std::holds_alternative<Missing>(state.documents[target.file]);
        return writableBindingRecord(candidate, state.view.active->text, missing);
    }
    auto* profiles = candidate.edit("profiles");
    profiles->original = {};
    for (auto& row : profiles->children) {
        const auto id = canonicalUuid(row.find("id")->text);
        if (id && *id == target.owner) {
            return *row.edit("mapping");
        }
    }
    throw Reason::VerificationFailed;
}

void applyEdit(Roots& roots, const SnapshotState& state, Edit& edit)
{
    const auto& target = edit.target;
    if (target.file == FileKind::Settings) {
        writableRoot(roots, state, target.file).set(target.field, std::move(*edit.value));
        return;
    }
    auto& mapping = writableMapping(roots, state, target);
    auto& container = mapping.ensureObject(target.field);
    if (target.field == "bindings") {
        if (edit.value) {
            container.set(target.button, std::move(*edit.value));
        } else {
            container.erase(target.button);
        }
        return;
    }
    if (edit.value) {
        container.ensureObject(target.button).set(gestureName(target.gesture), std::move(*edit.value));
    } else {
        auto* row = container.edit(target.button);
        if (row->erase(gestureName(target.gesture)) && row->children.empty()) {
            container.erase(target.button);
        }
    }
}

using MemberIndex = std::unordered_map<std::string_view, std::size_t>;

MemberIndex indexMembers(const Json* node)
{
    MemberIndex index;
    if (node && node->type == JsonType::Object) {
        index.reserve(node->children.size());
        for (std::size_t member = 0; member < node->children.size(); ++member) {
            index.emplace(node->children[member].name, member);
        }
    }
    return index;
}

std::size_t fieldRank(std::string_view field, std::initializer_list<std::string_view> known)
{
    return static_cast<std::size_t>(std::find(known.begin(), known.end(), field) - known.begin());
}

void orderMembers(Json& value, const MemberIndex& previous,
                  std::initializer_list<std::string_view> newFields, bool alphabetical)
{
    const auto rank = [&previous](std::string_view name) {
        const auto match = previous.find(name);
        return match == previous.end() ? previous.size() : match->second;
    };
    std::stable_sort(value.children.begin(), value.children.end(),
        [rank, previousSize = previous.size(), newFields, alphabetical](const Json& left, const Json& right) {
            const auto leftRank = rank(left.name);
            const auto rightRank = rank(right.name);
            if (leftRank != rightRank) {
                return leftRank < rightRank;
            }
            if (leftRank != previousSize) {
                return false;
            }
            if (alphabetical) {
                return left.name < right.name;
            }
            return fieldRank(left.name, newFields) < fieldRank(right.name, newFields);
        });
}

void normalizeOrder(const Json* previous, Json& value)
{
    if (!value.original.empty()) {
        return;
    }
    if (value.type == JsonType::Array) {
        for (std::size_t index = 0; index < value.children.size(); ++index) {
            const auto* oldChild = previous && previous->type == JsonType::Array
                && index < previous->children.size() ? &previous->children[index] : nullptr;
            normalizeOrder(oldChild, value.children[index]);
        }
        return;
    }
    if (value.type != JsonType::Object) {
        return;
    }
    const auto oldMembers = indexMembers(previous);
    if (value.name == "bindings" || value.name == "secondary_bindings"
        || value.name == "display_notes" || value.name == "records") {
        orderMembers(value, oldMembers, {}, true);
    } else if (ordinaryButton(value.name)) {
        orderMembers(value, oldMembers, {"single_click", "double_click", "long_press"}, false);
    } else if (validEntityKey(value.name)
               && (previous || std::none_of(value.children.begin(), value.children.end(),
                   [](const Json& child) { return !child.originalName.empty(); }))) {
        orderMembers(value, oldMembers,
                     {"bindings", "secondary_bindings", "combo_bindings", "display_notes", "physical_bindings"}, false);
    }
    for (auto& child : value.children) {
        const auto oldChild = oldMembers.find(child.name);
        const auto* old = oldChild == oldMembers.end() ? nullptr : &previous->children[oldChild->second];
        if (old) {
            child.originalName = old->originalName;
        }
        if (child.original.empty()) {
            normalizeOrder(old, child);
        }
    }
}

std::vector<Edit> planFields(const SnapshotState& state, const std::vector<FieldChange>& requests,
                             FailureLocation& location)
{
    std::set<OperationTarget> targets;
    std::vector<Edit> edits;
    for (const auto& request : requests) {
        auto edit = locate(state, request, location);
        if (!targets.insert(edit.target).second) {
            throw Reason::InvalidChange;
        }
        edits.push_back(std::move(edit));
    }
    for (const auto& edit : edits) {
        if (edit.locked || edit.newVoice) {
            location.file = edit.target.file;
            throw Reason::ProtectedField;
        }
    }
    for (auto& edit : edits) {
        location.file = edit.target.file;
        planValue(edit);
    }
    return edits;
}

void applyFields(Roots& roots, const SnapshotState& state, std::vector<Edit>& edits, FailureLocation& location)
{
    for (auto& edit : edits) {
        if (edit.changes) {
            location.file = edit.target.file;
            applyEdit(roots, state, edit);
        }
    }
}

void writeSelection(Json& settings, const Selection& selection)
{
    auto replacement = serializeSelection(selection);
    const auto* previous = settings.find("remote_selection");
    if (previous && previous->type == JsonType::Object) {
        const auto* oldDevices = previous->find("devices");
        auto* devices = replacement.edit("devices");
        for (auto& row : devices->children) {
            for (const auto& oldRow : oldDevices->children) {
                if (oldRow.find("key")->text == row.find("key")->text) {
                    row = oldRow;
                    break;
                }
            }
        }
    }
    settings.set("remote_selection", orderedReplacement(previous, std::move(replacement)));
}

Selection planSelection(const SnapshotState& state, const SelectionChange& change, FailureLocation& location)
{
    location.file = FileKind::Settings;
    auto expected = state.selection;
    const auto previous = expected.savedActive;
    if (const auto* select = std::get_if<Select>(&change)) {
        if (!isTargetProfile(select->profile)) {
            throw Reason::ProfileMismatch;
        }
        const auto& key = select->key.text;
        if (!validEntityKey(key) || key == kSimulationKey) {
            throw Reason::InvalidSelection;
        }
        if (const auto* row = expected.find(key)) {
            if (!isTargetProfile(row->profile)) {
                throw Reason::ProfileMismatch;
            }
        } else {
            if (expected.devices.size() >= kMaximumRecords) {
                throw Reason::Capacity;
            }
            expected.devices.push_back({select->key, select->profile});
        }
        expected.savedActive = key;
    } else {
        const auto& key = std::get<Remove>(change).key.text;
        const auto* row = expected.find(key);
        if (!row || !isTargetProfile(row->profile) || key == kSimulationKey) {
            throw Reason::InvalidSelection;
        }
        expected.devices.erase(expected.devices.begin() + (row - expected.devices.data()));
        if (previous == key) {
            expected.savedActive.clear();
        }
    }
    return expected;
}

void applySelection(Roots& roots, const SnapshotState& state, const Selection& expected, FailureLocation& location)
{
    location.file = FileKind::Settings;
    const auto& previous = state.selection.savedActive;
    auto& settings = writableRoot(roots, state, FileKind::Settings);
    writeSelection(settings, expected);
    if (expected.savedActive != previous) {
        settings.erase("selected_device_profile");
        const auto& next = expected.savedActive;
        migrateRecords(settings, FileKind::Settings, previous, next);
        if (!next.empty() || !std::holds_alternative<Missing>(state.documents[FileKind::Bindings])) {
            location.file = FileKind::Bindings;
            auto& bindings = writableRoot(roots, state, FileKind::Bindings);
            migrateRecords(bindings, FileKind::Bindings, previous, next);
        }
    }
}

void expectVersion(ExpectedNode& expected, FileKind file, const Json& rootNode)
{
    expected.member("schema_version").replacement = integer(file == FileKind::Profiles ? 6 : 18);
    if (file == FileKind::Settings) {
        expected.newFieldOrder = {"schema_version", "remote_selection", "remote_settings",
            "launch_bridge_on_app_start", "diagnostic_trace_enabled", "close_behavior",
            "brand_icon_mode", "openmexia_auto_connect"};
    } else if (file == FileKind::Bindings) {
        expected.newFieldOrder = {"schema_version", "remote_settings", "bindings", "secondary_bindings",
            "combo_bindings", "display_notes", "physical_bindings"};
    }
    if (file != FileKind::Profiles) {
        return;
    }
    const auto version = integerValue(rootNode.find("schema_version"));
    if (version == 6) {
        return;
    }
    const auto& profiles = rootNode.find("profiles")->children;
    for (std::size_t index = 0; index < profiles.size(); ++index) {
        auto& row = expected.member("profiles").entries[index];
        row.newFieldOrder = {"voice_input_source", "voice_local_input_device", "voice_keys"};
        if (version == 4) {
            row.member("voice_input_source").replacement = string("remote");
            row.member("voice_local_input_device").replacement = string("");
        }
        row.member("voice_keys").replacement = array();
    }
}

void expectField(ExpectedChange& expected, const SnapshotState& state, const Edit& edit)
{
    const auto& target = edit.target;
    const auto& before = root(state, target.file);
    auto* parent = &expected.root(target.file);
    expectVersion(*parent, target.file, before);
    if (target.file == FileKind::Bindings) {
        const auto* wrapper = before.find("remote_settings");
        if (wrapper || std::holds_alternative<Missing>(state.documents[target.file])) {
            auto& parentWrapper = parent->member("remote_settings");
            if (!wrapper) {
                parentWrapper.newFieldOrder = {"schema", "records", "unassigned"};
                parentWrapper.member("schema").replacement = integer(1);
                parentWrapper.member("unassigned").replacement = object();
            }
            parent = &parentWrapper.member("records").member(state.view.active->text);
            parent->newFieldOrder = {"bindings", "secondary_bindings", "combo_bindings",
                                     "display_notes", "physical_bindings"};
        }
    } else if (target.file == FileKind::Profiles) {
        const auto& rows = before.find("profiles")->children;
        const auto* row = findProfile(before, target.owner);
        const auto index = static_cast<std::size_t>(row - rows.data());
        parent = &parent->member("profiles").entries[index].member("mapping");
    }
    auto* destination = &parent->member(target.field);
    if (target.file != FileKind::Settings) {
        destination = &destination->member(target.button);
        if (target.field != "bindings") {
            destination->newFieldOrder = {"single_click", "double_click", "long_press"};
            if (!edit.value) {
                destination->pruneEmpty = true;
            }
            destination = &destination->member(gestureName(target.gesture));
        }
    }
    destination->removed = !edit.value;
    destination->replacement = edit.value;
}

void expectMigration(ExpectedChange& expected, const SnapshotState& state, FileKind file)
{
    const auto& previous = state.selection.savedActive;
    const auto& next = expected.selection.savedActive;
    const auto& before = root(state, file);
    if (const auto* wrapper = before.find("remote_settings")) {
        const auto* records = wrapper->find("records");
        if (!next.empty() && !records->find(next)) {
            auto& changes = expected.root(file);
            expectVersion(changes, file, before);
            changes.member("remote_settings").member("records").member(next).replacement = object();
        }
        return;
    }
    auto migrated = object();
    for (const auto& member : before.children) {
        if (isRecordField(file, member.name)) {
            migrated.set(member.name, member);
        }
    }
    if (migrated.children.empty() && next.empty()) {
        return;
    }
    auto& changes = expected.root(file);
    expectVersion(changes, file, before);
    for (const auto& member : migrated.children) {
        changes.member(member.name).removed = true;
    }
    auto& wrapper = changes.member("remote_settings");
    wrapper.newFieldOrder = {"schema", "records", "unassigned"};
    wrapper.member("schema").replacement = integer(1);
    auto& records = wrapper.member("records");
    if (!previous.empty() && !migrated.children.empty()) {
        records.member(previous).replacement = std::move(migrated);
    }
    if (!next.empty()) {
        records.member(next).replacement = object();
    }
    if (records.members.empty()) {
        records.replacement = object();
    }
    wrapper.member("unassigned").replacement = previous.empty() ? std::move(migrated) : object();
}

void expectSelection(ExpectedChange& expected, const SnapshotState& state)
{
    const auto& before = root(state, FileKind::Settings);
    auto& changes = expected.root(FileKind::Settings);
    expectVersion(changes, FileKind::Settings, before);
    auto& selection = changes.member("remote_selection");
    const auto* old = before.find("remote_selection");
    if (!hasType(old, JsonType::Object)) {
        selection.replacement = serializeSelection(expected.selection);
    } else {
        const auto& oldRows = old->find("devices")->children;
        auto rows = array();
        for (const auto& row : expected.selection.devices) {
            const auto match = std::find_if(oldRows.begin(), oldRows.end(), [&row](const Json& candidate) {
                return candidate.find("key")->text == row.key.text;
            });
            if (match != oldRows.end()) {
                rows.children.push_back(*match);
            } else {
                auto added = object();
                added.set("key", string(row.key.text));
                added.set("profile", string(row.profile));
                rows.children.push_back(std::move(added));
            }
        }
        if (!equal(*old->find("devices"), rows)) {
            selection.member("devices").replacement = std::move(rows);
        }
        if (expected.selection.savedActive != state.selection.savedActive) {
            selection.member("active").replacement = string(expected.selection.savedActive);
        }
    }
    if (expected.selection.savedActive != state.selection.savedActive) {
        changes.member("selected_device_profile").removed = true;
        for (const auto file : {FileKind::Settings, FileKind::Bindings}) {
            expectMigration(expected, state, file);
        }
    }
}

void finalizeExpectedOrder(ExpectedNode& node)
{
    for (auto& entry : node.members) {
        node.orderedMembers.push_back(entry.first);
        finalizeExpectedOrder(entry.second);
    }
    for (auto& item : node.entries) {
        finalizeExpectedOrder(item.second);
    }
    const auto rank = [&node](std::string_view field) {
        return std::find(node.newFieldOrder.begin(), node.newFieldOrder.end(), field);
    };
    std::stable_sort(node.orderedMembers.begin(), node.orderedMembers.end(),
        [rank](std::string_view left, std::string_view right) { return rank(left) < rank(right); });
}

struct MergePlan {
    ExpectedChange expectation;
    std::vector<Edit> edits;
    bool selection = false;
};

MergePlan makePlan(const SnapshotState& state, const ChangeSet& changes, FailureLocation& location)
{
    if (!isTargetProfile(changes.profileId)) {
        throw Reason::ProfileMismatch;
    }
    if (changes.expectedActive != state.view.active) {
        throw Reason::OwnerMismatch;
    }
    MergePlan plan;
    if (const auto* selection = std::get_if<SelectionChange>(&changes.operations)) {
        plan.expectation.selection = planSelection(state, *selection, location);
        plan.selection = !sameSelection(state.selection, plan.expectation.selection);
        if (plan.selection) {
            expectSelection(plan.expectation, state);
        }
    } else if (const auto* fields = std::get_if<std::vector<FieldChange>>(&changes.operations)) {
        plan.expectation.selection = state.selection;
        plan.edits = planFields(state, *fields, location);
        for (const auto& edit : plan.edits) {
            if (edit.changes) {
                location.file = edit.target.file;
                expectField(plan.expectation, state, edit);
            }
        }
    } else {
        throw Reason::InvalidChange;
    }
    for (auto& node : plan.expectation.roots) {
        if (node) {
            finalizeExpectedOrder(*node);
        }
    }
    return plan;
}

void finalizeTree(FileKind file, Json& candidate, const Json& previous)
{
    if (file == FileKind::Profiles) {
        upgradeLibrary(candidate);
    } else {
        candidate.set("schema_version", integer(18));
        if (file == FileKind::Settings) {
            orderMembers(candidate, indexMembers(&previous), {"schema_version", "remote_selection", "remote_settings",
                "launch_bridge_on_app_start", "diagnostic_trace_enabled", "close_behavior",
                "brand_icon_mode", "openmexia_auto_connect"}, false);
        } else {
            orderMembers(candidate, indexMembers(&previous), {"schema_version", "remote_settings", "bindings",
                "secondary_bindings", "combo_bindings", "display_notes", "physical_bindings"}, false);
        }
    }
    normalizeOrder(&previous, candidate);
}

PrepareResult verify(Roots& roots, const SnapshotState& state, const ExpectedChange& expected,
                     FailureLocation& location)
{
    std::vector<Candidate> candidates;
    for (const auto file : kCandidateOrder) {
        location.file = file;
        auto& candidate = roots[static_cast<std::size_t>(file)];
        const auto& previous = root(state, file);
        if (!candidate || equal(previous, *candidate)) {
            candidate.reset();
            continue;
        }
        finalizeTree(file, *candidate, previous);
        const auto* original = std::get_if<Present>(&state.documents[file]);
        auto bytes = encode(file, *candidate, original && hasBom(original->bytes));
        candidates.push_back({file, std::move(bytes)});
    }
    location.stage = Stage::Verify;
    location.file.reset();
    DocumentSet documents = state.documents;
    for (const auto& candidate : candidates) {
        documents[candidate.file] = Present{candidate.bytes};
    }
    const auto decoded = decode(documents, state.view.profileId);
    if (const auto* failure = std::get_if<LoadFailure>(&decoded)) {
        const auto& issue = failure->issues.front();
        if (issue.reason == Reason::Capacity) {
            return Issue{issue.file, Stage::Merge, Reason::Capacity};
        }
        return Issue{issue.file, Stage::Verify, Reason::VerificationFailed};
    }
    const auto& confirmed = SnapshotAccess::get(std::get<Snapshot>(decoded));
    for (const auto file : kInputOrder) {
        location.file = file;
        const auto& candidate = roots[static_cast<std::size_t>(file)];
        if (!equal(candidate ? *candidate : root(state, file), root(confirmed, file))) {
            return Issue{file, Stage::Verify, Reason::VerificationFailed};
        }
    }
    if (const auto issue = verifyAgainstOriginal(state, expected, confirmed, candidates)) {
        return *issue;
    }
    return Prepared{std::move(candidates), confirmed.view};
}

} // namespace

std::variant<detail::ExpectedChange, Issue> detail::planExpectation(const Snapshot& original,
                                                                     const ChangeSet& request)
{
    FailureLocation location;
    try {
        return makePlan(SnapshotAccess::get(original), request, location).expectation;
    } catch (const Reason reason) {
        return Issue{location.file, location.stage, reason};
    } catch (const std::bad_alloc&) {
        return Issue{location.file, location.stage, Reason::Capacity};
    }
}

PrepareResult prepare(const Snapshot& snapshot, const ChangeSet& changes)
{
    const auto& state = SnapshotAccess::get(snapshot);
    FailureLocation location;
    try {
        auto plan = makePlan(state, changes, location);
        const auto& expected = plan.expectation;
        if (std::none_of(expected.roots.begin(), expected.roots.end(), [](const auto& root) { return root.has_value(); })) {
            return NoChange{};
        }
        Roots roots;
        if (plan.selection) {
            applySelection(roots, state, expected.selection, location);
        } else {
            applyFields(roots, state, plan.edits, location);
        }
        return verify(roots, state, expected, location);
    } catch (const Reason reason) {
        const auto stage = reason == Reason::VerificationFailed ? Stage::Verify : location.stage;
        return Issue{location.file, stage, reason};
    } catch (const std::bad_alloc&) {
        return Issue{location.file, location.stage, Reason::Capacity};
    }
}

} // namespace motedeck::config
