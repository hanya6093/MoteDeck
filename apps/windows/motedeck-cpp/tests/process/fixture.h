#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "app/process/entry.h"
#include "platform/windows/diagnostics/windows_files.h"

namespace motedeck::process::test {

using windows::diagnostics_detail::Handle;

template<typename T>
class MappedView {
public:
    MappedView() noexcept = default;
    ~MappedView() { reset(); }
    MappedView(const MappedView&) = delete;
    MappedView& operator=(const MappedView&) = delete;

    bool open(HANDLE mapping, DWORD access) noexcept
    {
        reset();
        data_ = static_cast<T*>(::MapViewOfFile(mapping, access, 0, 0, sizeof(T)));
        return data_ != nullptr;
    }

    void reset() noexcept
    {
        if (data_) {
            ::UnmapViewOfFile(data_);
            data_ = nullptr;
        }
    }

    explicit operator bool() const noexcept { return data_ != nullptr; }
    T& get() const noexcept { return *data_; }

private:
    T* data_ = nullptr;
};

enum class Image : std::uint32_t { Regular, Guard };
enum class ExitScenario : std::uint32_t { Idle, RepeatedExit, LateBridge };
enum class TranslationScenario : std::uint32_t {
    Normal, ReadyFirst, ReclaimFirst,
    StopBeforeLaunch, ExitBeforeLaunch, StopDuringRead, ExitDuringRead, ExitAtHandoff,
    StopBeforeDelivery, StopAfterReclaim, StopAfterReady, StopInInstall, StopAfterStart,
    RejectPromise, ThrowLaunch, InvalidFuture, DeferredFuture, ThrowGet, MissingStandard, MissingApplication,
    FailedReadyFirst, FailedReclaimFirst, FailedStopReading, FailedStopBeforeReclaim,
    KeysFull, KeysNoAction, KeysNoDefault, KeysNoFirst, Count
};
enum class TranslationPhase : std::size_t {
    Started, Ready, Forwarded, Cancelled, Stopped, Destroyed, Checkpoint, Responsiveness,
    BeforeLaunch, BeforeDelivery, BeforeReclaim, DeferredExecuted, LateForwardAttempt, Count
};
enum class Stream : std::size_t { Output, Error };
enum class WritePath : std::size_t { System, Crt };
enum class ChannelScenario : std::uint32_t {
    None, Normal, Absent, Rejected, Business, TraceFirst, TraceSecond, Detailed,
    ProcessStopFirst, RuntimeStopFirst, ProcessStopAfterHealth, RuntimeStopAfterHealth, StopAfterAdmission, Count
};

constexpr bool stopOpenProbe(ChannelScenario scenario) noexcept
{
    return scenario >= ChannelScenario::ProcessStopFirst && scenario <= ChannelScenario::StopAfterAdmission;
}

constexpr bool stopProbeHasHealth(ChannelScenario scenario) noexcept
{
    return scenario == ChannelScenario::ProcessStopAfterHealth || scenario == ChannelScenario::RuntimeStopAfterHealth;
}
enum class ChannelGate : std::size_t {
    WatchdogReady, ServiceReady, ServiceStop, ServiceExited, Query, QueryDone,
    Pulse, PulseDone, StateChange, StateChanged, Count
};

inline constexpr std::uint32_t kVersion = 5;
inline constexpr auto kPhaseCount = static_cast<std::size_t>(app::EntryPhase::Count);

struct ChannelLaunch {
    ChannelScenario scenario{};
    std::array<std::uint64_t, static_cast<std::size_t>(ChannelGate::Count)> gates{};
    std::array<wchar_t, 96> pipePrefix{};
    std::uint64_t serviceResult{};
    std::uint64_t watchdogPeer{};
};

struct LaunchDescription {
    std::uint32_t version;
    std::uint32_t descriptionSize;
    std::uint32_t resultSize;
    ProcessRole role;
    Image image;
    ExitScenario exitScenario;
    TranslationScenario translationScenario;
    std::uint64_t resultMapping;
    std::uint64_t stopEvent;
    std::uint64_t sandboxRoot;
    std::array<wchar_t, 1024> root;
    std::array<wchar_t, 96> prefix;
    ChannelLaunch channel;
};

struct PhaseEvidence {
    unsigned count = 0;
    unsigned sequence = 0;
    DWORD thread = 0;
};

struct DebugEvidence {
    std::uint32_t bytes = 0;
    std::uint32_t attempts = 0;
    bool positiveSample = false;
    bool invalid = false;
};

struct ResourceNoticeEvidence {
    unsigned kind = 0;
    unsigned result = 0;
    unsigned error = 0;
    DWORD thread = 0;
};

struct TranslationEvidence {
    std::array<PhaseEvidence, static_cast<std::size_t>(TranslationPhase::Count)> phases{};
    std::array<PhaseEvidence, 9> work{};
    std::array<PhaseEvidence, 2> reads{};
    std::array<PhaseEvidence, 2> installed{};
    std::array<PhaseEvidence, 2> removed{};
    std::array<ResourceNoticeEvidence, 4> notices{};
    unsigned noticeCount = 0;
    unsigned gateTimeouts = 0;
    unsigned language = 0;
    bool admittedEarly = false;
    bool textVerified = false;
    bool sourceRestored = false;
};

struct QueryEvidence {
    std::uint64_t round{};
    unsigned step{};
    int present = -1;
    int receiving = -1;
};

struct StopOpenEvidence {
    std::array<unsigned, 4> management{};
    std::array<unsigned, 4> health{};
    unsigned identityChecks{};
    unsigned nativeOpens{};
    unsigned availability{};
    unsigned queries{};
    unsigned submitResult{};
    bool processStopOnly{};
    bool runtimeStopOnly{};
    bool completed{};
};

struct ChannelEvidence {
    std::array<std::array<unsigned, 4>, 3> endpoints{};
    std::array<std::array<unsigned, 3>, 3> requests{};
    std::array<QueryEvidence, 3> rounds{};
    unsigned completedQueries{};
    unsigned submittedQueries{};
    unsigned pulses{};
    unsigned stateChanges{};
    unsigned wireRecords{};
    unsigned serviceStarts{};
    unsigned detailProbes{};
    DWORD serviceExitCode = STILL_ACTIVE;
    bool pulseOnMain{};
    bool resourcesReturned{};
    bool localWitness{};
    bool rejectedFrame{};
    bool serviceStreamsExact{};
    bool invalid{};
    StopOpenEvidence stopOpen;
};

struct FixtureResult {
    std::uint32_t version = 0;
    ProcessRole role{};
    Image image{};
    DWORD mainThread = 0;
    std::array<PhaseEvidence, kPhaseCount> phases{};
    TranslationEvidence translation;
    ChannelEvidence channels;
    PhaseEvidence windowDestroyed;
    std::array<std::array<unsigned, 2>, 2> writes{};
    std::array<std::uint64_t, 3> silentHits{};
    unsigned previousHits = 0;
    std::array<unsigned, 2> protectedCrtHits{};
    std::array<unsigned, 2> restoredCrtHits{};
    bool crtObserversRestored = false;
    bool previousRestored = false;
    DebugEvidence debug;
    unsigned windows = 0;
    unsigned externalExits = 0;
    app::WindowState window{};
    bool offscreen = false;
    bool pluginVerified = false;
    bool descriptorVerified = false;
    bool lateBridgeReleased = false;
    bool applicationVerified = false;
    bool applicationGone = false;
    app::EntryResult exit;
};

inline constexpr std::array kSensitiveMarkers{
    "fixture-device-3086", "fixture-token-b1ab", "fixture-path-3290",
    "fixture-text-2528", "fixture-key-ea70", "injectedx"
};

std::string streamMarker(ProcessRole role, Stream stream, WritePath path);
bool containsMarker(std::string_view bytes);
void syntheticWarning();
void recordPhase(PhaseEvidence& phase) noexcept;

Image fixtureImage() noexcept;
void observeQtPhase(app::EntryPhase phase) noexcept;

bool openFixture(ProcessRole role, Image image) noexcept;
bool confirmFixture(ProcessRole role, Image image) noexcept;
bool writeStreamProbes(ProcessRole role) noexcept;
bool fixtureIsOpen() noexcept;
bool fixtureStopRequested() noexcept;
const LaunchDescription& description() noexcept;
FixtureResult& evidence() noexcept;
int finishFixture(const app::EntryResult& result) noexcept;

bool inspectDebugLine(ProcessRole role, std::string_view line, DebugEvidence& evidence) noexcept;
std::unique_ptr<diagnostics::LogPlatform> makeObservedPlatform(ProcessRole role);

} // namespace motedeck::process::test
