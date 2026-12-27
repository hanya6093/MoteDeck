#include "process/channel_fixture.h"

#include <atomic>

#include <QtGlobal>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

#include "common/diagnostics/qt_log_guard_observation.h"

namespace motedeck::process::test {

std::unique_ptr<ChannelFixture> makeChannelFixture(ProcessRole)
{
    return {};
}

namespace {

std::atomic<unsigned> previousHits{0};
QtMessageHandler original = nullptr;
bool previousInstalled = false;

void knownPrevious(QtMsgType, const QMessageLogContext&, const QString&) noexcept
{
    previousHits.fetch_add(1, std::memory_order_relaxed);
}

#if defined(_MSC_VER) && defined(_DEBUG)
std::atomic<unsigned> narrowHits{0};
std::atomic<unsigned> wideHits{0};
std::atomic<bool> wideProbe{false};
bool narrowInstalled = false;
bool wideInstalled = false;

int __cdecl countNarrow(int kind, char*, int* result) noexcept
{
    if (kind != _CRT_ERROR || wideProbe.load(std::memory_order_relaxed)) {
        return 0;
    }
    narrowHits.fetch_add(1, std::memory_order_relaxed);
    *result = -1;
    return 1;
}

int __cdecl countWide(int kind, wchar_t*, int* result) noexcept
{
    if (kind != _CRT_ERROR) {
        return 0;
    }
    wideHits.fetch_add(1, std::memory_order_relaxed);
    *result = -1;
    return 1;
}

bool installCrtObservers() noexcept
{
    narrowInstalled = _CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, countNarrow) >= 0;
    if (narrowInstalled) {
        wideInstalled = _CrtSetReportHookW2(_CRT_RPTHOOK_INSTALL, countWide) >= 0;
    }
    return narrowInstalled && wideInstalled;
}

bool removeCrtObservers() noexcept
{
    const bool wideRemoved = wideInstalled && _CrtSetReportHookW2(_CRT_RPTHOOK_REMOVE, countWide) >= 0;
    const bool narrowRemoved = narrowInstalled && _CrtSetReportHook2(_CRT_RPTHOOK_REMOVE, countNarrow) >= 0;
    return wideRemoved && narrowRemoved;
}

std::array<unsigned, 2> probeCrt() noexcept
{
    const auto narrowBefore = narrowHits.load(std::memory_order_relaxed);
    const auto wideBefore = wideHits.load(std::memory_order_relaxed);
    _CrtDbgReport(_CRT_ERROR, nullptr, 0, nullptr, "%s", kSensitiveMarkers[1]);
    wideProbe.store(true, std::memory_order_relaxed);
    _CrtDbgReportW(_CRT_ERROR, nullptr, 0, nullptr, L"%s", L"fixture-token-b1ab");
    wideProbe.store(false, std::memory_order_relaxed);
    return {narrowHits.load(std::memory_order_relaxed) - narrowBefore,
            wideHits.load(std::memory_order_relaxed) - wideBefore};
}
#else
bool installCrtObservers() noexcept { return true; }
bool removeCrtObservers() noexcept { return true; }
std::array<unsigned, 2> probeCrt() noexcept { return {}; }
#endif

void probeQt(std::size_t slot) noexcept
{
    const auto before = diagnostics::test::silentQtMessageCount();
    syntheticWarning();
    evidence().silentHits[slot] = diagnostics::test::silentQtMessageCount() - before;
}

} // namespace

Image fixtureImage() noexcept
{
    return Image::Guard;
}

void observeQtPhase(app::EntryPhase phase) noexcept
{
    switch (phase) {
    case app::EntryPhase::ApplicationCreated:
        probeQt(0);
        evidence().protectedCrtHits = probeCrt();
        break;
    case app::EntryPhase::BridgeBound:
        probeQt(1);
        break;
    case app::EntryPhase::BridgeUnbound:
        probeQt(2);
        break;
    default:
        break;
    }
}

bool enterObservedBoundary(ProcessRole role) noexcept
{
    if (!openFixture(role, Image::Guard) || !writeStreamProbes(role)) {
        return false;
    }
    original = qInstallMessageHandler(knownPrevious);
    previousInstalled = true;
    return installCrtObservers();
}

int leaveObservedBoundary(const app::EntryResult& result) noexcept
{
    if (fixtureIsOpen() && previousInstalled) {
        evidence().previousHits = previousHits.load(std::memory_order_relaxed);
        evidence().previousRestored = qInstallMessageHandler(original) == knownPrevious;
        if (result.guardRestored) {
            evidence().restoredCrtHits = probeCrt();
        }
        evidence().crtObserversRestored = removeCrtObservers();
    }
    return finishFixture(result);
}

} // namespace motedeck::process::test

namespace motedeck::app {

bool enterProcessBoundary(ProcessRole role) noexcept
{
    return process::test::enterObservedBoundary(role);
}

int leaveProcessBoundary(ProcessRole, const EntryResult& result) noexcept
{
    return process::test::leaveObservedBoundary(result);
}

} // namespace motedeck::app
