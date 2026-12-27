#include "pipe_fixtures.h"
#include "windows_pipe_factory.h"
#include "windows_resource_observation.h"
#include "platform/windows/ipc/windows_pipe_policy.h"

#include <gtest/gtest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <tlhelp32.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <initializer_list>
#include <mutex>
#include <thread>

namespace motedeck::ipc::test {
namespace {

using namespace std::chrono_literals;

struct ProcessTotals {
    unsigned handles{};
    unsigned threads{};
    bool valid{};
};

constexpr std::size_t threadMemberCapacity = 256;
constexpr std::size_t memberSampleCapacity = 5;

struct ThreadMembers {
    std::array<DWORD, threadMemberCapacity> ids{};
    std::size_t recorded{};
    DWORD caller{};
    bool enumerationComplete{};
    bool snapshotClosed{};
    bool callerObserved{};
    bool overflow{};

    void append(DWORD id) noexcept
    {
        if (recorded == ids.size()) {
            overflow = true;
            return;
        }
        ids[recorded++] = id;
    }
};

class ThreadSnapshot final {
public:
    explicit ThreadSnapshot(HANDLE value) noexcept : value_(value),
        slot_(recordHandleAcquired(ResourceKind::ThreadSnapshot, reinterpret_cast<std::uintptr_t>(value))) {}

    ~ThreadSnapshot() { close(); }
    ThreadSnapshot(const ThreadSnapshot&) = delete;
    ThreadSnapshot& operator=(const ThreadSnapshot&) = delete;
    HANDLE get() const noexcept { return value_; }

    bool close() noexcept
    {
        if (value_ == INVALID_HANDLE_VALUE) { return true; }
        const bool closed = CloseHandle(value_) != FALSE;
        recordHandleClosed(slot_, reinterpret_cast<std::uintptr_t>(value_), closed);
        if (closed) { value_ = INVALID_HANDLE_VALUE; }
        return closed;
    }

private:
    HANDLE value_;
    ObservationSlot slot_;
};

std::optional<unsigned> processThreadCount(ThreadMembers* members)
{
    ThreadSnapshot snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0));
    if (snapshot.get() == INVALID_HANDLE_VALUE) { return std::nullopt; }

    THREADENTRY32 entry{sizeof(THREADENTRY32)};
    const auto pid = GetCurrentProcessId();
    const auto caller = GetCurrentThreadId();
    if (members) { members->caller = caller; }
    constexpr auto ownerFieldEnd = offsetof(THREADENTRY32, th32OwnerProcessID) + sizeof(DWORD);
    unsigned count{};
    bool foundCaller{};
    auto enumerated = Thread32First(snapshot.get(), &entry) != FALSE;
    if (enumerated) {
        for (;;) {
            if (entry.dwSize < ownerFieldEnd) {
                enumerated = false;
                break;
            }
            if (entry.th32OwnerProcessID == pid) {
                ++count;
                foundCaller = foundCaller || (entry.th32ThreadID == caller);
                if (members) { members->append(entry.th32ThreadID); }
            }
            entry.dwSize = sizeof(entry);
            if (!Thread32Next(snapshot.get(), &entry)) {
                enumerated = GetLastError() == ERROR_NO_MORE_FILES;
                break;
            }
        }
    }
    const auto closed = snapshot.close();
    if (members) {
        members->enumerationComplete = enumerated;
        members->snapshotClosed = closed;
        members->callerObserved = foundCaller;
    }
    return enumerated && closed && foundCaller ? std::optional<unsigned>{count} : std::nullopt;
}

ProcessTotals sampleProcess(ThreadMembers* members)
{
    DWORD handles{};
    const auto handlesRead = GetProcessHandleCount(GetCurrentProcess(), &handles) != FALSE;
    const auto threads = processThreadCount(members);
    return {static_cast<unsigned>(handles), threads.value_or(0), handlesRead && threads.has_value()};
}

enum class Stage {
    CountControl, ColdStart, MainRandomReady, WorkerRandomReady, MainRandomRepeated, WorkerRandomRepeated,
    NamespaceReady, RawPairDestroyed, AllChannelsOpen, HealthReconnected, WaitClosed, ScenarioDestroyed,
};

const char* stageName(Stage stage) noexcept
{
    switch (stage) {
    case Stage::CountControl: return "CountControl";
    case Stage::ColdStart: return "ColdStart";
    case Stage::MainRandomReady: return "MainRandomReady";
    case Stage::WorkerRandomReady: return "WorkerRandomReady";
    case Stage::MainRandomRepeated: return "MainRandomRepeated";
    case Stage::WorkerRandomRepeated: return "WorkerRandomRepeated";
    case Stage::NamespaceReady: return "NamespaceReady";
    case Stage::RawPairDestroyed: return "RawPairDestroyed";
    case Stage::AllChannelsOpen: return "AllChannelsOpen";
    case Stage::HealthReconnected: return "HealthReconnected";
    case Stage::WaitClosed: return "WaitClosed";
    case Stage::ScenarioDestroyed: return "ScenarioDestroyed";
    }
    return "InvalidStage";
}

constexpr const char* resourceNames[]{
    "Pipe", "WakeEvent", "ConnectEvent", "ReadEvent", "WriteEvent", "ProcessEvidence", "Token", "ImageFile",
    "WorkerMonitor", "ThreadSnapshot",
};
static_assert(std::size(resourceNames) == static_cast<std::size_t>(ResourceKind::Count));

struct Sample {
    Stage stage{};
    ProcessTotals process;
    ResourceSnapshot resources;
};

struct SampleWindow {
    const Sample* samples;
    std::size_t count;
    const ThreadMembers* members;
    std::size_t memberCount;

    const Sample* sampleAt(std::size_t index) const noexcept
    {
        return index < count ? &samples[index] : nullptr;
    }

    const ThreadMembers* membersAt(std::size_t index) const noexcept
    {
        return index < memberCount ? &members[index] : nullptr;
    }
};

constexpr Stage startingStages[]{Stage::ColdStart, Stage::MainRandomReady, Stage::WorkerRandomReady};
constexpr auto startingSampleCount = std::size(startingStages);
constexpr std::size_t pipeSampleCount = 15;

class Timeline final {
public:
    Timeline(ResourceObservation& observation, std::size_t memberSamples) noexcept
        : observation_(observation), memberSamples_(std::min(memberSamples, memberSampleCapacity)) {}

    bool capture(Stage stage) noexcept
    {
        if (count_ == samples_.size()) {
            overflow_ = true;
            return false;
        }
        auto* members = count_ < memberSamples_ ? &members_[count_] : nullptr;
        const auto totals = sampleProcess(members);
        samples_[count_++] = {stage, totals, observation_.snapshot()};
        return totals.valid;
    }

    const Sample* forStage(Stage stage) const noexcept
    {
        for (std::size_t i = 0; i < count_; ++i) {
            if (samples_[i].stage == stage) { return &samples_[i]; }
        }
        return nullptr;
    }

    const Sample& at(std::size_t index) const noexcept { return samples_[index]; }

    SampleWindow window() const noexcept
    {
        return {samples_.data(), count_, members_.data(), std::min(count_, memberSamples_)};
    }

    void report(const char* name, std::size_t round, std::size_t expectedSamples) const
    {
        std::printf("[ SAMPLES   ] %s round=%zu collected=%zu expected=%zu overflow=%d\n",
                    name, round, count_, expectedSamples, overflow_ ? 1 : 0);
        EXPECT_EQ(count_, expectedSamples);
        EXPECT_FALSE(overflow_);
        for (std::size_t i = 0; i < count_; ++i) {
            const auto& sample = samples_[i];
            const auto* phase = stageName(sample.stage);
            const auto& counts = sample.resources;
            std::printf("[ RESOURCE  ] %s round=%zu sample=%zu stage=%s valid=%d handles=%u threads=%u"
                        " worker_starts=%zu worker_exits=%zu worker_unconfirmed=%zu observation_failures=%zu\n",
                        name, round, i + 1, phase, sample.process.valid ? 1 : 0,
                        sample.process.handles, sample.process.threads, counts.workerStarts, counts.workerExits,
                        counts.workerStarts - counts.workerExits, counts.observationFailures);
            EXPECT_TRUE(sample.process.valid);
            EXPECT_EQ(counts.observationFailures, 0u);
            for (std::size_t kind = 0; kind < counts.handles.size(); ++kind) {
                const auto& resource = counts.handles[kind];
                std::printf("[ OWNERSHIP ] %s round=%zu sample=%zu stage=%s kind=%s acquired=%zu closed=%zu"
                            " close_failures=%zu outstanding=%zu duplicate_closes=%zu\n",
                            name, round, i + 1, phase, resourceNames[kind], resource.acquired, resource.closed,
                            resource.closeFailures, resource.outstanding, resource.duplicateCloses);
                EXPECT_EQ(resource.closeFailures, 0u);
                EXPECT_EQ(resource.duplicateCloses, 0u);
                if (sample.stage == Stage::RawPairDestroyed) { EXPECT_EQ(resource.outstanding, 0u); }
            }
        }
    }

private:
    ResourceObservation& observation_;
    std::array<Sample, pipeSampleCount> samples_{};
    std::array<ThreadMembers, memberSampleCapacity> members_{};
    const std::size_t memberSamples_;
    std::size_t count_{};
    bool overflow_{};
};

bool sameTotals(const ProcessTotals& actual, const ProcessTotals& baseline) noexcept
{
    return actual.valid && baseline.valid && actual.handles == baseline.handles && actual.threads == baseline.threads;
}

void expectSameTotals(const ProcessTotals& actual, const ProcessTotals& baseline)
{
    ASSERT_TRUE(actual.valid);
    ASSERT_TRUE(baseline.valid);
    EXPECT_EQ(actual.handles, baseline.handles);
    EXPECT_EQ(actual.threads, baseline.threads);
}

bool matchesIdleTotals(const ProcessTotals& actual, const ProcessTotals& fixed,
                       const ProcessTotals& workerReady) noexcept
{
    return sameTotals(actual, fixed) && sameTotals(actual, workerReady);
}

bool matchesNextRound(const ProcessTotals& cold, const ProcessTotals& mainReady,
                      const ProcessTotals& workerReady, const ProcessTotals& fixed) noexcept
{
    return sameTotals(cold, fixed) && sameTotals(mainReady, fixed) && sameTotals(workerReady, fixed);
}

struct RandomGrowth {
    unsigned main;
    unsigned worker;
};

std::optional<unsigned> idleHandleGrowth(const ProcessTotals& start, const ProcessTotals& end) noexcept
{
    if (!start.valid || !end.valid || start.threads != end.threads || start.handles > end.handles) {
        return std::nullopt;
    }
    return end.handles - start.handles;
}

std::optional<RandomGrowth> randomGrowth(const ProcessTotals& cold, const ProcessTotals& mainReady,
                                        const ProcessTotals& workerReady) noexcept
{
    const auto main = idleHandleGrowth(cold, mainReady);
    const auto worker = idleHandleGrowth(mainReady, workerReady);
    if (!main || !worker) { return std::nullopt; }
    return RandomGrowth{*main, *worker};
}

bool sameRandomGrowth(const RandomGrowth& actual, const RandomGrowth& reference) noexcept
{
    return actual.main == reference.main && actual.worker == reference.worker;
}

bool callSystemRandom() noexcept
{
    std::array<UCHAR, 8> bytes{};
    return BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}

void callWorkerRandom(bool* succeeded) noexcept
{
    *succeeded = callSystemRandom();
}

bool runWorkerRandom()
{
    bool succeeded{};
    std::thread worker;
    try {
        worker = std::thread(callWorkerRandom, &succeeded);
    } catch (const std::exception&) {
        return false;
    }
    try {
        worker.join();
    } catch (const std::exception&) {
        // A failed join leaves the thread joinable. Report before exiting the process.
        ADD_FAILURE();
        std::exit(EXIT_FAILURE);
    }
    return succeeded;
}

bool completeInitialRandomSamples(Timeline& timeline)
{
    return callSystemRandom() && timeline.capture(Stage::MainRandomReady)
        && runWorkerRandom() && timeline.capture(Stage::WorkerRandomReady);
}

bool initialRandomSamples(Timeline& timeline)
{
    return timeline.capture(Stage::ColdStart) && completeInitialRandomSamples(timeline);
}

bool observedOnlyThreadSnapshots(const SampleWindow& window, std::size_t count) noexcept
{
    if (window.count < count) { return false; }
    const auto snapshotKind = static_cast<std::size_t>(ResourceKind::ThreadSnapshot);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& sample = window.samples[i];
        const auto& resources = sample.resources;
        if (!sample.process.valid || resources.workerStarts != 0 || resources.workerExits != 0
            || resources.observationFailures != 0) {
            return false;
        }
        for (std::size_t kind = 0; kind < resources.handles.size(); ++kind) {
            const auto& resource = resources.handles[kind];
            const auto expected = kind == snapshotKind ? i + 1 : 0;
            if (resource.acquired != expected || resource.closed != expected || resource.outstanding != 0
                || resource.closeFailures != 0 || resource.duplicateCloses != 0) {
                return false;
            }
        }
    }
    return true;
}

ProcessTotals totalsAt(const SampleWindow& window, std::size_t index) noexcept
{
    const auto* sample = window.sampleAt(index);
    return sample ? sample->process : ProcessTotals{};
}

struct OriginalStart {
    ProcessTotals cold;
    ProcessTotals workerReady;
    std::optional<RandomGrowth> growth;
    ProcessTotals fixed;
    bool admitted;
};

OriginalStart checkOriginalStart(const SampleWindow& window, bool sampled, std::size_t round,
                                 const ProcessTotals& firstFixed) noexcept
{
    const auto cold = totalsAt(window, 0);
    const auto mainReady = totalsAt(window, 1);
    const auto workerReady = totalsAt(window, 2);
    const auto growth = randomGrowth(cold, mainReady, workerReady);
    const bool onlySnapshots = observedOnlyThreadSnapshots(window, startingSampleCount);
    const bool ready = sampled && growth.has_value() && onlySnapshots;
    const ProcessTotals fixed = round == 1 ? ProcessTotals{workerReady.handles, cold.threads, ready} : firstFixed;
    const bool admitted = ready && fixed.valid
        && (round == 1 || matchesNextRound(cold, mainReady, workerReady, fixed));
    return {cold, workerReady, growth, fixed, admitted};
}

bool containsThread(const ThreadMembers& members, DWORD id) noexcept
{
    const auto end = members.ids.begin() + members.recorded;
    return std::find(members.ids.begin(), end, id) != end;
}

bool completeThreadMembers(const Sample* sample, const ThreadMembers* members) noexcept
{
    if (!sample || !sample->process.valid || !members || !members->enumerationComplete
        || !members->snapshotClosed || !members->callerObserved || members->overflow
        || members->recorded > members->ids.size()
        || members->recorded != sample->process.threads || !containsThread(*members, members->caller)) {
        return false;
    }

    const auto begin = members->ids.begin();
    for (std::size_t i = 1; i < members->recorded; ++i) {
        const auto current = begin + i;
        if (std::find(begin, current, *current) != current) { return false; }
    }
    return true;
}

struct ThreadCheck {
    Stage before{};
    Stage after{};
    bool beforeSampled{};
    bool afterSampled{};
    bool complete{};
    bool totalsMatch{};
    std::size_t added{}, removed{}, common{}, continued{};
};

struct ThreadChecks {
    std::array<ThreadCheck, memberSampleCapacity - 1> pairs{};
    std::size_t count{};

    bool stable() const noexcept
    {
        return count != 0 && std::all_of(pairs.begin(), pairs.begin() + count, unchanged);
    }

private:
    static bool unchanged(const ThreadCheck& pair) noexcept
    {
        return pair.complete && pair.added == 0 && pair.removed == 0;
    }
};

void compareThreadPair(ThreadCheck& pair, const ThreadMembers& before, const ThreadMembers& after) noexcept
{
    std::size_t added{}, removed{}, common{};
    for (std::size_t i = 0; i < before.recorded; ++i) {
        if (containsThread(after, before.ids[i])) {
            ++common;
        } else {
            ++removed;
        }
    }
    for (std::size_t i = 0; i < after.recorded; ++i) {
        if (!containsThread(before, after.ids[i])) { ++added; }
    }
    pair.complete = common + removed == before.recorded && common + added == after.recorded;
    if (pair.complete) {
        pair.added = added;
        pair.removed = removed;
        pair.common = common;
    }
}

std::size_t continuedThreads(const ThreadMembers& first, const ThreadMembers& second,
                             const ThreadMembers& third) noexcept
{
    std::size_t continued{};
    for (std::size_t i = 0; i < second.recorded; ++i) {
        const auto id = second.ids[i];
        if (!containsThread(first, id) && containsThread(third, id)) { ++continued; }
    }
    return continued;
}

template<std::size_t N>
ThreadChecks checkThreadMembers(const SampleWindow& window, const Stage (&stages)[N]) noexcept
{
    static_assert(N >= 2 && N <= memberSampleCapacity);
    std::array<const Sample*, N> samples{};
    std::array<const ThreadMembers*, N> members{};
    for (std::size_t i = 0; i < N; ++i) {
        const auto* sample = window.sampleAt(i);
        if (sample && sample->stage == stages[i]) { samples[i] = sample; }
        const auto* recorded = window.membersAt(i);
        if (completeThreadMembers(samples[i], recorded)) { members[i] = recorded; }
    }

    ThreadChecks checks;
    checks.count = N - 1;
    for (std::size_t i = 0; i < checks.count; ++i) {
        auto& pair = checks.pairs[i];
        pair.before = stages[i];
        pair.after = stages[i + 1];
        pair.beforeSampled = samples[i] != nullptr;
        pair.afterSampled = samples[i + 1] != nullptr;
        pair.totalsMatch = samples[i] && samples[i + 1] && samples[i]->process.valid
            && samples[i + 1]->process.valid && samples[i]->process.threads == samples[i + 1]->process.threads;
        if (members[i] && members[i + 1]) { compareThreadPair(pair, *members[i], *members[i + 1]); }
    }
    if (N >= 3 && checks.pairs[0].complete && checks.pairs[1].complete) {
        checks.pairs[1].continued = continuedThreads(*members[0], *members[1], *members[2]);
    }
    return checks;
}

void reportThreadChecks(const char* name, std::size_t round, const ThreadChecks& checks, bool admitted)
{
    for (std::size_t i = 0; i < checks.count; ++i) {
        const auto& pair = checks.pairs[i];
        std::printf("[ THREAD CHECK ] %s round=%zu stage=%s%s->%s%s complete=%d totalsMatch=%d"
                    " added=%zu removed=%zu common=%zu continued=%zu admitted=%d\n",
                    name, round, stageName(pair.before), pair.beforeSampled ? "" : "(missing)",
                    stageName(pair.after), pair.afterSampled ? "" : "(missing)",
                    pair.complete ? 1 : 0, pair.totalsMatch ? 1 : 0, pair.added, pair.removed,
                    pair.common, pair.continued, admitted ? 1 : 0);
    }
    std::fflush(stdout);
}

template<auto operation, typename... Args>
bool admitStart(bool original, const ThreadChecks& checks, Args&... args)
{
    if (!original || !checks.stable()) { return false; }
    operation(args...);
    return true;
}

void expectNoOutstanding(const ResourceSnapshot& resources)
{
    EXPECT_EQ(resources.workerStarts, resources.workerExits);
    for (const auto& resource : resources.handles) {
        EXPECT_EQ(resource.closed, resource.acquired);
        EXPECT_EQ(resource.outstanding, 0u);
    }
}

void expectOwnershipCoverage(const Sample& endpoint, std::size_t snapshots)
{
    // Five raw pairs open both ends and reopen their creator. Nine live pairs
    // represent three persistent channels and three pairs for each receiver round.
    constexpr auto rawPairs = std::size(pairs);
    constexpr auto livePairs = 3u + 2u * 3u;
    constexpr auto windowsEndpoints = 2u * (rawPairs + livePairs);
    constexpr auto proofs = windowsEndpoints + 2u; // Watchdog verifies both registrations independently.
    constexpr auto liveWorkers = 2u * livePairs;
    const std::array<std::size_t, static_cast<std::size_t>(ResourceKind::Count)> expected{
        rawPairs * 3u + livePairs * 2u,
        windowsEndpoints, windowsEndpoints, windowsEndpoints, windowsEndpoints,
        proofs, windowsEndpoints + proofs, proofs * 2u, liveWorkers, snapshots,
    };
    EXPECT_EQ(endpoint.resources.workerStarts, liveWorkers);
    EXPECT_EQ(endpoint.resources.workerExits, liveWorkers);
    for (std::size_t kind = 0; kind < expected.size(); ++kind) {
        EXPECT_EQ(endpoint.resources.handles[kind].acquired, expected[kind]);
    }
    expectNoOutstanding(endpoint.resources);
}

IoCompletion await(LocalTransport& transport, IoCompletion completion)
{
    const auto deadline = std::chrono::steady_clock::now() + 1s;
    while (completion.status == IoStatus::Pending && std::chrono::steady_clock::now() < deadline) {
        transport.wait(10ms);
        completion = transport.poll(completion.kind);
    }
    return completion;
}

void verifyRaw(LocalTransport& a, LocalTransport& b)
{
    const std::array<std::uint8_t, 2> first{1, 2};
    const std::array<std::uint8_t, 7> second{3, 4, 5, 6, 7, 8, 9};
    std::array<std::uint8_t, 24> bytes{};
    struct Drain {
        LocalTransport& left;
        LocalTransport& right;
        ~Drain()
        {
            const bool leftDrained = left.cancelAndDrain() == 0;
            const bool rightDrained = right.cancelAndDrain() == 0;
            EXPECT_TRUE(leftDrained);
            EXPECT_TRUE(rightDrained);
        }
    } drain{a, b};

    const auto opening = a.open({1, 1});
    const bool started = opening.status == IoStatus::Pending || opening.status == IoStatus::Complete;
    ASSERT_TRUE(started);
    ASSERT_EQ(await(b, b.open({2, 1})).status, IoStatus::Complete);
    ASSERT_EQ(await(a, opening).status, IoStatus::Complete);
    const bool sameLocalInstance = a.localInstance().valid() && a.localInstance() == b.localInstance();
    ASSERT_TRUE(sameLocalInstance);
    const auto aPeer = a.identify(b.localInstance());
    const auto bPeer = b.identify(a.localInstance());
    const bool bothPeersIdentified = aPeer && bPeer;
    ASSERT_TRUE(bothPeersIdentified);
    const bool aMatches = aPeer->instance() == b.localInstance();
    const bool bMatches = bPeer->instance() == a.localInstance();
    EXPECT_TRUE(aMatches);
    EXPECT_TRUE(bMatches);
    const bool bothPeersLive = a.revalidate(*aPeer) && b.revalidate(*bPeer);
    EXPECT_TRUE(bothPeersLive);

    for (const auto outbound : {&a, &b}) {
        auto* inbound = outbound == &a ? &b : &a;
        const auto sender = outbound == &a ? 1u : 2u;
        const auto receiver = outbound == &a ? 2u : 1u;
        ASSERT_EQ(await(*outbound, outbound->write({sender, 2}, first.data(), first.size())).bytes, first.size());
        ASSERT_EQ(await(*outbound, outbound->write({sender, 3}, second.data(), second.size())).bytes, second.size());

        const auto one = await(*inbound, inbound->read({receiver, 4}, bytes.data(), bytes.size()));
        ASSERT_EQ(one.status, IoStatus::Complete);
        ASSERT_EQ(one.bytes, first.size());
        const bool firstOperationMatches = one.ticket.operation == 4u;
        const bool firstMessageMatches = std::equal(first.begin(), first.end(), bytes.begin());
        EXPECT_TRUE(firstOperationMatches);
        EXPECT_TRUE(firstMessageMatches);
        const auto two = await(*inbound, inbound->read({receiver, 5}, bytes.data(), bytes.size()));
        ASSERT_EQ(two.status, IoStatus::Complete);
        ASSERT_EQ(two.bytes, second.size());
        const bool secondOperationMatches = two.ticket.operation == 5u;
        const bool secondMessageMatches = std::equal(second.begin(), second.end(), bytes.begin());
        EXPECT_TRUE(secondOperationMatches);
        EXPECT_TRUE(secondMessageMatches);
    }
    const auto pending = b.read({2, 6}, bytes.data(), bytes.size());
    EXPECT_EQ(pending.status, IoStatus::Pending);
}

using RetiredPermits = std::vector<std::shared_ptr<const BindingView>>;

void exercisePipePairs(ResourceObservation& observation, Timeline& timeline,
                       std::optional<RetiredPermits>& retained)
{
    auto& oldPermits = retained.emplace();
    const auto names = randomTestPipeNamespace();
    timeline.capture(Stage::NamespaceReady);
    ASSERT_TRUE(names.has_value());
    for (const auto& pair : pairs) {
        {
            auto endpoints = makeWindowsTestPair(*names, pair.channel);
            const bool bothEndpointsExist = endpoints.creator && endpoints.connector;
            ASSERT_TRUE(bothEndpointsExist);
            verifyRaw(*endpoints.creator, *endpoints.connector);
            // Recreate the first instance under the exact same test name after drain.
            const auto reopened = endpoints.creator->open({3, 1});
            EXPECT_EQ(reopened.status, IoStatus::Pending);
            const bool reopenedDrained = endpoints.creator->cancelAndDrain() == 0;
            EXPECT_TRUE(reopenedDrained);
        }
        timeline.capture(Stage::RawPairDestroyed);
    }

    const auto afterDrain = [&] {
        observation.collectWorkers();
        timeline.capture(Stage::WaitClosed);
    };
    const auto whileActive = [&](ActiveChannels stage) {
        timeline.capture(stage == ActiveChannels::FirstHealthConnection ? Stage::AllChannelsOpen : Stage::HealthReconnected);
    };
    runFiveChannels([&](Channel channel) { return makeWindowsTestPair(*names, channel); },
                    true, &oldPermits, afterDrain, whileActive);
}

TEST(PipeValidation, LocalWindowsPairs)
{
    constexpr Stage expectedStages[]{Stage::ColdStart, Stage::MainRandomReady, Stage::WorkerRandomReady,
        Stage::NamespaceReady, Stage::RawPairDestroyed, Stage::RawPairDestroyed, Stage::RawPairDestroyed,
        Stage::RawPairDestroyed, Stage::RawPairDestroyed, Stage::AllChannelsOpen, Stage::HealthReconnected,
        Stage::AllChannelsOpen, Stage::HealthReconnected, Stage::WaitClosed, Stage::ScenarioDestroyed};
    static_assert(std::size(expectedStages) == pipeSampleCount);
    constexpr auto testName = "PipeValidation.LocalWindowsPairs";
    ResourceObservation observation;
    Timeline timeline(observation, startingSampleCount);
    const bool sampled = initialRandomSamples(timeline);
    static std::optional<OriginalStart> firstStart;
    static std::size_t round{};
    ++round;
    const auto window = timeline.window();
    const auto start = checkOriginalStart(window, sampled, round, firstStart ? firstStart->fixed : ProcessTotals{});
    const auto checks = checkThreadMembers(window, startingStages);
    std::optional<RetiredPermits> oldPermits;
    const bool admitted = admitStart<exercisePipePairs>(start.admitted, checks, observation, timeline, oldPermits);
    if (!admitted) {
        reportThreadChecks(testName, round, checks, admitted);
        timeline.report(testName, round, pipeSampleCount);
        ASSERT_TRUE(admitted);
    }

    const auto& first = firstStart ? *firstStart : start;
    const auto fixed = first.fixed;
    const auto workerReady = start.workerReady;
    timeline.capture(Stage::ScenarioDestroyed);

    const bool precedingChecksPassed = !HasFailure();
    timeline.report(testName, round, pipeSampleCount);
    EXPECT_TRUE(precedingChecksPassed);
    for (std::size_t i = 0; i < std::size(expectedStages); ++i) {
        const auto& sample = timeline.at(i);
        EXPECT_EQ(sample.stage, expectedStages[i]);
        if (sample.stage == Stage::NamespaceReady || sample.stage == Stage::RawPairDestroyed) {
            const bool idleTotalsMatch = matchesIdleTotals(sample.process, fixed, workerReady);
            EXPECT_TRUE(idleTotalsMatch);
        }
    }
    EXPECT_EQ(oldPermits->size(), 4u);
    for (const auto& permit : *oldPermits) {
        const bool retired = permit && !permit->valid();
        EXPECT_TRUE(retired);
    }

    const auto* drained = timeline.forStage(Stage::WaitClosed);
    const auto* destroyed = timeline.forStage(Stage::ScenarioDestroyed);
    const bool bothEndpointsSampled = drained != nullptr && destroyed != nullptr;
    ASSERT_TRUE(bothEndpointsSampled);
    ASSERT_TRUE(first.growth.has_value());
    const auto measuredRandomGrowth = first.growth->main + first.growth->worker;
    for (const auto* endpoint : {drained, destroyed}) {
        const bool idleTotalsMatch = matchesIdleTotals(endpoint->process, fixed, workerReady);
        EXPECT_TRUE(idleTotalsMatch);
        const auto growthSinceFirstCold = idleHandleGrowth(first.cold, endpoint->process);
        const bool growthMatches = growthSinceFirstCold && *growthSinceFirstCold == measuredRandomGrowth;
        EXPECT_TRUE(growthMatches);
    }
    expectOwnershipCoverage(*drained, 14u);
    expectOwnershipCoverage(*destroyed, 15u);

    using windows_detail::roleImage;
    const bool widgetImageMatches = roleImage(ProcessRole::Widget) == L"MoteDeckWidget.exe";
    const bool serviceImageMatches = roleImage(ProcessRole::Service) == L"MoteDeckService.exe";
    const bool receiverImageMatches = roleImage(ProcessRole::Receiver) == L"MoteDeckReceiver.exe";
    const bool watchdogImageMatches = roleImage(ProcessRole::Watchdog) == L"MoteDeckWatchdog.exe";
    const bool unknownRoleHasNoImage = roleImage(static_cast<ProcessRole>(255)).empty();
    EXPECT_TRUE(widgetImageMatches);
    EXPECT_TRUE(serviceImageMatches);
    EXPECT_TRUE(receiverImageMatches);
    EXPECT_TRUE(watchdogImageMatches);
    EXPECT_TRUE(unknownRoleHasNoImage);
    if (round == 1 && !HasFailure()) { firstStart = start; }
}

void countAdmission(unsigned& admissions) noexcept
{
    ++admissions;
}

void expectThreadPair(const ThreadCheck& pair, bool complete, bool totalsMatch, std::size_t added,
                      std::size_t removed, std::size_t common, std::size_t continued)
{
    EXPECT_EQ(pair.complete, complete);
    EXPECT_EQ(pair.totalsMatch, totalsMatch);
    EXPECT_EQ(pair.added, added);
    EXPECT_EQ(pair.removed, removed);
    EXPECT_EQ(pair.common, common);
    EXPECT_EQ(pair.continued, continued);
}

ThreadChecks checkTestAdmission(const char* name, const char* scenario, std::size_t round,
                                const SampleWindow& window, bool sampled, const ProcessTotals& firstFixed,
                                bool expectedOriginal, bool expectedAdmission)
{
    const auto original = checkOriginalStart(window, sampled, round, firstFixed);
    const auto checks = checkThreadMembers(window, startingStages);
    unsigned admissions{};
    const bool admitted = admitStart<countAdmission>(original.admitted, checks, admissions);
    std::printf("[ START CHECK ] %s scenario=%s round=%zu expectedOriginal=%d original=%d"
                " expectedAdmission=%d admitted=%d admissions=%u\n",
                name, scenario, round, expectedOriginal ? 1 : 0, original.admitted ? 1 : 0,
                expectedAdmission ? 1 : 0, admitted ? 1 : 0, admissions);
    reportThreadChecks(name, round, checks, admitted);

    EXPECT_EQ(original.admitted, expectedOriginal);
    EXPECT_EQ(admitted, expectedAdmission);
    EXPECT_EQ(admissions, expectedAdmission ? 1u : 0u);
    EXPECT_EQ(checks.count, 2u);
    EXPECT_EQ(checks.pairs[0].before, Stage::ColdStart);
    EXPECT_EQ(checks.pairs[0].after, Stage::MainRandomReady);
    EXPECT_EQ(checks.pairs[1].before, Stage::MainRandomReady);
    EXPECT_EQ(checks.pairs[1].after, Stage::WorkerRandomReady);
    return checks;
}

ThreadMembers syntheticMembers(std::initializer_list<DWORD> ids)
{
    ThreadMembers members;
    members.caller = 1;
    members.enumerationComplete = true;
    members.snapshotClosed = true;
    for (const auto id : ids) { members.append(id); }
    members.callerObserved = containsThread(members, members.caller);
    return members;
}

struct ColdStartReplay {
    std::array<Sample, startingSampleCount> samples{};
    std::array<ThreadMembers, startingSampleCount> members{};
    std::size_t count = startingSampleCount;
    std::size_t memberCount{};

    ColdStartReplay()
    {
        constexpr ProcessTotals originalTotals[]{{69, 2, true}, {73, 3, true}, {74, 3, true}};
        for (std::size_t i = 0; i < count; ++i) {
            samples[i].stage = startingStages[i];
            samples[i].process = originalTotals[i];
            auto& snapshots = samples[i].resources.handles[static_cast<std::size_t>(ResourceKind::ThreadSnapshot)];
            snapshots.acquired = i + 1;
            snapshots.closed = i + 1;
        }
    }

    void setMembers(std::initializer_list<DWORD> cold, std::initializer_list<DWORD> mainReady,
                    std::initializer_list<DWORD> workerReady)
    {
        members = {syntheticMembers(cold), syntheticMembers(mainReady), syntheticMembers(workerReady)};
        memberCount = members.size();
        for (std::size_t i = 0; i < memberCount; ++i) {
            samples[i].process.threads = static_cast<unsigned>(members[i].recorded);
        }
    }

    SampleWindow window() const noexcept
    {
        return {samples.data(), count, members.data(), std::min(count, memberCount)};
    }
};

void verifyOriginalReplay()
{
    constexpr auto name = "PipeValidation.ColdStartReplay";
    constexpr ProcessTotals noEarlierRound{};
    ColdStartReplay replay;
    const auto history = checkTestAdmission(name, "HistoricalTotals", 1, replay.window(), true,
                                            noEarlierRound, false, false);
    EXPECT_TRUE(observedOnlyThreadSnapshots(replay.window(), startingSampleCount));
    expectThreadPair(history.pairs[0], false, false, 0, 0, 0, 0);
    expectThreadPair(history.pairs[1], false, true, 0, 0, 0, 0);

    replay.setMembers({1, 2}, {2, 1}, {1, 2});
    const auto stable = checkTestAdmission(name, "SameMembersDifferentOrder", 1, replay.window(), true,
                                          noEarlierRound, true, true);
    expectThreadPair(stable.pairs[0], true, true, 0, 0, 2, 0);
    expectThreadPair(stable.pairs[1], true, true, 0, 0, 2, 0);

    const auto startup = checkOriginalStart(replay.window(), true, 1, noEarlierRound);
    ASSERT_TRUE(startup.growth.has_value());
    EXPECT_EQ(startup.growth->main, 4u);
    EXPECT_EQ(startup.growth->worker, 1u);

    auto changed = replay;
    ++changed.samples[1].process.threads;
    checkTestAdmission(name, "MainThreadTotalChanged", 1, changed.window(), true, noEarlierRound, false, false);
    changed = replay;
    ++changed.samples[2].process.threads;
    checkTestAdmission(name, "WorkerThreadTotalChanged", 1, changed.window(), true, noEarlierRound, false, false);
    changed = replay;
    changed.samples[1].process.handles = 68;
    checkTestAdmission(name, "HandleTotalDecreased", 1, changed.window(), true, noEarlierRound, false, false);
    changed = replay;
    changed.samples[1].process.valid = false;
    checkTestAdmission(name, "InvalidSample", 1, changed.window(), true, noEarlierRound, false, false);
    changed = replay;
    ++changed.samples[1].resources.observationFailures;
    checkTestAdmission(name, "ResourceObservationFailure", 1, changed.window(), true, noEarlierRound, false, false);
    changed = replay;
    ++changed.samples[1].resources.handles[static_cast<std::size_t>(ResourceKind::ThreadSnapshot)].outstanding;
    checkTestAdmission(name, "OutstandingSnapshot", 1, changed.window(), true, noEarlierRound, false, false);
    checkTestAdmission(name, "SamplingFailed", 1, replay.window(), false, noEarlierRound, false, false);

    for (auto& sample : replay.samples) { sample.process.handles = startup.fixed.handles; }
    checkTestAdmission(name, "LaterRoundAtFixedTotals", 2, replay.window(), true, startup.fixed, true, true);
    checkTestAdmission(name, "LaterRoundWithoutAcceptedBaseline", 2, replay.window(), true,
                       noEarlierRound, false, false);
    auto otherFixed = startup.fixed;
    ++otherFixed.handles;
    checkTestAdmission(name, "FixedBaselineChanged", 2, replay.window(), true, otherFixed, false, false);
    --replay.samples[0].process.handles;
    checkTestAdmission(name, "LaterRoundStartChanged", 2, replay.window(), true, startup.fixed, false, false);
}

void verifyMemberReplay()
{
    constexpr auto name = "PipeValidation.ColdStartReplay";
    constexpr ProcessTotals noEarlierRound{};
    ColdStartReplay replay;
    replay.setMembers({1, 2}, {1, 2, 3}, {3, 2, 1});
    const auto added = checkTestAdmission(name, "AddedMember", 1, replay.window(), true, noEarlierRound, false, false);
    expectThreadPair(added.pairs[0], true, false, 1, 0, 2, 0);
    expectThreadPair(added.pairs[1], true, true, 0, 0, 3, 1);

    replay.setMembers({1, 2, 3}, {1, 2}, {2, 1});
    const auto removed = checkTestAdmission(name, "RemovedMember", 1, replay.window(), true, noEarlierRound, false, false);
    expectThreadPair(removed.pairs[0], true, false, 0, 1, 2, 0);
    expectThreadPair(removed.pairs[1], true, true, 0, 0, 2, 0);

    replay.setMembers({1, 2}, {1, 3}, {3, 1});
    const auto replaced = checkTestAdmission(name, "EqualTotalReplacement", 1, replay.window(), true,
                                             noEarlierRound, true, false);
    expectThreadPair(replaced.pairs[0], true, true, 1, 1, 1, 0);
    expectThreadPair(replaced.pairs[1], true, true, 0, 0, 2, 1);

    replay.setMembers({1, 2}, {1, 2, 3}, {1, 3, 4});
    const auto addedReplaced = checkTestAdmission(name, "AdditionThenReplacement", 1, replay.window(), true,
                                                  noEarlierRound, false, false);
    expectThreadPair(addedReplaced.pairs[0], true, false, 1, 0, 2, 0);
    expectThreadPair(addedReplaced.pairs[1], true, true, 1, 1, 2, 1);

    replay.setMembers({1, 2}, {1, 2, 3}, {2, 1});
    const auto reversed = checkTestAdmission(name, "AdditionThenRemoval", 1, replay.window(), true,
                                             noEarlierRound, false, false);
    expectThreadPair(reversed.pairs[0], true, false, 1, 0, 2, 0);
    expectThreadPair(reversed.pairs[1], true, false, 0, 1, 2, 0);

    replay.setMembers({1, 2}, {1, 2}, {1, 2});
    auto changed = replay;
    changed.members[1].enumerationComplete = false;
    const auto incomplete = checkTestAdmission(name, "IncompleteEnumeration", 1, changed.window(), true,
                                               noEarlierRound, true, false);
    expectThreadPair(incomplete.pairs[0], false, true, 0, 0, 0, 0);
    expectThreadPair(incomplete.pairs[1], false, true, 0, 0, 0, 0);
    changed = replay;
    changed.members[1] = syntheticMembers({1, 1});
    const auto duplicate = checkTestAdmission(name, "DuplicateMember", 1, changed.window(), true,
                                              noEarlierRound, true, false);
    expectThreadPair(duplicate.pairs[0], false, true, 0, 0, 0, 0);
    expectThreadPair(duplicate.pairs[1], false, true, 0, 0, 0, 0);
    changed = replay;
    changed.members[1] = syntheticMembers({2, 3});
    const auto noCaller = checkTestAdmission(name, "CallerMissing", 1, changed.window(), true,
                                             noEarlierRound, true, false);
    expectThreadPair(noCaller.pairs[0], false, true, 0, 0, 0, 0);
    expectThreadPair(noCaller.pairs[1], false, true, 0, 0, 0, 0);
    changed = replay;
    changed.members[1] = syntheticMembers({1});
    const auto badCount = checkTestAdmission(name, "MemberCountDiffers", 1, changed.window(), true,
                                             noEarlierRound, true, false);
    expectThreadPair(badCount.pairs[0], false, true, 0, 0, 0, 0);
    expectThreadPair(badCount.pairs[1], false, true, 0, 0, 0, 0);
    changed = replay;
    --changed.count;
    const auto missing = checkTestAdmission(name, "LastSampleMissing", 1, changed.window(), false,
                                            noEarlierRound, false, false);
    EXPECT_TRUE(missing.pairs[1].beforeSampled);
    EXPECT_FALSE(missing.pairs[1].afterSampled);
    expectThreadPair(missing.pairs[0], true, true, 0, 0, 2, 0);
    expectThreadPair(missing.pairs[1], false, false, 0, 0, 0, 0);

    ThreadMembers full = syntheticMembers({1});
    for (DWORD id = 2; id <= threadMemberCapacity; ++id) { full.append(id); }
    for (auto& members : replay.members) { members = full; }
    for (auto& sample : replay.samples) { sample.process.threads = static_cast<unsigned>(threadMemberCapacity); }
    const auto atCapacity = checkTestAdmission(name, "MemberCapacity", 1, replay.window(), true,
                                               noEarlierRound, true, true);
    expectThreadPair(atCapacity.pairs[0], true, true, 0, 0, threadMemberCapacity, 0);
    expectThreadPair(atCapacity.pairs[1], true, true, 0, 0, threadMemberCapacity, 0);

    for (auto& members : replay.members) { members.append(static_cast<DWORD>(threadMemberCapacity + 1)); }
    for (auto& sample : replay.samples) { ++sample.process.threads; }
    const auto overflow = checkTestAdmission(name, "MemberCapacityExceeded", 1, replay.window(), true,
                                             noEarlierRound, true, false);
    expectThreadPair(overflow.pairs[0], false, true, 0, 0, 0, 0);
    expectThreadPair(overflow.pairs[1], false, true, 0, 0, 0, 0);
}

TEST(PipeValidation, ColdStartReplay)
{
    verifyOriginalReplay();
    verifyMemberReplay();
}

struct ControlledLifecycle {
    DWORD id{};
    bool ready{};
    bool releaseRequested{};
    bool released{};
    bool exited{};
    bool joined{};
};

class ControlledThread final {
public:
    ~ControlledThread() { finish(); }

    bool start()
    {
        try {
            thread_ = std::thread(&ControlledThread::run, this);
        } catch (const std::exception&) {
            return false;
        }
        std::unique_lock lock(mutex_);
        return changed_.wait_for(lock, 2s, [this] { return lifecycle_.ready; });
    }

    DWORD readyId()
    {
        const std::lock_guard lock(mutex_);
        return lifecycle_.id;
    }

    void requestRelease()
    {
        {
            const std::lock_guard lock(mutex_);
            lifecycle_.releaseRequested = true;
        }
        changed_.notify_one();
    }

    bool finish()
    {
        if (!thread_.joinable()) { return lifecycle_.joined && exitConfirmed_ && lifecycle_.released; }
        requestRelease();
        {
            std::unique_lock lock(mutex_);
            exitConfirmed_ = changed_.wait_for(lock, 2s, [this] { return lifecycle_.exited; });
        }
        thread_.join();
        lifecycle_.joined = true;
        return exitConfirmed_ && lifecycle_.released;
    }

    ControlledLifecycle lifecycle() const noexcept { return lifecycle_; }

private:
    void run()
    {
        std::unique_lock lock(mutex_);
        lifecycle_.id = GetCurrentThreadId();
        lifecycle_.ready = true;
        changed_.notify_one();
        lifecycle_.released = changed_.wait_for(lock, 5s, [this] { return lifecycle_.releaseRequested; });
        lifecycle_.exited = true;
        changed_.notify_one();
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    ControlledLifecycle lifecycle_;
    std::thread thread_;
    bool exitConfirmed_{};
};

enum class ControlledCase { Stable, Added, Replaced };

const char* controlledCaseName(ControlledCase scenario) noexcept
{
    switch (scenario) {
    case ControlledCase::Stable: return "Stable";
    case ControlledCase::Added: return "Added";
    case ControlledCase::Replaced: return "Replaced";
    }
    return "InvalidCase";
}

void checkControlledLifecycle(const ControlledLifecycle& lifecycle, bool expected)
{
    EXPECT_EQ(lifecycle.ready, expected);
    EXPECT_EQ(lifecycle.releaseRequested, expected);
    EXPECT_EQ(lifecycle.released, expected);
    EXPECT_EQ(lifecycle.exited, expected);
    EXPECT_EQ(lifecycle.joined, expected);
}

void checkControlledMembers(const SampleWindow& window, ControlledCase scenario,
                            DWORD first, DWORD second)
{
    for (std::size_t i = 0; i < startingSampleCount; ++i) {
        const auto* members = window.membersAt(i);
        ASSERT_TRUE(completeThreadMembers(window.sampleAt(i), members));
        const bool firstPresent = containsThread(*members, first);
        const bool secondPresent = scenario != ControlledCase::Stable && containsThread(*members, second);
        const bool firstExpected = scenario != ControlledCase::Replaced || i == 0;
        const bool secondExpected = scenario != ControlledCase::Stable && i != 0;
        EXPECT_EQ(firstPresent, firstExpected);
        EXPECT_EQ(secondPresent, secondExpected);
    }
}

void runControlledWindow(ControlledCase scenario)
{
    constexpr auto name = "PipeValidation.ColdStartThreads";
    ResourceObservation observation;
    Timeline timeline(observation, startingSampleCount);
    ControlledThread first;
    ControlledThread second;

    const bool firstReady = first.start();
    const bool coldSampled = firstReady && timeline.capture(Stage::ColdStart);
    const bool usesSecond = scenario != ControlledCase::Stable;
    const bool secondReady = usesSecond && coldSampled && second.start();
    const bool distinctIds = !usesSecond || (secondReady && first.readyId() != second.readyId());
    const bool replacementReady = scenario != ControlledCase::Replaced || (distinctIds && first.finish());
    const bool sampled = coldSampled && distinctIds && replacementReady && completeInitialRandomSamples(timeline);

    first.requestRelease();
    if (usesSecond) { second.requestRelease(); }
    const bool firstFinished = first.finish();
    const bool secondFinished = !usesSecond || second.finish();
    const auto firstLife = first.lifecycle();
    const auto secondLife = second.lifecycle();
    const auto expectedWorkers = usesSecond ? 2u : 1u;
    const auto ready = static_cast<unsigned>(firstLife.ready) + static_cast<unsigned>(secondLife.ready);
    const auto released = static_cast<unsigned>(firstLife.released) + static_cast<unsigned>(secondLife.released);
    const auto exited = static_cast<unsigned>(firstLife.exited) + static_cast<unsigned>(secondLife.exited);
    const auto joined = static_cast<unsigned>(firstLife.joined) + static_cast<unsigned>(secondLife.joined);
    const auto* scenarioName = controlledCaseName(scenario);
    std::printf("[ LIFECYCLE CHECK ] %s scenario=%s ready=%u released=%u exited=%u joined=%u expected=%u\n",
                name, scenarioName, ready, released, exited, joined, expectedWorkers);

    const auto window = timeline.window();
    const auto checks = checkTestAdmission(name, scenarioName, 1, window, sampled, {},
                                           scenario != ControlledCase::Added, scenario == ControlledCase::Stable);
    ASSERT_TRUE(firstFinished && secondFinished);
    ASSERT_TRUE(sampled);
    EXPECT_TRUE(observedOnlyThreadSnapshots(window, startingSampleCount));
    checkControlledLifecycle(firstLife, true);
    checkControlledLifecycle(secondLife, usesSecond);
    EXPECT_EQ(ready, expectedWorkers);
    EXPECT_EQ(joined, expectedWorkers);
    EXPECT_TRUE(distinctIds);
    ASSERT_TRUE(checks.pairs[0].complete && checks.pairs[1].complete);
    checkControlledMembers(window, scenario, firstLife.id, secondLife.id);

    const auto coldThreads = window.samples[0].process.threads;
    const auto mainThreads = window.samples[1].process.threads;
    const auto expectedAdded = usesSecond ? 1u : 0u;
    const auto expectedRemoved = scenario == ControlledCase::Replaced ? 1u : 0u;
    expectThreadPair(checks.pairs[0], true, scenario != ControlledCase::Added,
                     expectedAdded, expectedRemoved, coldThreads - expectedRemoved, 0);
    expectThreadPair(checks.pairs[1], true, true, 0, 0, mainThreads, expectedAdded);
}

TEST(PipeValidation, ColdStartThreads)
{
    ASSERT_NO_FATAL_FAILURE(runControlledWindow(ControlledCase::Stable));
    ASSERT_NO_FATAL_FAILURE(runControlledWindow(ControlledCase::Added));
    ASSERT_NO_FATAL_FAILURE(runControlledWindow(ControlledCase::Replaced));
}

class StableSampling final : public testing::Test {
private:
    void TestBody() override
    {
        constexpr Stage expectedStages[]{Stage::CountControl, Stage::CountControl, Stage::CountControl};
        constexpr auto testName = "IpcCountControl.StableSampling";
        ResourceObservation observation;
        Timeline timeline(observation, std::size(expectedStages));
        for (const auto stage : expectedStages) { timeline.capture(stage); }
        const auto window = timeline.window();
        const auto baseline = totalsAt(window, 0);
        const auto checks = checkThreadMembers(window, expectedStages);
        const bool admitted = observedOnlyThreadSnapshots(window, std::size(expectedStages))
            && sameTotals(totalsAt(window, 1), baseline) && sameTotals(totalsAt(window, 2), baseline)
            && checks.stable();
        if (!admitted) { reportThreadChecks(testName, 1, checks, admitted); }
        timeline.report(testName, 1, std::size(expectedStages));
        EXPECT_TRUE(checks.stable());
        for (std::size_t i = 0; i < 3; ++i) {
            const auto& sample = timeline.at(i);
            expectSameTotals(sample.process, baseline);
            expectNoOutstanding(sample.resources);
            EXPECT_EQ(sample.resources.workerStarts, 0u);
            const auto snapshotKind = static_cast<std::size_t>(ResourceKind::ThreadSnapshot);
            EXPECT_EQ(sample.resources.handles[snapshotKind].acquired, i + 1);
            for (std::size_t kind = 0; kind < snapshotKind; ++kind) {
                EXPECT_EQ(sample.resources.handles[kind].acquired, 0u);
            }
        }
    }
};

void verifyResourceComparisons()
{
    constexpr ProcessTotals fixed{30, 6, true};
    constexpr ProcessTotals extraHandle{31, 6, true};
    constexpr ProcessTotals extraThread{30, 7, true};
    constexpr ProcessTotals fewerHandles{29, 6, true};
    constexpr ProcessTotals invalid{30, 6, false};
    EXPECT_TRUE(matchesIdleTotals(fixed, fixed, fixed));
    EXPECT_FALSE(matchesIdleTotals(extraHandle, fixed, fixed));
    EXPECT_FALSE(matchesIdleTotals(extraThread, fixed, fixed));
    EXPECT_FALSE(matchesIdleTotals(fewerHandles, fixed, fixed));
    EXPECT_FALSE(matchesIdleTotals(invalid, fixed, fixed));
    EXPECT_TRUE(matchesNextRound(fixed, fixed, fixed, fixed));
    EXPECT_FALSE(matchesNextRound(extraHandle, fixed, fixed, fixed));

    const auto original = randomGrowth({20, 6, true}, {29, 6, true}, {36, 6, true});
    const auto equivalent = randomGrowth({100, 5, true}, {109, 5, true}, {116, 5, true});
    const auto shifted = randomGrowth({20, 6, true}, {28, 6, true}, {36, 6, true});
    ASSERT_TRUE(original && equivalent && shifted);
    EXPECT_TRUE(sameRandomGrowth(*original, *equivalent));
    EXPECT_EQ(original->main + original->worker, shifted->main + shifted->worker);
    EXPECT_FALSE(sameRandomGrowth(*original, *shifted));
}

class RandomInitialization final : public testing::Test {
private:
    void TestBody() override
    {
        constexpr Stage expectedStages[]{Stage::ColdStart, Stage::MainRandomReady, Stage::WorkerRandomReady,
            Stage::MainRandomRepeated, Stage::WorkerRandomRepeated};
        constexpr auto testName = "IpcRngControl.ProcessInitialization";
        ResourceObservation observation;
        Timeline timeline(observation, std::size(expectedStages));
        const bool sampled = initialRandomSamples(timeline)
            && observedOnlyThreadSnapshots(timeline.window(), startingSampleCount)
            && callSystemRandom() && timeline.capture(Stage::MainRandomRepeated)
            && runWorkerRandom() && timeline.capture(Stage::WorkerRandomRepeated);
        const auto window = timeline.window();
        const auto workerReady = totalsAt(window, 2);
        const auto initial = randomGrowth(totalsAt(window, 0), totalsAt(window, 1), workerReady);
        const auto repeated = randomGrowth(workerReady, totalsAt(window, 3), totalsAt(window, 4));
        const bool repeatsStable = repeated && sameRandomGrowth(*repeated, {0, 0});
        const bool onlySnapshotsObserved = observedOnlyThreadSnapshots(window, std::size(expectedStages));
        const auto checks = checkThreadMembers(window, expectedStages);
        const bool admitted = sampled && onlySnapshotsObserved && initial.has_value() && repeatsStable && checks.stable();
        if (!admitted) { reportThreadChecks(testName, 1, checks, admitted); }
        timeline.report(testName, 1, std::size(expectedStages));
        ASSERT_TRUE(sampled);
        for (std::size_t i = 0; i < std::size(expectedStages); ++i) {
            EXPECT_EQ(timeline.at(i).stage, expectedStages[i]);
        }
        EXPECT_TRUE(onlySnapshotsObserved);
        EXPECT_TRUE(initial.has_value());
        EXPECT_TRUE(repeatsStable);
        EXPECT_TRUE(checks.stable());
        verifyResourceComparisons();
    }
};

} // namespace

void registerCountControl()
{
    testing::RegisterTest("IpcCountControl", "StableSampling", nullptr, nullptr, __FILE__, __LINE__,
        []() -> testing::Test* { return new StableSampling; });
}

void registerRngControl()
{
    testing::RegisterTest("IpcRngControl", "ProcessInitialization", nullptr, nullptr, __FILE__, __LINE__,
        []() -> testing::Test* { return new RandomInitialization; });
}

} // namespace motedeck::ipc::test
