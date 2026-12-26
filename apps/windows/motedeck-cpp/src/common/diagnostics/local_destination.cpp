#include "common/diagnostics/local_destination.h"

namespace motedeck::diagnostics::detail {
namespace {

constexpr std::wstring_view kSeparators = L"/\\";

wchar_t upperAscii(wchar_t character) noexcept
{
    return character >= L'a' && character <= L'z' ? character - L'a' + L'A' : character;
}

bool sameAscii(std::wstring_view spelling, std::wstring_view uppercase) noexcept
{
    if (spelling.size() != uppercase.size()) {
        return false;
    }
    for (std::size_t index = 0; index < spelling.size(); ++index) {
        if (upperAscii(spelling[index]) != uppercase[index]) {
            return false;
        }
    }
    return true;
}

bool reservedName(std::wstring_view name) noexcept
{
    auto stem = name.substr(0, name.find(L'.'));
    while (!stem.empty() && stem.back() == L' ') {
        stem.remove_suffix(1);
    }
    if (sameAscii(stem, L"CON") || sameAscii(stem, L"PRN") || sameAscii(stem, L"AUX")
        || sameAscii(stem, L"NUL") || sameAscii(stem, L"CONIN$") || sameAscii(stem, L"CONOUT$")) {
        return true;
    }
    constexpr std::wstring_view deviceDigits = L"0123456789\u00b9\u00b2\u00b3";
    return stem.size() == 4 && deviceDigits.find(stem.back()) != std::wstring_view::npos
        && (sameAscii(stem.substr(0, 3), L"COM") || sameAscii(stem.substr(0, 3), L"LPT"));
}

bool ordinaryName(std::wstring_view name) noexcept
{
    if (name.empty() || name.back() == L'.' || name.back() == L' '
        || name.find_first_of(L"<>:\"|?*") != std::wstring_view::npos || reservedName(name)) {
        return false;
    }
    for (const auto character : name) {
        if (character < 32) {
            return false;
        }
    }
    return true;
}

} // namespace

bool hasLocalPathSyntax(std::wstring_view path) noexcept
{
    if (path.size() < 3 || path.size() > 32760 || path[1] != L':'
        || kSeparators.find(path[2]) == std::wstring_view::npos) {
        return false;
    }
    const auto drive = upperAscii(path.front());
    if (drive < L'A' || drive > L'Z') {
        return false;
    }
    path.remove_prefix(3);
    if (path.empty()) {
        return true;
    }
    for (;;) {
        const auto separator = path.find_first_of(kSeparators);
        if (!ordinaryName(path.substr(0, separator))) {
            return false;
        }
        if (separator == std::wstring_view::npos) {
            return true;
        }
        path.remove_prefix(separator + 1);
    }
}

bool hasZipDestinationSyntax(std::wstring_view path) noexcept
{
    return path.size() >= 7 && sameAscii(path.substr(path.size() - 4), L".ZIP") && hasLocalPathSyntax(path);
}

} // namespace motedeck::diagnostics::detail
