#pragma once

#include "config/documents.h"

#include <initializer_list>
#include <string_view>
#include <vector>

namespace motedeck::config::detail {

enum class JsonType { Null, Boolean, Integer, Number, String, Array, Object };

struct Json {
    JsonType type = JsonType::Null;
    std::string name;
    std::string text;
    std::vector<Json> children;
    std::string_view original;
    std::string_view originalName;

    const Json* find(std::string_view member) const noexcept;
    Json* edit(std::string_view member) noexcept;
    Json& set(std::string_view member, Json value);
    Json& ensureObject(std::string_view member);
    bool erase(std::string_view member);
};

inline constexpr std::array<FileKind, 3> kInputOrder{
    FileKind::Settings, FileKind::Bindings, FileKind::Profiles
};
inline constexpr std::array<FileKind, 3> kCandidateOrder{
    FileKind::Bindings, FileKind::Profiles, FileKind::Settings
};
inline constexpr std::size_t kMaximumDepth = 128;
inline constexpr std::size_t kMaximumRecords = 128;

Json object();
Json array();
Json string(std::string value);
Json integer(int value);
Json boolean(bool value);
std::optional<int> integerValue(const Json* node) noexcept;
bool hasType(const Json* node, JsonType type) noexcept;
bool exactMembers(const Json& node, std::initializer_list<std::string_view> members);
bool isUtf8(std::string_view input) noexcept;
bool isNumber(std::string_view token) noexcept;
bool equal(const Json& left, const Json& right);
bool isZero(std::string_view number) noexcept;
bool withinUnitInterval(std::string_view number);
bool forbiddenIdentity(const Json& node);
std::size_t byteLimit(FileKind file) noexcept;
bool hasBom(std::string_view image) noexcept;
std::variant<Json, Issue> parse(FileKind file, const FileImage& image);
std::string encode(FileKind file, const Json& node, bool bom);

std::optional<std::array<unsigned char, 16>> uuidBytes(std::string_view text) noexcept;
std::optional<std::string> canonicalUuid(std::string_view text);
bool validEntityKey(std::string_view text) noexcept;
inline constexpr std::string_view kSimulationKey =
    "c3deaf3a900eb588360bffa1f485ca8d980bb7e84931615a2cbd3dc163767fce";

bool truthy(const Json& value);
std::string trimmed(std::string_view value);
std::string firstCharacters(std::string_view value, std::size_t limit);
std::string decimalDigits(std::string_view value);
std::optional<int> legacyInteger(const Json& value);
std::optional<std::string> legacyCoordinate(const Json& value);
std::string folded(std::string_view value);
std::string lowerTokens(std::string_view value);
std::size_t characterCount(std::string_view value) noexcept;
bool hasControl(std::string_view value) noexcept;

} // namespace motedeck::config::detail
