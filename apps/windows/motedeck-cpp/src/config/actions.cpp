#include "config/mapping_internal.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace motedeck::config::detail {
namespace {

constexpr std::string_view kCompositeKinds[] = {
    "key_combo", "escape", "return", "arrow_up", "arrow_down", "arrow_left", "arrow_right",
    "delete_backward", "show_desktop", "context_menu", "app_switcher",
    "system_volume_up", "system_volume_down", "system_volume_mute", "play_pause",
    "mouse_left_click", "mouse_right_click", "mouse_middle_click",
    "quicker_uri", "open_application", "close_application", "open_remote_mic", "open_codex",
    "open_claude", "open_cmux", "open_wechat", "open_cursor", "open_slack", "open_wecom",
    "open_netease_music", "open_chrome", "open_edge", "open_zed", "focus_input"
};

constexpr std::string_view kOtherKinds[] = {
    "disabled", "mouse_wheel_up", "mouse_wheel_down", "mouse_x1_click", "mouse_x2_click",
    "mouse_left_hold", "mouse_right_hold", "mouse_x1_hold", "mouse_x2_hold",
    "element_navigation_toggle", "openmexia_device", "composite"
};

constexpr std::string_view kActionFields[] = {
    "kind", "keys", "uri", "inject_mode", "device", "op", "label", "target", "close_mode",
    "steps", "focus_mode", "focus_signature", "focus_keys", "focus_point"
};

template <std::size_t N>
bool contains(const std::string_view (&values)[N], std::string_view item)
{
    return std::find(std::begin(values), std::end(values), item) != std::end(values);
}

bool voiceSlot(std::string_view value)
{
    const auto normalized = lowerTokens(trimmed(value));
    if (normalized == "voice_hold") {
        return true;
    }
    constexpr std::string_view prefix = "voice_hold_";
    const auto digits = decimalDigits(std::string_view(normalized).substr(std::min(prefix.size(), normalized.size())));
    const auto suffix = std::string_view(digits);
    if (std::string_view(normalized).substr(0, prefix.size()) != prefix || suffix.empty()) {
        return false;
    }
    if (suffix.find_first_not_of("0123456789") != std::string_view::npos) {
        return false;
    }
    // Ignore leading zeroes as the legacy slot number parser does.
    const auto first = suffix.find_first_not_of('0');
    if (first == std::string_view::npos || suffix.size() - first > 2) {
        return false;
    }
    unsigned slot = 0;
    const auto* end = suffix.data() + suffix.size();
    const auto result = std::from_chars(suffix.data() + first, end, slot);
    return result.ec == std::errc{} && result.ptr == end && slot >= 2 && slot <= 99;
}

bool lineText(std::string_view text, std::size_t limit)
{
    return !text.empty() && characterCount(text) <= limit
        && text.find('\0') == std::string_view::npos
        && text.find_first_of("\r\n") == std::string_view::npos;
}

bool hasFields(const Json& action, std::initializer_list<std::string_view> names)
{
    for (const auto name : names) {
        if (action.find(name)) {
            return true;
        }
    }
    return false;
}

bool textList(const Json* node, std::vector<std::string>& values)
{
    if (!hasType(node, JsonType::Array)) {
        return false;
    }
    for (const auto& child : node->children) {
        if (child.type != JsonType::String || trimmed(child.text).empty()) {
            return false;
        }
        values.push_back(child.text);
    }
    return true;
}

std::optional<std::string> textField(const Json& action, std::string_view field)
{
    const auto* value = action.find(field);
    if (!hasType(value, JsonType::String)) {
        return std::nullopt;
    }
    return trimmed(value->text);
}

bool validUri(const Json& action, std::string_view kind, bool newInput)
{
    const auto* raw = action.find("uri");
    if (!raw) {
        return kind != "quicker_uri";
    }
    if (raw->type != JsonType::String) {
        return false;
    }
    if (kind != "quicker_uri") {
        return !newInput && trimmed(raw->text).empty();
    }
    return normalizedQuickerUri(raw->text).has_value();
}

bool validOpenMexia(const Json& action, std::string_view kind)
{
    for (const auto field : {"device", "op", "label"}) {
        if (kind == "openmexia_device") {
            const auto value = textField(action, field);
            if (!value || !lineText(*value, 256)) {
                return false;
            }
        } else if (action.find(field)) {
            return false;
        }
    }
    return true;
}

bool validApplicationAction(const Json& action, std::string_view kind, bool newInput)
{
    if (kind != "open_application" && kind != "close_application") {
        return !hasFields(action, {"target", "close_mode"});
    }
    const auto* mode = action.find("close_mode");
    if (kind == "open_application") {
        return (!newInput || !mode) && lineText(normalizedTarget(action), 260);
    }
    const auto value = interpretedMode(mode, "specified", newInput);
    if (value == "current") {
        return !action.find("target");
    }
    return value == "specified" && lineText(normalizedTarget(action), 260);
}

bool validFocus(const Json& action, std::string_view kind, bool newInput)
{
    const auto* rawMode = action.find("focus_mode");
    const auto* signature = action.find("focus_signature");
    const auto* keys = action.find("focus_keys");
    const auto* point = action.find("focus_point");
    if (kind != "focus_input") {
        return !rawMode && !signature && !keys && !point;
    }
    const auto mode = interpretedMode(rawMode, "auto", newInput);
    if (mode == "auto") {
        return !signature && !keys && !point;
    }
    if (mode == "element") {
        return !keys && !point && hasType(signature, JsonType::String)
            && !trimmed(signature->text).empty() && (!newInput || characterCount(signature->text) <= 2048);
    }
    if (mode == "shortcut") {
        std::vector<std::string> tokens;
        return !signature && !point && textList(keys, tokens) && !tokens.empty()
            && (!newInput || validChord(tokens));
    }
    if (mode != "point" || signature || keys || !hasType(point, JsonType::Array) || point->children.size() != 2) {
        return false;
    }
    for (const auto& coordinate : point->children) {
        if (newInput ? ((coordinate.type != JsonType::Integer && coordinate.type != JsonType::Number)
                        || !withinUnitInterval(coordinate.text))
                     : !legacyCoordinate(coordinate)) {
            return false;
        }
    }
    return true;
}

bool validate(const Json& action, Gesture gesture, ActionContext context, bool step)
{
    const auto* kindNode = action.find("kind");
    if (!hasType(kindNode, JsonType::String)) {
        return false;
    }
    const std::string_view kind = kindNode->text;
    const bool newInput = context == ActionContext::NewAction;
    const bool wheel = kind == "mouse_wheel_up" || kind == "mouse_wheel_down";
    if ((wheel && newInput) || (step && !wheel && !contains(kCompositeKinds, kind))) {
        return false;
    }
    const bool voice = voiceKind(kind);
    if (voice) {
        if (newInput || step || kind == "voice" || kind == "voice_toggle"
            || (kind != "voice_mode_cycle" && gesture != Gesture::SingleClick)) {
            return false;
        }
    } else if (!contains(kCompositeKinds, kind) && !contains(kOtherKinds, kind)) {
        return false;
    }
    if (kind.find("mouse_") == 0 && kind.size() >= 5 && kind.substr(kind.size() - 5) == "_hold"
        && gesture != Gesture::LongPress) {
        return false;
    }
    if (context != ActionContext::StoredEntity && (!step || newInput)) {
        for (const auto& field : action.children) {
            if (!contains(kActionFields, field.name)) {
                return false;
            }
        }
    }
    if (newInput) {
        if (const auto* mode = action.find("inject_mode")) {
            if (mode->type != JsonType::String || !validMode(mode->text)) {
                return false;
            }
        }
    }
    std::vector<std::string> keys;
    if (const auto* keysNode = action.find("keys")) {
        if (!textList(keysNode, keys)) {
            return false;
        }
    }
    if (kind == "key_combo") {
        if (keys.empty() || ((newInput || (context == ActionContext::StoredProfile && !step))
                             && !validChord(keys))) {
            return false;
        }
    } else if (!keys.empty()) {
        return false;
    }
    if (!validUri(action, kind, newInput) || !validOpenMexia(action, kind)
        || !validApplicationAction(action, kind, newInput) || !validFocus(action, kind, newInput)) {
        return false;
    }
    const auto* steps = action.find("steps");
    if (kind != "composite") {
        return !steps;
    }
    if (!hasType(steps, JsonType::Array) || steps->children.empty() || steps->children.size() > 20) {
        return false;
    }
    for (const auto& child : steps->children) {
        if (!validate(child, gesture, context, true)) {
            return false;
        }
    }
    return true;
}

void addText(Json& result, std::string_view name, const std::optional<std::string>& value)
{
    if (value) {
        if (!isUtf8(*value)) {
            throw Reason::InvalidChange;
        }
        result.set(name, string(*value));
    }
}

void addList(Json& result, std::string_view name, const std::optional<std::vector<std::string>>& value)
{
    if (value) {
        auto list = array();
        for (const auto& text : *value) {
            if (!isUtf8(text)) {
                throw Reason::InvalidChange;
            }
            list.children.push_back(string(text));
        }
        result.set(name, std::move(list));
    }
}

Json encodeAction(const ActionData& value, bool step)
{
    if (!isUtf8(value.kind)) {
        throw Reason::InvalidChange;
    }
    auto result = object();
    result.set("kind", string(value.kind));
    addList(result, "keys", value.keys);
    addText(result, "uri", value.uri);
    if (step) {
        addText(result, "inject_mode", value.injectMode);
    }
    addText(result, "device", value.device);
    addText(result, "op", value.op);
    addText(result, "label", value.label);
    addText(result, "target", value.target);
    addText(result, "close_mode", value.closeMode);
    if (value.steps) {
        if (step || value.steps->size() > 20) {
            throw Reason::InvalidChange;
        }
        auto steps = array();
        for (const auto& child : *value.steps) {
            steps.children.push_back(encodeAction(child, true));
        }
        result.set("steps", std::move(steps));
    }
    addText(result, "focus_mode", value.focusMode);
    addText(result, "focus_signature", value.focusSignature);
    addList(result, "focus_keys", value.focusKeys);
    if (value.focusPoint) {
        auto point = array();
        for (const auto& coordinate : *value.focusPoint) {
            if (!isNumber(coordinate)) {
                throw Reason::InvalidChange;
            }
            Json number;
            number.type = coordinate.find_first_of(".eE") == std::string::npos
                ? JsonType::Integer : JsonType::Number;
            number.text = coordinate;
            point.children.push_back(std::move(number));
        }
        result.set("focus_point", std::move(point));
    }
    return result;
}

} // namespace

std::string interpretedMode(const Json* field, std::string_view fallback, bool newInput)
{
    if (!field || (!newInput && !truthy(*field))) {
        return std::string(fallback);
    }
    if (field->type != JsonType::String) {
        return {};
    }
    return newInput ? field->text : lowerTokens(trimmed(field->text));
}

std::string normalizedTarget(const Json& action)
{
    const auto target = textField(action, "target");
    if (!target) {
        return {};
    }
    const auto first = target->find_first_not_of('"');
    if (first == std::string::npos) {
        return {};
    }
    const auto last = target->find_last_not_of('"');
    return trimmed(std::string_view(*target).substr(first, last - first + 1));
}

std::optional<std::string> normalizedQuickerUri(std::string_view raw)
{
    constexpr std::string_view prefix = "quicker:runaction:";
    const auto uri = trimmed(raw);
    if (!lineText(uri, 2048)) {
        return std::nullopt;
    }
    // The legacy slice counts characters from the original URI before folding.
    const auto originalPrefix = firstCharacters(uri, prefix.size());
    if (folded(originalPrefix).compare(0, prefix.size(), prefix) != 0) {
        return std::nullopt;
    }
    const auto suffix = std::string_view(uri).substr(originalPrefix.size());
    const auto identifier = suffix.substr(0, suffix.find('?'));
    if (trimmed(identifier).empty()) {
        return std::nullopt;
    }
    return std::string(prefix).append(suffix);
}

bool voiceKind(std::string_view kind)
{
    return kind == "voice" || kind == "voice_toggle" || kind == "voice_mode_cycle" || voiceSlot(kind);
}

bool validMode(std::string_view mode) noexcept
{
    return mode == "sendinput" || mode == "winuhid" || mode == "interception";
}

std::optional<std::string> storedMode(const Json* mode)
{
    if (hasType(mode, JsonType::String)) {
        auto value = lowerTokens(trimmed(mode->text));
        if (validMode(value)) {
            return value;
        }
    }
    return std::nullopt;
}

bool validateAction(const Json& action, Gesture gesture, ActionContext context)
{
    return validate(action, gesture, context, false);
}

Json encodeNewAction(const ActionData& action)
{
    return encodeAction(action, false);
}

} // namespace motedeck::config::detail
