#include "config/mapping_internal.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace motedeck::config::detail {
namespace {

// These are the persisted names from win32_keys.py. The navigation keys of
// a keypad cannot be distinguished from the ordinary navigation cluster.
struct NamedKey {
    std::string_view name;
    unsigned code;
};

constexpr NamedKey kNamedKeys[] = {
    {"backspace", 0x08}, {"tab", 0x09}, {"enter", 0x0d},
    {"shift", 0x10}, {"ctrl", 0x11}, {"alt", 0x12},
    {"lctrl", 0xa2}, {"rctrl", 0xa3}, {"left_ctrl", 0xa2}, {"right_ctrl", 0xa3},
    {"lshift", 0xa0}, {"rshift", 0xa1}, {"left_shift", 0xa0}, {"right_shift", 0xa1},
    {"lalt", 0xa4}, {"ralt", 0xa5}, {"left_alt", 0xa4}, {"right_alt", 0xa5},
    {"escape", 0x1b}, {"esc", 0x1b}, {"space", 0x20},
    {"page_up", 0x21}, {"pageup", 0x21}, {"page_down", 0x22}, {"pagedown", 0x22},
    {"end", 0x23}, {"home", 0x24}, {"left", 0x25}, {"up", 0x26},
    {"right", 0x27}, {"down", 0x28}, {"insert", 0x2d}, {"delete", 0x2e},
    {"win", 0x5b}, {"lwin", 0x5b}, {"rwin", 0x5c}, {"left_win", 0x5b}, {"right_win", 0x5c},
    {"volume_mute", 0xad}, {"volume_down", 0xae}, {"volume_up", 0xaf},
    {"apps", 0x5d}, {"caps_lock", 0x14}, {"num_lock", 0x90}, {"scroll_lock", 0x91},
    {"print_screen", 0x2c}, {"pause", 0x13}, {"browser_back", 0xa6}, {"browser_forward", 0xa7},
    {"media_next", 0xb0}, {"media_previous", 0xb1}, {"media_stop", 0xb2}, {"media_play_pause", 0xb3},
    {"semicolon", 0xba}, {"equals", 0xbb}, {"comma", 0xbc}, {"minus", 0xbd},
    {"period", 0xbe}, {"slash", 0xbf}, {"backtick", 0xc0}, {"left_bracket", 0xdb},
    {"backslash", 0xdc}, {"right_bracket", 0xdd}, {"quote", 0xde},
    {"numpad_multiply", 0x6a}, {"numpad_add", 0x6b}, {"numpad_subtract", 0x6d},
    {"numpad_decimal", 0x6e}, {"numpad_divide", 0x6f}
};

enum class Modifier { None, Ctrl, Shift, Alt, Win, LeftCtrl, RightCtrl, LeftShift, RightShift,
                      LeftAlt, RightAlt, LeftWin, RightWin };

Modifier modifier(unsigned code)
{
    switch (code) {
    case 0x11: return Modifier::Ctrl;
    case 0x10: return Modifier::Shift;
    case 0x12: return Modifier::Alt;
    case 0xa2: return Modifier::LeftCtrl;
    case 0xa3: return Modifier::RightCtrl;
    case 0xa0: return Modifier::LeftShift;
    case 0xa1: return Modifier::RightShift;
    case 0xa4: return Modifier::LeftAlt;
    case 0xa5: return Modifier::RightAlt;
    case 0x5b: return Modifier::LeftWin;
    case 0x5c: return Modifier::RightWin;
    default: return Modifier::None;
    }
}

struct Key {
    unsigned code;
    Modifier category;
    bool dynamic;
};

std::optional<Key> persistedKey(std::string_view source)
{
    const auto token = lowerTokens(trimmed(source));
    for (const auto& entry : kNamedKeys) {
        if (token == entry.name) {
            return Key{entry.code, token == "win" ? Modifier::Win : modifier(entry.code), false};
        }
    }
    if (token.size() == 1 && token[0] >= 'a' && token[0] <= 'z') {
        return Key{static_cast<unsigned>(token[0] - 'a' + 0x41), Modifier::None, false};
    }
    if (token.size() == 1 && token[0] >= '0' && token[0] <= '9') {
        return Key{static_cast<unsigned>(token[0]), Modifier::None, false};
    }
    if (token.size() == 7 && token.compare(0, 6, "numpad") == 0 && token[6] >= '0' && token[6] <= '9') {
        return Key{static_cast<unsigned>(token[6] - '0' + 0x60), Modifier::None, false};
    }
    if ((token.size() == 2 || token.size() == 3) && token.front() == 'f' && token[1] != '0') {
        unsigned number = 0;
        const auto* end = token.data() + token.size();
        const auto result = std::from_chars(token.data() + 1, end, number);
        if (result.ec == std::errc{} && result.ptr == end && number >= 1 && number <= 24) {
            return Key{number + 0x6f, Modifier::None, false};
        }
    }
    if (token.size() == 5 && token.compare(0, 3, "vk_") == 0
        && token.find_first_not_of("0123456789abcdef", 3) == std::string::npos) {
        unsigned code = 0;
        const auto* end = token.data() + token.size();
        const auto result = std::from_chars(token.data() + 3, end, code, 16);
        constexpr unsigned forbidden[] = {0, 0xff, 1, 2, 4, 5, 6, 0xe5, 0xe7};
        if (result.ec == std::errc{} && result.ptr == end
            && std::find(std::begin(forbidden), std::end(forbidden), code) == std::end(forbidden)) {
            return Key{code, modifier(code), true};
        }
    }
    return std::nullopt;
}

bool ctrlFamily(Modifier token)
{
    return token == Modifier::Ctrl || token == Modifier::LeftCtrl || token == Modifier::RightCtrl;
}

bool altFamily(Modifier token)
{
    return token == Modifier::Alt || token == Modifier::LeftAlt || token == Modifier::RightAlt;
}

} // namespace

bool validChord(const std::vector<std::string>& tokens)
{
    if (tokens.empty()) {
        return false;
    }
    std::vector<Key> keys;
    std::size_t unclassified = 0;
    for (const auto& token : tokens) {
        const auto key = persistedKey(token);
        if (!key) {
            return false;
        }
        if (key->dynamic || key->category == Modifier::None) {
            ++unclassified;
        }
        keys.push_back(*key);
    }
    std::optional<unsigned> trigger;
    std::vector<Modifier> modifiers;
    for (const auto& key : keys) {
        if (key.category == Modifier::None || (key.dynamic && unclassified == 1)) {
            if (trigger) {
                return false;
            }
            trigger = key.code;
        } else {
            const auto duplicate = std::find(modifiers.begin(), modifiers.end(), key.category);
            if (duplicate != modifiers.end()) {
                modifiers.erase(duplicate);
            }
            modifiers.push_back(key.category);
        }
    }
    if (!trigger && modifiers.size() == 1) {
        return modifiers.front() != Modifier::Ctrl && modifiers.front() != Modifier::Shift
            && modifiers.front() != Modifier::Alt;
    }
    return trigger != 0x2eu || !std::any_of(modifiers.begin(), modifiers.end(), ctrlFamily)
        || !std::any_of(modifiers.begin(), modifiers.end(), altFamily);
}

bool validSwitchHotkey(std::string_view value)
{
    if (value.empty()) {
        return true;
    }
    std::size_t count = 0;
    for (;;) {
        const auto separator = value.find('+');
        const auto part = value.substr(0, separator);
        if (!part.empty() && (++count > 6 || !persistedKey(part))) {
            return false;
        }
        if (separator == std::string_view::npos) {
            return count != 0;
        }
        value.remove_prefix(separator + 1);
    }
}

} // namespace motedeck::config::detail
