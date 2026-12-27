#include "config/document_codec.h"

#include "config/unicode_data.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace motedeck::config::detail {
namespace {

constexpr std::string_view kBom = "\xef\xbb\xbf";

bool asciiDigit(char value) noexcept
{
    return value >= '0' && value <= '9';
}

bool jsonSpace(char value) noexcept
{
    return value == ' ' || value == '\t' || value == '\n' || value == '\r';
}

std::size_t numberEnd(std::string_view input, std::size_t cursor) noexcept
{
    const auto start = cursor;
    if (cursor < input.size() && input[cursor] == '-') {
        ++cursor;
    }
    if (cursor == input.size() || !asciiDigit(input[cursor])) {
        return start;
    }
    if (input[cursor++] != '0') {
        while (cursor < input.size() && asciiDigit(input[cursor])) {
            ++cursor;
        }
    }
    if (cursor < input.size() && input[cursor] == '.') {
        const auto first = ++cursor;
        while (cursor < input.size() && asciiDigit(input[cursor])) {
            ++cursor;
        }
        if (cursor == first) {
            return start;
        }
    }
    if (cursor < input.size() && (input[cursor] == 'e' || input[cursor] == 'E')) {
        ++cursor;
        if (cursor < input.size() && (input[cursor] == '+' || input[cursor] == '-')) {
            ++cursor;
        }
        const auto first = cursor;
        while (cursor < input.size() && asciiDigit(input[cursor])) {
            ++cursor;
        }
        if (cursor == first) {
            return start;
        }
    }
    return cursor;
}

bool nextCodePoint(std::string_view input, std::size_t& offset, unsigned& point) noexcept
{
    const auto first = static_cast<unsigned char>(input[offset++]);
    point = first;
    if (first < 0x80) {
        return true;
    }
    if (first < 0xc2 || first > 0xf4) {
        return false;
    }
    const std::size_t count = first < 0xe0 ? 1 : (first < 0xf0 ? 2 : 3);
    if (count > input.size() - offset) {
        return false;
    }
    point = first & (0x7f >> (count + 1));
    for (std::size_t index = 0; index < count; ++index) {
        const auto continuation = static_cast<unsigned char>(input[offset++]);
        if ((continuation & 0xc0) != 0x80) {
            return false;
        }
        point = (point << 6) | (continuation & 0x3f);
    }
    constexpr unsigned minimum[] = {0, 0x80, 0x800, 0x10000};
    return point >= minimum[count] && point <= 0x10ffff
        && (point < 0xd800 || point > 0xdfff);
}

void appendCodePoint(std::string& output, unsigned point)
{
    if (point < 0x80) {
        output.push_back(static_cast<char>(point));
    } else if (point < 0x800) {
        output.push_back(static_cast<char>(0xc0 | (point >> 6)));
        output.push_back(static_cast<char>(0x80 | (point & 0x3f)));
    } else if (point < 0x10000) {
        output.push_back(static_cast<char>(0xe0 | (point >> 12)));
        output.push_back(static_cast<char>(0x80 | ((point >> 6) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | (point & 0x3f)));
    } else {
        output.push_back(static_cast<char>(0xf0 | (point >> 18)));
        output.push_back(static_cast<char>(0x80 | ((point >> 12) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | ((point >> 6) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | (point & 0x3f)));
    }
}

class Parser {
public:
    explicit Parser(std::string_view input) : input_(input) {}

    Json document()
    {
        if (hasBom(input_)) {
            cursor_ = kBom.size();
        }
        Json node = value(0);
        space();
        if (cursor_ != input_.size()) {
            throw Reason::InvalidJson;
        }
        return node;
    }

private:
    void space() noexcept
    {
        while (cursor_ < input_.size() && jsonSpace(input_[cursor_])) {
            ++cursor_;
        }
    }

    bool consume(char value) noexcept
    {
        if (cursor_ < input_.size() && input_[cursor_] == value) {
            ++cursor_;
            return true;
        }
        return false;
    }

    void expect(char value)
    {
        if (!consume(value)) {
            throw Reason::InvalidJson;
        }
    }

    void literal(std::string_view text)
    {
        if (input_.substr(cursor_, text.size()) != text) {
            throw Reason::InvalidJson;
        }
        cursor_ += text.size();
    }

    unsigned hexQuad()
    {
        unsigned point = 0;
        for (int index = 0; index < 4; ++index) {
            if (cursor_ == input_.size()) {
                throw Reason::InvalidJson;
            }
            const char digit = input_[cursor_++];
            constexpr std::string_view lower = "0123456789abcdef";
            constexpr std::string_view upper = "0123456789ABCDEF";
            auto value = lower.find(digit);
            if (value == std::string_view::npos) {
                value = upper.find(digit);
            }
            if (value == std::string_view::npos) {
                throw Reason::InvalidJson;
            }
            point = (point << 4) | static_cast<unsigned>(value);
        }
        return point;
    }

    void escape(std::string& text)
    {
        if (cursor_ == input_.size()) {
            throw Reason::InvalidJson;
        }
        const char code = input_[cursor_++];
        switch (code) {
        case '"': case '\\': case '/': text += code; return;
        case 'b': text += '\b'; return;
        case 'f': text += '\f'; return;
        case 'n': text += '\n'; return;
        case 'r': text += '\r'; return;
        case 't': text += '\t'; return;
        case 'u': break;
        default: throw Reason::InvalidJson;
        }
        auto point = hexQuad();
        if (point >= 0xd800 && point <= 0xdbff) {
            literal("\\u");
            const auto low = hexQuad();
            if (low < 0xdc00 || low > 0xdfff) {
                throw Reason::InvalidJson;
            }
            point = 0x10000 + ((point - 0xd800) << 10) + low - 0xdc00;
        } else if (point >= 0xdc00 && point <= 0xdfff) {
            throw Reason::InvalidJson;
        }
        appendCodePoint(text, point);
    }

    std::string quoted()
    {
        expect('"');
        std::string text;
        while (cursor_ < input_.size() && input_[cursor_] != '"') {
            const char value = input_[cursor_];
            if (value == '\\') {
                ++cursor_;
                escape(text);
            } else if (static_cast<unsigned char>(value) < 0x20) {
                throw Reason::InvalidJson;
            } else if (static_cast<unsigned char>(value) < 0x80) {
                text += value;
                ++cursor_;
            } else {
                const auto begin = cursor_;
                unsigned point = 0;
                if (!nextCodePoint(input_, cursor_, point)) {
                    throw Reason::InvalidJson;
                }
                text.append(input_.substr(begin, cursor_ - begin));
            }
        }
        expect('"');
        return text;
    }

    Json container(char open, std::size_t depth)
    {
        if (depth > kMaximumDepth) {
            throw Reason::Capacity;
        }
        const bool isObject = open == '{';
        const char close = isObject ? '}' : ']';
        ++cursor_;
        auto result = isObject ? object() : array();
        std::unordered_set<std::string> members;
        space();
        if (consume(close)) {
            return result;
        }
        do {
            space();
            std::string name;
            std::string_view originalName;
            if (isObject) {
                const auto start = cursor_;
                name = quoted();
                originalName = input_.substr(start, cursor_ - start);
                if (!members.insert(name).second) {
                    throw Reason::InvalidJson;
                }
                space();
                expect(':');
            }
            Json child = value(depth);
            child.name = std::move(name);
            child.originalName = originalName;
            result.children.push_back(std::move(child));
            space();
        } while (consume(','));
        expect(close);
        return result;
    }

    Json value(std::size_t depth)
    {
        space();
        if (cursor_ == input_.size()) {
            throw Reason::InvalidJson;
        }
        const auto start = cursor_;
        Json node;
        switch (input_[cursor_]) {
        case '{': case '[': node = container(input_[cursor_], depth + 1); break;
        case '"': node = string(quoted()); break;
        case 't': literal("true"); node = boolean(true); break;
        case 'f': literal("false"); node = boolean(false); break;
        case 'n': literal("null"); break;
        default:
            cursor_ = numberEnd(input_, start);
            if (cursor_ == start) {
                throw Reason::InvalidJson;
            }
            node.text = input_.substr(start, cursor_ - start);
            node.type = node.text.find_first_of(".eE") == std::string::npos
                ? JsonType::Integer : JsonType::Number;
        }
        node.original = input_.substr(start, cursor_ - start);
        return node;
    }

    std::string_view input_;
    std::size_t cursor_ = 0;
};

class Encoder {
public:
    explicit Encoder(std::size_t limit) : limit_(limit) {}

    void append(std::string_view text)
    {
        if (text.size() > limit_ - bytes.size()) {
            throw Reason::Capacity;
        }
        bytes.append(text);
    }

    void append(char value)
    {
        append(std::string_view(&value, 1));
    }

    void quote(std::string_view text)
    {
        append('"');
        for (const char value : text) {
            const auto byte = static_cast<unsigned char>(value);
            if (value == '"' || value == '\\') {
                append('\\');
            } else if (byte < 0x20) {
                constexpr std::string_view hex = "0123456789abcdef";
                append("\\u00");
                append(hex[byte >> 4]);
                append(hex[byte & 15]);
                continue;
            }
            append(value);
        }
        append('"');
    }

    void value(const Json& node)
    {
        if (!node.original.empty()) {
            append(node.original);
            return;
        }
        switch (node.type) {
        case JsonType::Null: append("null"); return;
        case JsonType::String: quote(node.text); return;
        case JsonType::Boolean: case JsonType::Integer: case JsonType::Number:
            append(node.text);
            return;
        case JsonType::Object: case JsonType::Array:
            break;
        }
        const bool isObject = node.type == JsonType::Object;
        append(isObject ? '{' : '[');
        bool first = true;
        for (const auto& child : node.children) {
            if (!first) {
                append(',');
            }
            if (isObject) {
                if (child.originalName.empty()) {
                    quote(child.name);
                } else {
                    append(child.originalName);
                }
                append(':');
            }
            value(child);
            first = false;
        }
        append(isObject ? '}' : ']');
    }

    std::string bytes;

private:
    std::size_t limit_;
};

struct DecimalExponent {
    bool negative = false;
    std::string digits;
};

std::string_view withoutZeroes(std::string_view digits) noexcept
{
    const auto first = digits.find_first_not_of('0');
    return first == std::string_view::npos ? std::string_view{} : digits.substr(first);
}

int compareMagnitude(std::string_view left, std::string_view right) noexcept
{
    if (left.size() != right.size()) {
        return left.size() < right.size() ? -1 : 1;
    }
    return left.compare(right);
}

std::string decimalSum(std::string_view left, std::string_view right)
{
    std::string output;
    int carry = 0;
    while (!left.empty() || !right.empty() || carry != 0) {
        if (!left.empty()) {
            carry += left.back() - '0';
            left.remove_suffix(1);
        }
        if (!right.empty()) {
            carry += right.back() - '0';
            right.remove_suffix(1);
        }
        output.push_back(static_cast<char>('0' + carry % 10));
        carry /= 10;
    }
    std::reverse(output.begin(), output.end());
    return output;
}

// The caller supplies the greater magnitude first.
std::string decimalDifference(std::string_view left, std::string_view right)
{
    std::string output;
    int borrow = 0;
    while (!left.empty()) {
        int digit = left.back() - '0' - borrow;
        left.remove_suffix(1);
        if (!right.empty()) {
            digit -= right.back() - '0';
            right.remove_suffix(1);
        }
        borrow = digit < 0 ? 1 : 0;
        output.push_back(static_cast<char>('0' + digit + borrow * 10));
    }
    while (!output.empty() && output.back() == '0') {
        output.pop_back();
    }
    std::reverse(output.begin(), output.end());
    return output;
}

DecimalExponent shiftExponent(std::string_view exponent, std::ptrdiff_t shift)
{
    const bool negative = !exponent.empty() && exponent.front() == '-';
    if (!exponent.empty() && (exponent.front() == '-' || exponent.front() == '+')) {
        exponent.remove_prefix(1);
    }
    exponent = withoutZeroes(exponent);
    const bool shiftNegative = shift < 0;
    const auto amount = std::to_string(shiftNegative ? -shift : shift);
    const auto magnitude = withoutZeroes(amount);
    if (negative == shiftNegative) {
        auto result = decimalSum(exponent, magnitude);
        const bool resultNegative = !result.empty() && negative;
        return {resultNegative, std::move(result)};
    }
    if (compareMagnitude(exponent, magnitude) >= 0) {
        auto result = decimalDifference(exponent, magnitude);
        const bool resultNegative = !result.empty() && negative;
        return {resultNegative, std::move(result)};
    }
    return {shiftNegative, decimalDifference(magnitude, exponent)};
}

struct Decimal {
    bool negative = false;
    std::string digits;
    DecimalExponent exponent;
};

Decimal normalizeDecimal(std::string_view token)
{
    Decimal value;
    value.negative = token.front() == '-';
    if (value.negative) {
        token.remove_prefix(1);
    }
    const auto exp = token.find_first_of("eE");
    const auto significand = token.substr(0, exp);
    const auto dot = significand.find('.');
    std::ptrdiff_t shift = 0;
    if (dot == std::string_view::npos) {
        value.digits = significand;
    } else {
        value.digits = significand.substr(0, dot);
        value.digits.append(significand.substr(dot + 1));
        shift = -static_cast<std::ptrdiff_t>(significand.size() - dot - 1);
    }
    const auto first = value.digits.find_first_not_of('0');
    if (first == std::string::npos) {
        return {};
    }
    const auto last = value.digits.find_last_not_of('0');
    shift += static_cast<std::ptrdiff_t>(value.digits.size() - last - 1);
    value.digits.erase(last + 1);
    value.digits.erase(0, first);
    value.exponent = shiftExponent(exp == std::string_view::npos ? std::string_view{}
                                                                : token.substr(exp + 1), shift);
    return value;
}

bool numericEqual(std::string_view left, std::string_view right)
{
    if (left == right) {
        return true;
    }
    const auto first = normalizeDecimal(left);
    const auto second = normalizeDecimal(right);
    return first.negative == second.negative && first.digits == second.digits
        && first.exponent.negative == second.exponent.negative
        && first.exponent.digits == second.exponent.digits;
}

} // namespace

const Json* Json::find(std::string_view member) const noexcept
{
    if (type == JsonType::Object) {
        for (const auto& child : children) {
            if (child.name == member) {
                return &child;
            }
        }
    }
    return nullptr;
}

Json* Json::edit(std::string_view member) noexcept
{
    original = {};
    return const_cast<Json*>(find(member));
}

Json& Json::set(std::string_view member, Json value)
{
    // Copy the member first, since the caller may reference a node in this object.
    if (value.name != member) {
        value.originalName = {};
    }
    value.name = member;
    if (auto* current = edit(member)) {
        value.originalName = current->originalName;
        *current = std::move(value);
        return *current;
    }
    children.push_back(std::move(value));
    return children.back();
}

Json& Json::ensureObject(std::string_view member)
{
    if (auto* current = edit(member)) {
        return *current;
    }
    return set(member, object());
}

bool Json::erase(std::string_view member)
{
    for (auto iterator = children.begin(); iterator != children.end(); ++iterator) {
        if (iterator->name == member) {
            original = {};
            children.erase(iterator);
            return true;
        }
    }
    return false;
}

Json object() { Json value; value.type = JsonType::Object; return value; }
Json array() { Json value; value.type = JsonType::Array; return value; }

Json string(std::string value)
{
    Json node;
    node.type = JsonType::String;
    node.text = std::move(value);
    return node;
}

Json integer(int value)
{
    Json node;
    node.type = JsonType::Integer;
    node.text = std::to_string(value);
    return node;
}

Json boolean(bool value)
{
    Json node;
    node.type = JsonType::Boolean;
    node.text = value ? "true" : "false";
    return node;
}

std::optional<int> integerValue(const Json* node) noexcept
{
    if (!hasType(node, JsonType::Integer)) {
        return std::nullopt;
    }
    int value = 0;
    const auto* end = node->text.data() + node->text.size();
    const auto result = std::from_chars(node->text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end) {
        return std::nullopt;
    }
    return value;
}

bool hasType(const Json* node, JsonType type) noexcept
{
    return node && node->type == type;
}

bool exactMembers(const Json& node, std::initializer_list<std::string_view> members)
{
    return node.type == JsonType::Object && node.children.size() == members.size()
        && std::all_of(members.begin(), members.end(), [&node](std::string_view member) {
            return node.find(member) != nullptr;
        });
}

bool isUtf8(std::string_view input) noexcept
{
    std::size_t offset = 0;
    while (offset < input.size()) {
        unsigned point = 0;
        if (!nextCodePoint(input, offset, point)) {
            return false;
        }
    }
    return true;
}

bool isNumber(std::string_view token) noexcept
{
    return !token.empty() && numberEnd(token, 0) == token.size();
}

bool equal(const Json& left, const Json& right)
{
    if (left.type != right.type || left.children.size() != right.children.size()) {
        return false;
    }
    if (!left.original.empty() && left.original == right.original) {
        return true;
    }
    switch (left.type) {
    case JsonType::Integer: case JsonType::Number:
        return numericEqual(left.text, right.text);
    case JsonType::Boolean: case JsonType::String:
        return left.text == right.text;
    case JsonType::Object:
        for (std::size_t index = 0; index < left.children.size(); ++index) {
            const auto& child = left.children[index];
            const auto& samePosition = right.children[index];
            const auto* match = child.name == samePosition.name ? &samePosition : right.find(child.name);
            if (!match || !equal(child, *match)) {
                return false;
            }
        }
        return true;
    case JsonType::Array:
        return std::equal(left.children.begin(), left.children.end(), right.children.begin(), equal);
    case JsonType::Null:
        return true;
    }
    return false;
}

bool isZero(std::string_view number) noexcept
{
    return number.substr(0, number.find_first_of("eE")).find_first_of("123456789") == std::string_view::npos;
}

bool withinUnitInterval(std::string_view number)
{
    if (!isNumber(number)) {
        return false;
    }
    const auto value = normalizeDecimal(number);
    if (value.digits.empty()) {
        return true;
    }
    if (value.negative) {
        return false;
    }
    const auto power = static_cast<std::ptrdiff_t>(value.digits.size() - 1);
    std::string exponent = value.exponent.negative ? "-" : "";
    exponent += value.exponent.digits;
    const auto leading = shiftExponent(exponent, power);
    return leading.negative || (leading.digits.empty() && value.digits == "1");
}

bool forbiddenIdentity(const Json& node)
{
    static constexpr std::array<std::string_view, 13> forbidden{
        "address", "bluetooth_address", "bt_address", "mac_address", "device_match",
        "device_id", "ble_device_id", "device_path", "hid_device_path", "raw_device_path",
        "device_token", "interface_id", "device_interface_id"
    };
    for (const auto& child : node.children) {
        if (node.type == JsonType::Object) {
            const auto key = folded(child.name);
            if (std::find(forbidden.begin(), forbidden.end(), key) != forbidden.end()) {
                return true;
            }
        }
        if (forbiddenIdentity(child)) {
            return true;
        }
    }
    return false;
}

std::size_t byteLimit(FileKind file) noexcept
{
    return (file == FileKind::Profiles ? 2u : 64u) * 1024u * 1024u;
}

bool hasBom(std::string_view image) noexcept
{
    return image.substr(0, kBom.size()) == kBom;
}

std::variant<Json, Issue> parse(FileKind file, const FileImage& image)
{
    if (std::holds_alternative<ReadError>(image)) {
        return Issue{file, Stage::Read, Reason::ReadFailed};
    }
    const auto* input = std::get_if<Present>(&image);
    if (std::holds_alternative<TooLarge>(image) || (input && input->bytes.size() > byteLimit(file))) {
        return Issue{file, Stage::Read, Reason::Capacity};
    }
    try {
        return input ? Parser(input->bytes).document() : object();
    } catch (const Reason reason) {
        return Issue{file, Stage::Decode, reason};
    } catch (const std::bad_alloc&) {
        return Issue{file, Stage::Decode, Reason::Capacity};
    }
}

std::string encode(FileKind file, const Json& node, bool bom)
{
    Encoder output(byteLimit(file));
    if (bom) {
        output.append(kBom);
    }
    output.value(node);
    return std::move(output.bytes);
}

namespace {

bool nonzeroLegacyFloat(std::string_view token)
{
    if (isZero(token)) {
        return false;
    }
    double value = 0.0;
    const char* const last = token.data() + token.size();
    const auto result = std::from_chars(token.data(), last, value);
    if (result.ec == std::errc::result_out_of_range) {
        if (token.front() == '-') {
            token.remove_prefix(1);
        }
        return !withinUnitInterval(token);
    }
    return result.ec == std::errc{} && result.ptr == last && value != 0.0;
}

} // namespace

bool truthy(const Json& value)
{
    switch (value.type) {
    case JsonType::Null: return false;
    case JsonType::Boolean: return value.text == "true";
    case JsonType::Integer: return !isZero(value.text);
    case JsonType::Number: return nonzeroLegacyFloat(value.text);
    case JsonType::String: return !value.text.empty();
    case JsonType::Array: case JsonType::Object: return !value.children.empty();
    }
    return false;
}

std::string trimmed(std::string_view value)
{
    std::size_t first = value.size();
    std::size_t end = 0;
    for (std::size_t offset = 0; offset < value.size();) {
        const auto start = offset;
        unsigned point = 0;
        if (!nextCodePoint(value, offset, point)) {
            return std::string(value);
        }
        if (!std::binary_search(std::begin(unicode15::kWhitespace), std::end(unicode15::kWhitespace), point)) {
            first = (std::min)(first, start);
            end = offset;
        }
    }
    return end == 0 ? std::string{} : std::string(value.substr(first, end - first));
}

std::string firstCharacters(std::string_view value, std::size_t count)
{
    std::size_t offset = 0;
    for (std::size_t index = 0; index < count && offset < value.size(); ++index) {
        unsigned point = 0;
        if (!nextCodePoint(value, offset, point)) {
            break;
        }
    }
    return std::string(value.substr(0, offset));
}

std::string decimalDigits(std::string_view value)
{
    std::string result;
    result.reserve(value.size());
    for (std::size_t offset = 0; offset < value.size();) {
        const auto start = offset;
        unsigned point = 0;
        if (!nextCodePoint(value, offset, point)) {
            return std::string(value);
        }
        const auto begin = std::begin(unicode15::kDecimalStarts);
        const auto next = std::upper_bound(begin, std::end(unicode15::kDecimalStarts), point);
        if (next != begin && point - next[-1] < 10) {
            result.push_back(static_cast<char>('0' + (point - next[-1])));
        } else {
            result.append(value.substr(start, offset - start));
        }
    }
    return result;
}

namespace {

std::optional<std::string> removeDigitSeparators(std::string_view value)
{
    std::string result;
    result.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        if (value[index] == '_') {
            if (index == 0 || index + 1 == value.size() || !asciiDigit(value[index - 1])
                || !asciiDigit(value[index + 1])) {
                return std::nullopt;
            }
        } else {
            result.push_back(value[index]);
        }
    }
    return result;
}

std::optional<int> boundedInteger(std::string_view text)
{
    const bool negative = !text.empty() && text.front() == '-';
    if (!text.empty() && (text.front() == '-' || text.front() == '+')) {
        text.remove_prefix(1);
    }
    if (text.empty()) {
        return std::nullopt;
    }
    int number = 0;
    for (const auto digit : text) {
        if (!asciiDigit(digit)) {
            return std::nullopt;
        }
        number = (std::min)(100, number * 10 + digit - '0');
    }
    return negative ? -number : number;
}

std::optional<std::string> coordinateString(std::string_view raw)
{
    const auto text = decimalDigits(trimmed(raw));
    const auto normalized = lowerTokens(text);
    if (normalized == "inf" || normalized == "+inf" || normalized == "infinity" || normalized == "+infinity") {
        return "1";
    }
    if (normalized == "-inf" || normalized == "-infinity") {
        return "0";
    }
    const auto stripped = removeDigitSeparators(text);
    if (!stripped) {
        return std::nullopt;
    }
    std::string_view token(*stripped);
    const bool negative = !token.empty() && token.front() == '-';
    if (!token.empty() && (token.front() == '-' || token.front() == '+')) {
        token.remove_prefix(1);
    }
    const auto exponent = token.find_first_of("eE");
    auto part = token.substr(0, exponent);
    if (part.find_first_of("0123456789") == std::string_view::npos) {
        return std::nullopt;
    }
    while (part.size() > 1 && part.front() == '0' && asciiDigit(part[1])) {
        part.remove_prefix(1);
    }
    std::string canonical = negative ? "-" : "";
    if (part.front() == '.') {
        canonical += '0';
    }
    canonical.append(part);
    if (part.back() == '.') {
        canonical += '0';
    }
    if (exponent != std::string_view::npos) {
        canonical.append(token.substr(exponent));
    }
    return isNumber(canonical) ? std::optional<std::string>(std::move(canonical)) : std::nullopt;
}

} // namespace

std::optional<int> legacyInteger(const Json& value)
{
    if (value.type == JsonType::Boolean) {
        return value.text == "true" ? 1 : 0;
    }
    if (value.type == JsonType::Integer) {
        return boundedInteger(value.text);
    }
    if (value.type == JsonType::String) {
        const auto stripped = removeDigitSeparators(decimalDigits(trimmed(value.text)));
        return stripped ? boundedInteger(*stripped) : std::nullopt;
    }
    if (value.type != JsonType::Number) {
        return std::nullopt;
    }
    double number = 0.0;
    auto token = std::string_view(value.text);
    const auto result = std::from_chars(token.data(), token.data() + token.size(), number);
    if (result.ec == std::errc::result_out_of_range) {
        if (token.front() == '-') {
            token.remove_prefix(1);
        }
        return withinUnitInterval(token) ? std::optional<int>(0) : std::nullopt;
    }
    if (result.ec != std::errc{} || !std::isfinite(number)) {
        return std::nullopt;
    }
    return static_cast<int>((std::clamp)(number, -100.0, 100.0));
}

std::optional<std::string> legacyCoordinate(const Json& value)
{
    if (value.type == JsonType::Boolean) {
        return value.text == "true" ? "1" : "0";
    }
    std::optional<std::string> token;
    if (value.type == JsonType::String) {
        token = coordinateString(value.text);
    } else if (value.type == JsonType::Integer || value.type == JsonType::Number) {
        token = value.text;
    }
    if (!token) {
        return std::nullopt;
    }
    if (withinUnitInterval(*token)) {
        return token;
    }
    return token->front() == '-' ? "0" : "1";
}

std::string folded(std::string_view value)
{
    std::string result;
    result.reserve(value.size());
    for (std::size_t offset = 0; offset < value.size();) {
        unsigned point = 0;
        if (!nextCodePoint(value, offset, point)) {
            return std::string(value);
        }
        const auto stop = std::end(unicode15::kFolds);
        const auto fold = std::lower_bound(std::begin(unicode15::kFolds), stop, point,
            [](const unicode15::Fold& item, unsigned source) { return item.source < source; });
        if (fold == stop || fold->source != point) {
            appendCodePoint(result, point);
        } else {
            for (const auto target : fold->output) {
                if (target == 0) {
                    break;
                }
                appendCodePoint(result, target);
            }
        }
    }
    return result;
}

std::string lowerTokens(std::string_view value)
{
    std::string result;
    result.reserve(value.size());
    for (std::size_t offset = 0; offset < value.size();) {
        unsigned point = 0;
        if (!nextCodePoint(value, offset, point)) {
            return std::string(value);
        }
        if (point >= 'A' && point <= 'Z') {
            point += 'a' - 'A';
        } else if (point == 0x212a) {
            // Only code points whose legacy lowercase is an ASCII vocabulary match matter.
            point = 'k';
        }
        appendCodePoint(result, point);
    }
    return result;
}

std::size_t characterCount(std::string_view value) noexcept
{
    std::size_t count = 0;
    for (const auto byte : value) {
        if ((static_cast<unsigned char>(byte) & 0xc0) != 0x80) {
            ++count;
        }
    }
    return count;
}

bool hasControl(std::string_view value) noexcept
{
    return std::any_of(value.begin(), value.end(), [](char byte) {
        return static_cast<unsigned char>(byte) < 32;
    });
}

} // namespace motedeck::config::detail
