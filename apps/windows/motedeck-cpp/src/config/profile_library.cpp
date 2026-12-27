#include "config/mapping_internal.h"
#include "config/snapshot_internal.h"

#include <set>
#include <utility>

namespace motedeck::config::detail {
namespace {

constexpr Issue kInvalid{FileKind::Profiles, Stage::Validate, Reason::InvalidDocument};
constexpr Issue kCapacity{FileKind::Profiles, Stage::Validate, Reason::Capacity};

bool supportedButton(std::string_view key)
{
    return key == "mic" || ordinaryButton(key);
}

std::optional<std::string> profileText(const Json* field, bool allowNull)
{
    if (allowNull && hasType(field, JsonType::Null)) {
        return std::string{};
    }
    if (!hasType(field, JsonType::String)) {
        return std::nullopt;
    }
    return trimmed(field->text);
}

bool validVoice(const Json* source, const Json* device)
{
    const auto value = profileText(source, false);
    const auto name = profileText(device, false);
    if (!value || !name || characterCount(*name) > 128 || hasControl(*name)) {
        return false;
    }
    const auto normalized = folded(*value);
    return normalized == "remote" || normalized == "local";
}

bool limitedText(const Json* field, std::size_t maximum)
{
    return hasType(field, JsonType::String) && characterCount(field->text) <= maximum;
}

bool voiceKeyFields(const Json& row)
{
    for (const auto& node : row.children) {
        const std::string_view field = node.name;
        if (field == "id" || field == "name" || field == "hotkey" || field == "source"
            || field == "device" || field == "enabled" || field == "plugin") {
            continue;
        }
        if (field == "short_press_resend" || field == "gain_auto" || field == "tsf_switch"
            || field == "tsf_profile" || field == "badge_text" || field == "badge_glyph"
            || field == "badge_color" || field == "badge_bg") {
            continue;
        }
        if (field == "gain_steps") {
            if (!legacyInteger(node)) {
                return false;
            }
        } else if (field == "plugin_mode") {
            if (!limitedText(&node, 64)) {
                return false;
            }
        } else {
            return false;
        }
    }
    return true;
}

bool validVoiceKeys(const Json& keys)
{
    std::set<int> seen;
    for (const auto& row : keys.children) {
        const auto* storedId = row.find("id");
        const auto id = storedId ? legacyInteger(*storedId) : std::nullopt;
        if (row.type != JsonType::Object || !id || *id < 1 || *id > 99 || !seen.insert(*id).second
            || !limitedText(row.find("name"), 64) || !limitedText(row.find("hotkey"), 128)
            || !limitedText(row.find("plugin"), 64) || !hasType(row.find("enabled"), JsonType::Boolean)
            || !validVoice(row.find("source"), row.find("device")) || !voiceKeyFields(row)) {
            return false;
        }
    }
    return true;
}

bool validMapping(const Json& mapping, bool global)
{
    if (!exactMembers(mapping, {"bindings", "secondary_bindings", "display_notes"})) {
        return false;
    }
    const auto* bindings = mapping.find("bindings");
    const auto* secondary = mapping.find("secondary_bindings");
    const auto* notes = mapping.find("display_notes");
    if (!hasType(bindings, JsonType::Object) || !hasType(secondary, JsonType::Object)
        || !hasType(notes, JsonType::Object) || (global && bindings->children.size() != 15u)) {
        return false;
    }
    for (const auto& action : bindings->children) {
        if (!supportedButton(action.name) || !validateAction(action, Gesture::SingleClick, ActionContext::StoredProfile)) {
            return false;
        }
    }
    for (const auto& row : secondary->children) {
        if (!supportedButton(row.name) || row.type != JsonType::Object) {
            return false;
        }
        for (const auto& action : row.children) {
            if (action.name != "double_click" && action.name != "long_press") {
                return false;
            }
            const auto gesture = action.name == "double_click" ? Gesture::DoubleClick : Gesture::LongPress;
            if (!validateAction(action, gesture, ActionContext::StoredProfile)) {
                return false;
            }
        }
    }
    for (const auto& row : notes->children) {
        if (!supportedButton(row.name) || row.type != JsonType::Object) {
            return false;
        }
        for (const auto& note : row.children) {
            if ((note.name != "single_click" && note.name != "double_click" && note.name != "long_press")
                || !limitedText(&note, 256)) {
                return false;
            }
        }
    }
    return true;
}

bool validMembers(const Json& row, int version)
{
    if (version == 4) {
        return exactMembers(row, {"id", "name", "scope", "process", "hotkey", "mapping"});
    }
    if (version == 5) {
        return exactMembers(row, {"id", "name", "scope", "process", "hotkey", "mapping",
                                  "voice_input_source", "voice_local_input_device"});
    }
    return exactMembers(row, {"id", "name", "scope", "process", "hotkey", "mapping",
                              "voice_input_source", "voice_local_input_device", "voice_keys"});
}

} // namespace

std::optional<Issue> validateLibrary(const Json& rootNode)
{
    if (!exactMembers(rootNode, {"schema_version", "profiles", "applied"})
        || !hasType(rootNode.find("profiles"), JsonType::Array)
        || !hasType(rootNode.find("applied"), JsonType::String)) {
        return kInvalid;
    }
    const auto version = *integerValue(rootNode.find("schema_version"));
    const auto* profiles = rootNode.find("profiles");
    if (profiles->children.size() > 100) {
        return kCapacity;
    }
    std::set<std::string> ids, names, processes, hotkeys;
    for (const auto& row : profiles->children) {
        if (!validMembers(row, version)) {
            return kInvalid;
        }
        const auto* id = row.find("id");
        const auto identity = hasType(id, JsonType::String) ? canonicalUuid(id->text) : std::nullopt;
        const auto* scope = row.find("scope");
        const auto name = profileText(row.find("name"), false);
        const auto process = profileText(row.find("process"), true);
        const auto hotkey = profileText(row.find("hotkey"), true);
        if (!identity || !name || name->empty() || characterCount(*name) > 64
            || hasControl(row.find("name")->text) || !process || characterCount(*process) > 128
            || hasControl(*process) || !hotkey || characterCount(*hotkey) > 64
            || !validSwitchHotkey(*hotkey) || !hasType(scope, JsonType::String)
            || (scope->text != "global" && scope->text != "app")) {
            return kInvalid;
        }
        const bool global = scope->text == "global";
        if (!ids.insert(*identity).second || !names.insert(folded(*name)).second
            || (!global && (process->empty() || !processes.insert(folded(*process)).second))
            || (!hotkey->empty() && !hotkeys.insert(folded(*hotkey)).second)
            || !validMapping(*row.find("mapping"), global)) {
            return kInvalid;
        }
        if (version >= 5 && !validVoice(row.find("voice_input_source"), row.find("voice_local_input_device"))) {
            return kInvalid;
        }
        if (version == 6) {
            const auto* keys = row.find("voice_keys");
            if (!hasType(keys, JsonType::Array)) {
                return kInvalid;
            }
            if (keys->children.size() > 99) {
                return kCapacity;
            }
            if (!validVoiceKeys(*keys)) {
                return kInvalid;
            }
        }
    }
    const auto& applied = rootNode.find("applied")->text;
    if (applied != "automatic" && ids.find(applied) == ids.end()) {
        return kInvalid;
    }
    return std::nullopt;
}

LibraryView readLibrary(const Json& rootNode, bool preview)
{
    LibraryView library;
    if (const auto* profiles = rootNode.find("profiles")) {
        library.applied = rootNode.find("applied")->text;
        for (const auto& row : profiles->children) {
            ProfileView profile;
            profile.id.text = *canonicalUuid(row.find("id")->text);
            profile.name = *profileText(row.find("name"), false);
            profile.scope = row.find("scope")->text == "global" ? ProfileScope::Global : ProfileScope::Application;
            profile.process = *profileText(row.find("process"), true);
            profile.hotkey = *profileText(row.find("hotkey"), true);
            profile.mapping = projectMapping(row.find("mapping"), false, preview);
            profile.preview = preview;
            library.profiles.push_back(std::move(profile));
        }
    }
    return library;
}

void upgradeLibrary(Json& rootNode)
{
    if (integerValue(rootNode.find("schema_version")) == 6) {
        return;
    }
    rootNode.set("schema_version", integer(6));
    auto* profiles = rootNode.edit("profiles");
    profiles->original = {};
    for (auto& row : profiles->children) {
        if (!row.find("voice_input_source")) {
            row.set("voice_input_source", string("remote"));
            row.set("voice_local_input_device", string(""));
        }
        row.set("voice_keys", array());
    }
}

} // namespace motedeck::config::detail
