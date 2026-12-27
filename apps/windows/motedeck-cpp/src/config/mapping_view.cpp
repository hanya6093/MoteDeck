#include "config/mapping_internal.h"

#include "buttons/ordinary_buttons.h"

#include <algorithm>
#include <utility>

namespace motedeck::config {
namespace detail {
namespace {

constexpr std::array<std::string_view, 14> kDefaultKinds{
    "arrow_up", "arrow_left", "return", "arrow_right", "arrow_down", "delete_backward",
    "show_desktop", "system_volume_mute", "disabled", "disabled", "escape", "disabled",
    "system_volume_up", "system_volume_down"
};

const Json* fieldFor(const Json* row, std::string_view container, std::string_view button) noexcept
{
    if (const auto* fields = row ? row->find(container) : nullptr) {
        return fields->find(button);
    }
    return nullptr;
}

const Json* nestedFor(const Json* row, std::string_view container, std::string_view button,
                      Gesture gesture) noexcept
{
    const auto* value = fieldFor(row, container, button);
    // A damaged parent occupies all of its supported gestures.
    return value && value->type == JsonType::Object ? value->find(gestureName(gesture)) : value;
}

void readText(const Json& node, std::string_view key, std::optional<std::string>& field)
{
    if (const auto* item = node.find(key)) {
        field = trimmed(item->text);
    }
}

std::vector<std::string> textList(const Json& node)
{
    std::vector<std::string> values;
    values.reserve(node.children.size());
    for (const auto& child : node.children) {
        values.push_back(child.text);
    }
    return values;
}

ActionData readAction(const Json& node)
{
    ActionData action;
    action.kind = node.find("kind")->text;
    if (const auto* keys = node.find("keys")) {
        action.keys = textList(*keys);
    }
    action.injectMode = storedMode(node.find("inject_mode"));
    if (action.kind == "quicker_uri") {
        action.uri = normalizedQuickerUri(node.find("uri")->text);
    }
    readText(node, "device", action.device);
    readText(node, "op", action.op);
    readText(node, "label", action.label);
    if (node.find("target")) {
        action.target = normalizedTarget(node);
    }
    if (action.kind == "close_application") {
        action.closeMode = interpretedMode(node.find("close_mode"), "specified");
    }
    if (action.kind == "focus_input") {
        action.focusMode = interpretedMode(node.find("focus_mode"), "auto");
    }
    if (const auto* signature = node.find("focus_signature")) {
        action.focusSignature = firstCharacters(trimmed(signature->text), 2048);
    }
    if (const auto* keys = node.find("focus_keys")) {
        action.focusKeys = textList(*keys);
    }
    if (const auto* point = node.find("focus_point")) {
        action.focusPoint = std::array<std::string, 2>{*legacyCoordinate(point->children[0]),
                                                         *legacyCoordinate(point->children[1])};
    }
    if (const auto* steps = node.find("steps")) {
        action.steps.emplace();
        for (const auto& child : steps->children) {
            action.steps->push_back(readAction(child));
        }
    }
    return action;
}

ActionData defaultAction(std::string_view button)
{
    const auto& ids = buttons::ordinaryButtonIds();
    const auto position = std::find(ids.begin(), ids.end(), button);
    ActionData action;
    action.kind = kDefaultKinds[static_cast<std::size_t>(position - ids.begin())];
    return action;
}

} // namespace

bool ordinaryButton(std::string_view button) noexcept
{
    const auto& ids = buttons::ordinaryButtonIds();
    return std::find(ids.begin(), ids.end(), button) != ids.end();
}

bool validGesture(Gesture gesture) noexcept
{
    return !gestureName(gesture).empty();
}

std::string_view gestureName(Gesture gesture) noexcept
{
    switch (gesture) {
    case Gesture::SingleClick: return "single_click";
    case Gesture::DoubleClick: return "double_click";
    case Gesture::LongPress: return "long_press";
    }
    return {};
}

const Json* storedAction(const Json* mapping, std::string_view button, Gesture gesture) noexcept
{
    return gesture == Gesture::SingleClick ? fieldFor(mapping, "bindings", button)
        : nestedFor(mapping, "secondary_bindings", button, gesture);
}

const Json* storedNote(const Json* mapping, std::string_view button, Gesture gesture) noexcept
{
    return nestedFor(mapping, "display_notes", button, gesture);
}

MappingCell projectCell(const Json* mapping, std::string_view button, Gesture gesture, bool defaults)
{
    MappingCell cell;
    if (const auto* raw = storedAction(mapping, button, gesture)) {
        cell.actionSource = Source::Stored;
        const auto* kind = raw->find("kind");
        if (hasType(kind, JsonType::String) && voiceKind(kind->text)) {
            cell.actionState = ActionState::VoiceReserved;
        } else if (!validateAction(*raw, gesture, ActionContext::StoredEntity)) {
            cell.actionState = ActionState::Invalid;
        } else if (kind->text == "disabled") {
            cell.actionState = ActionState::Disabled;
        } else {
            cell.actionState = ActionState::Ordinary;
            cell.action = readAction(*raw);
            cell.legacyOnly = cell.action->kind == "key_combo" && !validChord(*cell.action->keys);
        }
    } else if (defaults && gesture == Gesture::SingleClick) {
        cell.actionSource = Source::Default;
        auto action = defaultAction(button);
        cell.actionState = action.kind == "disabled" ? ActionState::Disabled : ActionState::Ordinary;
        if (cell.actionState == ActionState::Ordinary) {
            cell.action = std::move(action);
        }
    }
    if (const auto* raw = storedNote(mapping, button, gesture)) {
        cell.noteSource = Source::Stored;
        if (raw->type == JsonType::String && hasType(fieldFor(mapping, "display_notes", button), JsonType::Object)) {
            cell.noteState = NoteState::Text;
            cell.note = raw->text;
        } else {
            cell.noteState = NoteState::Invalid;
        }
    }
    return cell;
}

MappingView projectMapping(const Json* row, bool defaults, bool preview)
{
    MappingView view;
    for (const auto id : buttons::ordinaryButtonIds()) {
        ButtonMapping binding;
        binding.button.text = id;
        for (const auto gesture : {Gesture::SingleClick, Gesture::DoubleClick, Gesture::LongPress}) {
            auto cell = projectCell(row, id, gesture, defaults);
            if (preview && (cell.actionState == ActionState::VoiceReserved
                            || cell.actionState == ActionState::Invalid || cell.legacyOnly)) {
                cell.actionSource = Source::Absent;
                if (cell.actionState == ActionState::VoiceReserved) {
                    cell.noteSource = Source::Absent;
                    cell.noteState = NoteState::Missing;
                    cell.note.reset();
                }
                cell.actionState = ActionState::Missing;
                cell.action.reset();
                cell.legacyOnly = false;
            }
            if (preview && cell.noteState == NoteState::Invalid) {
                cell.noteSource = Source::Absent;
                cell.noteState = NoteState::Missing;
            }
            binding.gestures[static_cast<std::size_t>(gesture)] = std::move(cell);
        }
        view.buttons.push_back(std::move(binding));
    }
    return view;
}

} // namespace detail

const MappingCell* MappingView::find(const ButtonId& button, Gesture gesture) const noexcept
{
    if (!detail::validGesture(gesture)) {
        return nullptr;
    }
    for (const auto& row : buttons) {
        if (row.button.text == button.text) {
            return &row.gestures[static_cast<std::size_t>(gesture)];
        }
    }
    return nullptr;
}

MappingCell ProfileView::effectiveCell(const MappingView& global, const ButtonId& button,
                                       Gesture gesture) const
{
    const auto* stored = mapping.find(button, gesture);
    MappingCell cell = stored ? *stored : MappingCell{};
    const auto* inherited = !preview && scope == ProfileScope::Application ? global.find(button, gesture) : nullptr;
    if (inherited && cell.actionSource == Source::Absent) {
        cell.actionSource = inherited->actionSource;
        cell.actionState = inherited->actionState;
        cell.action = inherited->action;
        cell.legacyOnly = inherited->legacyOnly;
    }
    if (inherited && cell.noteSource == Source::Absent && (!stored || stored->actionState != ActionState::VoiceReserved)) {
        cell.noteSource = inherited->noteSource;
        cell.noteState = inherited->noteState;
        cell.note = inherited->note;
    }
    return cell;
}

} // namespace motedeck::config
