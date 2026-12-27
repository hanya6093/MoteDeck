#include "config/entity_key.h"

#include "config/document_codec.h"

#include <algorithm>
#include <new>

#include <QByteArray>
#include <QCryptographicHash>

namespace motedeck::config::detail {

namespace {

int hexDigit(char value) noexcept
{
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

} // namespace

std::optional<std::array<unsigned char, 16>> uuidBytes(std::string_view text) noexcept
{
    if (text.size() >= 2 && text.front() == '{' && text.back() == '}') {
        text.remove_prefix(1);
        text.remove_suffix(1);
    }
    const bool grouped = text.size() == 36;
    if (!grouped && text.size() != 32) {
        return std::nullopt;
    }
    std::array<unsigned char, 16> bytes{};
    std::size_t offset = 0;
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        if (grouped && (index == 4 || index == 6 || index == 8 || index == 10)) {
            if (text[offset++] != '-') {
                return std::nullopt;
            }
        }
        const auto high = hexDigit(text[offset++]);
        const auto low = hexDigit(text[offset++]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        bytes[index] = static_cast<unsigned char>(16 * high + low);
    }
    return bytes;
}

std::optional<std::string> canonicalUuid(std::string_view text)
{
    const auto bytes = uuidBytes(text);
    if (!bytes) {
        return std::nullopt;
    }
    constexpr std::string_view digits = "0123456789abcdef";
    std::string canonical;
    canonical.reserve(36);
    for (std::size_t index = 0; index < bytes->size(); ++index) {
        if (index == 4 || index == 6 || index == 8 || index == 10) {
            canonical += '-';
        }
        const auto byte = (*bytes)[index];
        canonical += digits[byte >> 4];
        canonical += digits[byte & 15];
    }
    return canonical;
}

bool validEntityKey(std::string_view text) noexcept
{
    return text.size() == 64 && text.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

} // namespace motedeck::config::detail

namespace motedeck::config {
namespace {

EntityKeyResult makeEntityKeyResult(std::string_view text)
{
    // Copy in place so a Debug string allocation cannot escape through a noexcept move.
    const EntityKey key{std::string(text.data(), text.size())};
    return EntityKeyResult(std::in_place_type<EntityKey>, key);
}

} // namespace

EntityKeyResult entityKeyFromContainer(std::string_view uuidText)
{
    const auto bytes = detail::uuidBytes(uuidText);
    if (!bytes || (bytes->back() <= 1
                   && std::all_of(bytes->begin(), bytes->end() - 1, [](unsigned char byte) { return byte == 0; }))) {
        return Issue{std::nullopt, Stage::Validate, Reason::InvalidContainer};
    }
    try {
        static constexpr char prefix[] = "RemoteMic physical remote v1";
        QByteArray input(prefix, static_cast<int>(sizeof(prefix)));
        input.append(reinterpret_cast<const char*>(bytes->data()), static_cast<int>(bytes->size()));
        const QByteArray hex = QCryptographicHash::hash(input, QCryptographicHash::Sha256).toHex();
        return makeEntityKeyResult(std::string_view(hex.constData(), static_cast<std::size_t>(hex.size())));
    } catch (const std::bad_alloc&) {
        return Issue{std::nullopt, Stage::Validate, Reason::Capacity};
    }
}

EntityKeyResult parseEntityKey(std::string_view text)
{
    if (!detail::validEntityKey(text)) {
        return Issue{std::nullopt, Stage::Validate, Reason::InvalidSelection};
    }
    try {
        return makeEntityKeyResult(text);
    } catch (const std::bad_alloc&) {
        return Issue{std::nullopt, Stage::Validate, Reason::Capacity};
    }
}

} // namespace motedeck::config
