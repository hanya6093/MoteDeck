#include "platform/windows/device/hid/hardware_ids.h"

#include "device/discovery/query_control.h"

#include <algorithm>
#include <array>

namespace motedeck::device::hid_detail {
namespace {

wchar_t lowerAscii(wchar_t value) noexcept
{
    return value >= L'A' && value <= L'Z' ? static_cast<wchar_t>(value - L'A' + L'a') : value;
}

bool sameAscii(wchar_t left, wchar_t right) noexcept
{
    return lowerAscii(left) == lowerAscii(right);
}

bool consume(std::wstring_view& input, std::wstring_view prefix) noexcept
{
    if (input.size() < prefix.size() || !std::equal(prefix.begin(), prefix.end(), input.begin(), sameAscii)) {
        return false;
    }
    input.remove_prefix(prefix.size());
    return true;
}

int hexDigit(wchar_t value) noexcept
{
    value = lowerAscii(value);
    if (value >= L'0' && value <= L'9') {
        return value - L'0';
    }
    if (value >= L'a' && value <= L'f') {
        return value - L'a' + 10;
    }
    return -1;
}

std::optional<std::uint32_t> readHex(std::wstring_view& input, std::size_t width) noexcept
{
    if (input.size() < width) {
        return std::nullopt;
    }
    std::uint32_t value = 0;
    for (const auto unit : input.substr(0, width)) {
        const int digit = hexDigit(unit);
        if (digit < 0) {
            return std::nullopt;
        }
        value = (value << 4) | static_cast<std::uint32_t>(digit);
    }
    input.remove_prefix(width);
    return value;
}

bool optionalHex(std::wstring_view& input, std::wstring_view prefix, std::size_t width) noexcept
{
    return !consume(input, prefix) || readHex(input, width).has_value();
}

struct ParsedModel {
    std::uint16_t vid;
    std::uint16_t pid;
    std::optional<std::uint16_t> revision;
};

std::optional<ParsedModel> parseModel(std::wstring_view id) noexcept
{
    const bool hid = consume(id, L"HID\\VID_");
    if (!hid) {
        if (!(consume(id, L"BTHLEDEVICE\\{00001812-0000-1000-8000-00805f9b34fb}_")
              || consume(id, L"HID\\{00001812-0000-1000-8000-00805f9b34fb}_"))
            || !consume(id, L"DEV_VID&") || !readHex(id, 2)) {
            return std::nullopt;
        }
    }

    const auto vid = readHex(id, 4);
    if (!vid || !consume(id, hid ? L"&PID_" : L"_PID&")) {
        return std::nullopt;
    }
    const auto pid = readHex(id, 4);
    if (!pid) {
        return std::nullopt;
    }
    ParsedModel model{static_cast<std::uint16_t>(*vid), static_cast<std::uint16_t>(*pid), {}};
    if (consume(id, hid ? L"&REV_" : L"_REV&")) {
        const auto revision = readHex(id, 4);
        if (!revision) {
            return std::nullopt;
        }
        model.revision = static_cast<std::uint16_t>(*revision);
    }
    if (!(hid ? optionalHex(id, L"&MI_", 2) : optionalHex(id, L"_C", 8))
        || !optionalHex(id, L"&Col", 2) || !id.empty()) {
        return std::nullopt;
    }
    return model;
}

bool isCategory(std::wstring_view id) noexcept
{
    if (consume(id, L"HID_DEVICE_UP:")) {
        return readHex(id, 4) && consume(id, L"_U:") && readHex(id, 4) && id.empty();
    }
    if (consume(id, L"HID_DEVICE_SYSTEM_")) {
        constexpr std::array<std::wstring_view, 5> categories{
            L"MOUSE", L"GAME", L"KEYBOARD", L"CONTROL", L"CONSUMER"
        };
        for (const auto category : categories) {
            if (id.size() == category.size() && std::equal(id.begin(), id.end(), category.begin(), sameAscii)) {
                return true;
            }
        }
        return false;
    }
    return consume(id, L"HID_DEVICE") && id.empty();
}

bool isZero(wchar_t value) noexcept
{
    return value == L'\0';
}

bool isStringList(std::wstring_view ids) noexcept
{
    if (ids.size() < 2 || ids[ids.size() - 2] != L'\0' || ids.back() != L'\0') {
        return false;
    }
    if (ids.front() == L'\0') {
        return std::all_of(ids.begin(), ids.end(), isZero);
    }
    const auto end = ids.find(std::wstring_view(L"\0\0", 2));
    return std::all_of(ids.begin() + end, ids.end(), isZero);
}

bool supportedFamily(const ParsedModel& model) noexcept
{
    return model.vid == 0x18d1 && (model.pid == 0x9450 || model.pid == 0x9451);
}

} // namespace

HardwareResult inspectHardwareIds(std::wstring_view ids, const QueryControl& control) noexcept
{
    if (!isStringList(ids)) {
        return Failure{Step::Hardware, Reason::Malformed};
    }
    std::optional<ParsedModel> common;
    bool conflict = false;
    while (ids.front() != L'\0') {
        if (const auto stopped = control.interruption()) {
            return *stopped;
        }
        const auto length = ids.find(L'\0');
        const auto id = ids.substr(0, length);
        ids.remove_prefix(length + 1);
        if (isCategory(id)) {
            continue;
        }
        const auto model = parseModel(id);
        if (!model) {
            return Failure{Step::Hardware, Reason::Unconfirmed};
        }
        if (!common) {
            common = model;
            continue;
        }
        conflict = conflict || model->vid != common->vid || model->pid != common->pid
            || (common->revision && model->revision && common->revision != model->revision);
        if (!common->revision) {
            common->revision = model->revision;
        }
    }
    if (conflict) {
        return Failure{Step::Hardware, Reason::IdentityConflict};
    }
    if (!common) {
        return Failure{Step::Hardware, Reason::Unconfirmed};
    }
    if (!supportedFamily(*common)) {
        return std::optional<HardwareModel>{};
    }
    if (!common->revision) {
        return Failure{Step::Hardware, Reason::Unconfirmed};
    }
    return std::optional<HardwareModel>{{common->vid, common->pid, *common->revision}};
}

} // namespace motedeck::device::hid_detail
