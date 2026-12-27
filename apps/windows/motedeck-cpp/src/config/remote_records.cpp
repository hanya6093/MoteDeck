#include "config/snapshot_internal.h"

#include "core/remote_profile.h"

#include <algorithm>
#include <set>
#include <utility>

namespace motedeck::config::detail {
namespace {

constexpr std::array<std::string_view, 11> kSettingsFields{
    "gain_db", "voice_hotkey", "voice_hotkeys", "output_endpoint_name", "output_endpoint_host_api",
    "remote_recording_limit_seconds", "voice_shortcut_enabled", "voice_trigger_mode",
    "voice_program", "voice_hotkeys_by_provider", "remote_recording_mode"
};

constexpr std::array<std::string_view, 5> kBindingsFields{
    "bindings", "secondary_bindings", "combo_bindings", "display_notes", "physical_bindings"
};

std::string_view fieldText(const Json& root, std::string_view key)
{
    const auto* node = root.find(key);
    return hasType(node, JsonType::String) ? std::string_view(node->text) : std::string_view{};
}

bool validLimit(const Json* value)
{
    if (!value) {
        return true;
    }
    constexpr int limits[] = {60, 120, 180, 300, 600};
    const auto number = integerValue(value);
    return number && std::find(std::begin(limits), std::end(limits), *number) != std::end(limits);
}

template <std::size_t N>
bool hasFlatFields(const Json& document, const std::array<std::string_view, N>& fields)
{
    return std::any_of(fields.begin(), fields.end(), [&document](std::string_view field) {
        return document.find(field) != nullptr;
    });
}

bool validRecord(FileKind file, const Json& row)
{
    if (row.type != JsonType::Object) {
        return false;
    }
    if (file == FileKind::Settings) {
        for (const auto& child : row.children) {
            if (std::find(kSettingsFields.begin(), kSettingsFields.end(), child.name) == kSettingsFields.end()) {
                return false;
            }
        }
        return validLimit(row.find("remote_recording_limit_seconds"));
    }
    for (const auto& child : row.children) {
        if (child.type != JsonType::Object
            || std::find(kBindingsFields.begin(), kBindingsFields.end(), child.name) == kBindingsFields.end()) {
            return false;
        }
    }
    return true;
}

bool validFlat(FileKind file, const Json& document)
{
    if (file == FileKind::Settings) {
        return validLimit(document.find("remote_recording_limit_seconds"));
    }
    for (const auto name : kBindingsFields) {
        const auto* field = document.find(name);
        if (field && field->type != JsonType::Object) {
            return false;
        }
    }
    return true;
}

std::optional<Issue> nestedVersion(FileKind file, const Json& wrapper)
{
    if (wrapper.type != JsonType::Object) {
        return std::nullopt;
    }
    const auto* version = wrapper.find("schema");
    if (!hasType(version, JsonType::Integer)) {
        return Issue{file, Stage::Validate, Reason::InvalidDocument};
    }
    if (integerValue(version) != 1) {
        return Issue{file, Stage::Validate, Reason::UnsupportedVersion};
    }
    return std::nullopt;
}

bool validRecordEnvelope(FileKind file, const Json& document, const Json& wrapper)
{
    return exactMembers(wrapper, {"schema", "records", "unassigned"})
        && integerValue(wrapper.find("schema")) == 1
        && hasType(wrapper.find("records"), JsonType::Object)
        && hasType(wrapper.find("unassigned"), JsonType::Object)
        && !(file == FileKind::Settings ? hasFlatFields(document, kSettingsFields)
                                       : hasFlatFields(document, kBindingsFields));
}

Json takeFlatFields(Json& document, FileKind file)
{
    auto fieldsObject = object();
    for (const auto& member : document.children) {
        if (isRecordField(file, member.name)) {
            fieldsObject.set(member.name, member);
        }
    }
    for (const auto& member : fieldsObject.children) {
        document.erase(member.name);
    }
    return fieldsObject;
}

DesktopValue<bool> legacySwitch(const Json& settings, std::string_view name)
{
    const auto* field = settings.find(name);
    return {field && truthy(*field), field ? Source::Stored : Source::Default};
}

Json createWrapper()
{
    auto wrapper = object();
    wrapper.set("schema", integer(1));
    wrapper.set("records", object());
    wrapper.set("unassigned", object());
    return wrapper;
}

void ensureRow(Json& records, std::string_view key)
{
    if (!records.find(key)) {
        if (records.children.size() >= kMaximumRecords) {
            throw Reason::Capacity;
        }
        records.set(key, object());
    }
}

} // namespace

const DeviceRow* Selection::find(std::string_view key) const noexcept
{
    for (const auto& row : devices) {
        if (row.key.text == key) {
            return &row;
        }
    }
    return nullptr;
}

bool isTargetProfile(std::string_view profile) noexcept
{
    return profile == kRemoteProfileId;
}

std::variant<Selection, Issue> readSelection(const Json& settings)
{
    const Issue invalid{FileKind::Settings, Stage::Validate, Reason::InvalidSelection};
    const auto* wrapper = settings.find("remote_selection");
    if (!wrapper || wrapper->type == JsonType::Null) {
        return Selection{};
    }
    if (const auto issue = nestedVersion(FileKind::Settings, *wrapper)) {
        return *issue;
    }
    if (!exactMembers(*wrapper, {"schema", "devices", "active"})) {
        return invalid;
    }
    const auto* devices = wrapper->find("devices");
    const auto* active = wrapper->find("active");
    if (!hasType(devices, JsonType::Array) || !hasType(active, JsonType::String)) {
        return invalid;
    }
    if (devices->children.size() > kMaximumRecords) {
        return Issue{FileKind::Settings, Stage::Validate, Reason::Capacity};
    }
    if (!active->text.empty() && !validEntityKey(active->text)) {
        return invalid;
    }
    Selection result;
    std::set<std::string_view> unique;
    for (const auto& row : devices->children) {
        const auto key = fieldText(row, "key");
        const auto profile = fieldText(row, "profile");
        if (!exactMembers(row, {"key", "profile"}) || !validEntityKey(key) || profile.empty()
            || !unique.insert(key).second) {
            return invalid;
        }
        result.devices.push_back({EntityKey{std::string(key)}, std::string(profile)});
    }
    result.savedActive = active->text;
    if (!result.savedActive.empty() && !result.find(result.savedActive)) {
        return Issue{FileKind::Settings, Stage::Project, Reason::InvalidSelection};
    }
    return result;
}

void projectSelection(const Selection& selection, std::vector<EntityKey>& available,
                      std::optional<EntityKey>& active)
{
    for (const auto& device : selection.devices) {
        if (isTargetProfile(device.profile) && device.key.text != kSimulationKey) {
            available.push_back(device.key);
            if (device.key.text == selection.savedActive) {
                active = device.key;
            }
        }
    }
}

const Json* record(const Json& document, std::string_view key)
{
    if (key.empty()) {
        return nullptr;
    }
    const auto* wrapper = document.find("remote_settings");
    if (!wrapper) {
        return validFlat(FileKind::Bindings, document) ? &document : nullptr;
    }
    if (!validRecordEnvelope(FileKind::Bindings, document, *wrapper)) {
        return nullptr;
    }
    const auto* records = wrapper->find("records");
    if (records->children.size() > kMaximumRecords
        || std::any_of(records->children.begin(), records->children.end(), [](const Json& row) {
            return !validEntityKey(row.name);
        })) {
        return nullptr;
    }
    const auto* row = records->find(key);
    return row && validRecord(FileKind::Bindings, *row) ? row : nullptr;
}

std::optional<Issue> validateRecords(FileKind file, const Json& document)
{
    const Issue invalid{file, Stage::Validate, Reason::InvalidDocument};
    const auto* wrapper = document.find("remote_settings");
    if (!wrapper) {
        return validFlat(file, document) ? std::nullopt : std::optional<Issue>(invalid);
    }
    if (const auto issue = nestedVersion(file, *wrapper)) {
        return issue;
    }
    if (!validRecordEnvelope(file, document, *wrapper)) {
        return invalid;
    }
    const auto* records = wrapper->find("records");
    if (records->children.size() > kMaximumRecords) {
        return Issue{file, Stage::Validate, Reason::Capacity};
    }
    if (!validRecord(file, *wrapper->find("unassigned"))) {
        return invalid;
    }
    for (const auto& row : records->children) {
        if (!validEntityKey(row.name) || !validRecord(file, row)) {
            return invalid;
        }
    }
    return std::nullopt;
}

DesktopView readDesktop(const Json& settings)
{
    DesktopView result;
    result.launchBridgeOnAppStart = legacySwitch(settings, "launch_bridge_on_app_start");
    result.diagnosticTraceEnabled = legacySwitch(settings, "diagnostic_trace_enabled");
    if (const auto* mode = settings.find("close_behavior")) {
        result.closeBehavior = {CloseBehavior::HideToTray, Source::Stored};
        if (hasType(mode, JsonType::String) && trimmed(mode->text) == "quit") {
            result.closeBehavior.value = CloseBehavior::Quit;
        }
    }
    if (const auto* brand = settings.find("brand_icon_mode")) {
        result.brandIconMode = {integerValue(brand) == 1 ? 1 : 0, Source::Stored};
    }
    if (const auto* connect = settings.find("openmexia_auto_connect")) {
        result.openMexiaAutoConnect = {connect->type == JsonType::Boolean && connect->text == "true",
                                      Source::Stored};
    }
    return result;
}

Json serializeSelection(const Selection& selection)
{
    auto wrapper = object();
    wrapper.set("schema", integer(1));
    auto devices = array();
    for (const auto& device : selection.devices) {
        auto row = object();
        row.set("key", string(device.key.text));
        row.set("profile", string(device.profile));
        devices.children.push_back(std::move(row));
    }
    wrapper.set("devices", std::move(devices));
    wrapper.set("active", string(selection.savedActive));
    return wrapper;
}

bool isRecordField(FileKind file, std::string_view name)
{
    if (file == FileKind::Settings) {
        return std::find(kSettingsFields.begin(), kSettingsFields.end(), name) != kSettingsFields.end();
    }
    return std::find(kBindingsFields.begin(), kBindingsFields.end(), name) != kBindingsFields.end();
}

void migrateRecords(Json& document, FileKind file, std::string_view previous, std::string_view next)
{
    if (!document.find("remote_settings")) {
        auto legacy = takeFlatFields(document, file);
        if (legacy.children.empty() && next.empty()) {
            return;
        }
        auto wrapper = createWrapper();
        if (previous.empty()) {
            wrapper.set("unassigned", std::move(legacy));
        } else if (!legacy.children.empty()) {
            wrapper.edit("records")->set(previous, std::move(legacy));
        }
        document.set("remote_settings", std::move(wrapper));
    }
    if (!next.empty()) {
        auto& records = *document.edit("remote_settings")->edit("records");
        ensureRow(records, next);
    }
}

Json& writableBindingRecord(Json& rootNode, std::string_view active, bool wasMissing)
{
    if (wasMissing && !rootNode.find("remote_settings")) {
        rootNode.set("remote_settings", createWrapper());
    }
    if (auto* wrapper = rootNode.edit("remote_settings")) {
        auto* records = wrapper->edit("records");
        ensureRow(*records, active);
        return *records->edit(active);
    }
    return rootNode;
}

} // namespace motedeck::config::detail
