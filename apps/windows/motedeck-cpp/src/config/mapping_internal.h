#pragma once

#include "config/document_codec.h"
#include "config/mapping_view.h"

namespace motedeck::config::detail {

enum class ActionContext { StoredEntity, StoredProfile, NewAction };

bool ordinaryButton(std::string_view button) noexcept;
bool validGesture(Gesture gesture) noexcept;
std::string_view gestureName(Gesture gesture) noexcept;
const Json* storedAction(const Json* mapping, std::string_view button, Gesture gesture) noexcept;
const Json* storedNote(const Json* mapping, std::string_view button, Gesture gesture) noexcept;
MappingCell projectCell(const Json* mapping, std::string_view button, Gesture gesture, bool defaults);
bool voiceKind(std::string_view kind);
std::string interpretedMode(const Json* field, std::string_view fallback, bool newInput = false);
std::string normalizedTarget(const Json& action);
std::optional<std::string> normalizedQuickerUri(std::string_view raw);
bool validMode(std::string_view mode) noexcept;
std::optional<std::string> storedMode(const Json* mode);
bool validChord(const std::vector<std::string>& keys);
bool validSwitchHotkey(std::string_view value);
bool validateAction(const Json& action, Gesture gesture, ActionContext context);
Json encodeNewAction(const ActionData& action);

} // namespace motedeck::config::detail
