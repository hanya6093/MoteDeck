#include "process/fixture.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fcntl.h>
#include <io.h>
#include <new>
#include <utility>

#include <QCoreApplication>
#include <QDir>
#include <QUuid>

namespace motedeck::process::test {
namespace {

MappedView<const LaunchDescription> launch;
MappedView<FixtureResult> resultView;
Handle stopEvent;
Handle sandboxRoot;
bool initialized = false;

HANDLE launchHandle() noexcept
{
    const wchar_t* command = ::GetCommandLineW();
    if (*command != L'"') {
        return nullptr;
    }
    const wchar_t* closing = std::wcschr(command + 1, L'"');
    if (!closing || closing[1] != L' ' || closing[2] < L'0' || closing[2] > L'9') {
        return nullptr;
    }
    wchar_t* end = nullptr;
    errno = 0;
    const auto value = std::wcstoull(closing + 2, &end, 10);
    if (errno || *end || !value) {
        return nullptr;
    }
    return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(value));
}

bool bindCrtStream(FILE* stream, HANDLE standard) noexcept
{
    const int previous = _fileno(stream);
    if (previous >= 0 && _get_osfhandle(previous) == reinterpret_cast<std::intptr_t>(standard)) {
        return _setmode(previous, _O_BINARY) != -1;
    }

    HANDLE copy = nullptr;
    if (!::DuplicateHandle(::GetCurrentProcess(), standard, ::GetCurrentProcess(), &copy,
                           0, FALSE, DUPLICATE_SAME_ACCESS)) {
        return false;
    }
    const int source = _open_osfhandle(reinterpret_cast<std::intptr_t>(copy), _O_BINARY | _O_WRONLY);
    if (source < 0) {
        ::CloseHandle(copy);
        return false;
    }
    FILE* rebound = nullptr;
    const bool opened = freopen_s(&rebound, "NUL", "wb", stream) == 0 && rebound;
    const bool bound = opened && _dup2(source, _fileno(rebound)) == 0;
    _close(source);
    return bound;
}

bool probeStream(ProcessRole role, Stream stream, HANDLE standard, FILE* crt)
{
    if (::GetFileType(standard) != FILE_TYPE_PIPE) {
        return false;
    }
    const auto system = streamMarker(role, stream, WritePath::System);
    const auto buffered = streamMarker(role, stream, WritePath::Crt);
    auto& counts = evidence().writes[static_cast<std::size_t>(stream)];
    DWORD written = 0;
    if (::WriteFile(standard, system.data(), static_cast<DWORD>(system.size()), &written, nullptr)
        && written == system.size()) {
        ++counts[static_cast<std::size_t>(WritePath::System)];
    }
    if (bindCrtStream(crt, standard) && std::fwrite(buffered.data(), 1, buffered.size(), crt) == buffered.size()
        && std::fflush(crt) == 0) {
        ++counts[static_cast<std::size_t>(WritePath::Crt)];
    }
    return counts[0] == 1 && counts[1] == 1;
}

template<std::size_t Size>
std::wstring_view fieldValue(const std::array<wchar_t, Size>& field) noexcept
{
    const auto end = std::find(field.begin(), field.end(), L'\0');
    if (end == field.end() || std::any_of(end, field.end(), [](wchar_t character) { return character != L'\0'; })) {
        return {};
    }
    return {field.data(), static_cast<std::size_t>(end - field.begin())};
}

bool validTestPrefix(std::wstring_view prefix)
{
    constexpr std::wstring_view stem = L"Local\\MoteDeck.Diagnostics.Test.";
    if (prefix.size() != stem.size() + 36 || prefix.substr(0, stem.size()) != stem) {
        return false;
    }
    const auto token = QString::fromWCharArray(prefix.data() + stem.size(), 36);
    const QUuid uuid{token};
    return !uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == token;
}

bool validSandbox(HANDLE root, std::wstring_view spelling)
{
    namespace native = windows::diagnostics_detail;
    const auto path = native::parseLocalPath(std::filesystem::path{spelling});
    const auto temp = native::parseLocalPath(std::filesystem::path{QDir::tempPath().toStdWString()});
    const auto inherited = native::identifyFile(root, true);
    if (!path || !temp || !inherited || path->components.size() != temp->components.size() + 1) {
        return false;
    }
    const auto named = native::pinDirectories(*path, path->components.size());
    const auto parent = native::pinDirectories(*temp, temp->components.size());
    return named.status == native::PathStatus::Ready && parent.status == native::PathStatus::Ready
        && native::sameFile(named.parent().identity, *inherited)
        && native::sameFile(named.directories[named.directories.size() - 2].identity, parent.parent().identity);
}

} // namespace

bool openFixture(ProcessRole role, Image image) noexcept
{
    if (initialized) {
        return evidence().role == role && evidence().image == image;
    }
    Handle inherited{launchHandle()};
    if (!inherited || !launch.open(inherited.get(), FILE_MAP_READ)) {
        return false;
    }
    const auto& fields = launch.get();
    if (fields.version != kVersion || fields.descriptionSize != sizeof(LaunchDescription)
        || fields.resultSize != sizeof(FixtureResult) || fields.role != role || fields.image != image
        || fields.resultMapping == 0 || fields.resultMapping == reinterpret_cast<std::uintptr_t>(inherited.get())) {
        return false;
    }
    Handle received{reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(fields.resultMapping))};
    if (!resultView.open(received.get(), FILE_MAP_WRITE)) {
        return false;
    }
    auto& observed = *new (&resultView.get()) FixtureResult{};
    observed.version = kVersion;
    observed.role = role;
    observed.image = image;
    observed.mainThread = ::GetCurrentThreadId();
    initialized = true;
    return true;
}

bool confirmFixture(ProcessRole role, Image image) noexcept
{
    if (!openFixture(role, image)) {
        return false;
    }
    const auto& fields = description();
    const auto descriptor = reinterpret_cast<std::uintptr_t>(launchHandle());
    if (!fields.stopEvent || !fields.sandboxRoot || fields.stopEvent == fields.sandboxRoot
        || fields.stopEvent == fields.resultMapping || fields.sandboxRoot == fields.resultMapping
        || fields.stopEvent == descriptor || fields.sandboxRoot == descriptor
        || (fields.exitScenario != ExitScenario::Idle && fields.exitScenario != ExitScenario::RepeatedExit
            && fields.exitScenario != ExitScenario::LateBridge)
        || fields.translationScenario >= TranslationScenario::Count
        || (fields.translationScenario != TranslationScenario::Normal
            && (fields.role != ProcessRole::Widget && fields.role != ProcessRole::Service))
        || (fields.translationScenario >= TranslationScenario::KeysFull && fields.role != ProcessRole::Service)) {
        return false;
    }
    if (fields.channel.scenario >= ChannelScenario::Count
        || (fields.channel.scenario != ChannelScenario::None && (image != Image::Regular || role == ProcessRole::Receiver
            || fields.exitScenario != ExitScenario::Idle || fields.translationScenario != TranslationScenario::Normal))
        || (stopOpenProbe(fields.channel.scenario) && role != ProcessRole::Watchdog)) {
        return false;
    }
    Handle stop{reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(fields.stopEvent))};
    Handle root{reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(fields.sandboxRoot))};
    // The launcher starts a manual-reset event signalled. ResetEvent verifies the object type and arms the stop slot.
    if (::WaitForSingleObject(stop.get(), 0) != WAIT_OBJECT_0 || !::ResetEvent(stop.get())
        || ::WaitForSingleObject(stop.get(), 0) != WAIT_TIMEOUT) {
        return false;
    }
    try {
        if (!validTestPrefix(fieldValue(fields.prefix)) || !validSandbox(root.get(), fieldValue(fields.root))) {
            return false;
        }
    } catch (...) {
        return false;
    }
    stopEvent = std::move(stop);
    sandboxRoot = std::move(root);
    evidence().descriptorVerified = true;
    return true;
}

bool writeStreamProbes(ProcessRole role) noexcept
{
    try {
        const HANDLE output = ::GetStdHandle(STD_OUTPUT_HANDLE);
        const HANDLE errors = ::GetStdHandle(STD_ERROR_HANDLE);
        if (output == errors || ::GetFileType(::GetStdHandle(STD_INPUT_HANDLE)) != FILE_TYPE_CHAR) {
            return false;
        }
        const bool outputWritten = probeStream(role, Stream::Output, output, stdout);
        const bool errorsWritten = probeStream(role, Stream::Error, errors, stderr);
        return outputWritten && errorsWritten;
    } catch (...) {
        return false;
    }
}

bool fixtureIsOpen() noexcept
{
    return initialized;
}

bool fixtureStopRequested() noexcept
{
    return ::WaitForSingleObject(stopEvent.get(), 0) == WAIT_OBJECT_0;
}

const LaunchDescription& description() noexcept
{
    return launch.get();
}

FixtureResult& evidence() noexcept
{
    return resultView.get();
}

int finishFixture(const app::EntryResult& result) noexcept
{
    if (!initialized) {
        return EXIT_FAILURE;
    }
    evidence().applicationGone = QCoreApplication::instance() == nullptr;
    evidence().exit = result;
    stopEvent.reset();
    sandboxRoot.reset();
    resultView.reset();
    launch.reset();
    initialized = false;
    return result.exitCode();
}

} // namespace motedeck::process::test
