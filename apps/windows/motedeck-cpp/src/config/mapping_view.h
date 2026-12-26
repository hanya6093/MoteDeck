#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace motedeck::config {

struct ButtonId { std::string text; };
struct ProfileUuid { std::string text; };
enum class Gesture { SingleClick, DoubleClick, LongPress };
enum class Source { Absent, Default, Stored };
enum class ActionState { Missing, Disabled, Ordinary, VoiceReserved, Invalid };
enum class NoteState { Missing, Text, Invalid };

struct ActionData {
    std::string kind;
    std::optional<std::vector<std::string>> keys;
    std::optional<std::string> injectMode;
    std::optional<std::string> uri;
    std::optional<std::string> device;
    std::optional<std::string> op;
    std::optional<std::string> label;
    std::optional<std::string> target;
    std::optional<std::string> closeMode;
    std::optional<std::string> focusMode;
    std::optional<std::string> focusSignature;
    std::optional<std::vector<std::string>> focusKeys;
    // Decimal JSON number tokens retain the stored coordinate precision.
    std::optional<std::array<std::string, 2>> focusPoint;
    std::optional<std::vector<ActionData>> steps;
};

struct MappingCell {
    Source actionSource = Source::Absent;
    ActionState actionState = ActionState::Missing;
    std::optional<ActionData> action;
    bool legacyOnly = false;
    Source noteSource = Source::Absent;
    NoteState noteState = NoteState::Missing;
    std::optional<std::string> note;
};

struct ButtonMapping {
    ButtonId button;
    std::array<MappingCell, 3> gestures;
};

struct MappingView {
    std::vector<ButtonMapping> buttons;

    const MappingCell* find(const ButtonId& button, Gesture gesture) const noexcept;
};

enum class ProfileScope { Global, Application };

struct ProfileView {
    ProfileUuid id;
    std::string name;
    ProfileScope scope = ProfileScope::Global;
    std::string process;
    std::string hotkey;
    MappingView mapping;
    bool preview = false;

    // Resolve each missing part against the caller's current entity mapping.
    MappingCell effectiveCell(const MappingView& global, const ButtonId& button, Gesture gesture) const;
};

} // namespace motedeck::config
