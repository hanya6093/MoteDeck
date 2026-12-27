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
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <thread>

namespace motedeck::ipc::test {
namespace {

using namespace std::chrono_literals;

struct ProcessTotals {
    unsigned handles{};
    unsigned threads{};
    bool valid{};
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

std::optional<unsigned> processThreadCount()
{
    ThreadSnapshot snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0));
    if (snapshot.get() == INVALID_HANDLE_VALUE) { return std::nullopt; }

    THREADENTRY32 entry{sizeof(THREADENTRY32)};
    const auto pid = GetCurrentProcessId();
    const auto caller = GetCurrentThreadId();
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
            }
            entry.dwSize = sizeof(entry);
            if (!Thread32Next(snapshot.get(), &entry)) {
                enumerated = GetLastError() == ERROR_NO_MORE_FILES;
                break;
            }
        }
    }
    const auto closed = snapshot.close();
    return enumerated && closed && foundCaller ? std::optional<unsigned>{count} : std::nullopt;
}

ProcessTotals sampleProcess()
{
    DWORD handles{};
    const auto handlesRead = GetProcessHandleCount(GetCurrentProcess(), &handles) != FALSE;
    const auto threads = processThreadCount();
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

constexpr std::size_t pipeSampleCount = 15;

class Timeline final {
public:
    explicit Timeline(ResourceObservation& observation) : observation_(observation) {}

    bool capture(Stage stage) noexcept
    {
        if (count_ == samples_.size()) {
            overflow_ = true;
            return false;
        }
        const auto totals = sampleProcess();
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

bool initialRandomSamples(Timeline& timeline)
{
    return timeline.capture(Stage::ColdStart)
        && callSystemRandom() && timeline.capture(Stage::MainRandomReady)
        && runWorkerRandom() && timeline.capture(Stage::WorkerRandomReady);
}

bool observedOnlyThreadSnapshots(const Timeline& timeline, std::size_t count) noexcept
{
    const auto snapshotKind = static_cast<std::size_t>(ResourceKind::ThreadSnapshot);
    for (std::size_t i = 0; i < count; ++i) {
        const auto& sample = timeline.at(i);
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

void exercisePipePairs(ResourceObservation& observation, Timeline& timeline,
                       std::vector<std::shared_ptr<const BindingView>>& oldPermits,
                       RetainedQueryConnections& oldQueries)
{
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
                    true, &oldPermits, afterDrain, whileActive, &oldQueries);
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
    Timeline timeline(observation);
    const bool sampled = initialRandomSamples(timeline);
    const auto cold = timeline.at(0).process;
    const auto mainReady = timeline.at(1).process;
    const auto workerReady = timeline.at(2).process;
    const auto growth = randomGrowth(cold, mainReady, workerReady);
    const bool ready = sampled && growth.has_value() && observedOnlyThreadSnapshots(timeline, 3);
    static const ProcessTotals firstCold = cold;
    static const ProcessTotals fixed{workerReady.handles, cold.threads, ready};
    static const auto firstGrowth = growth;
    static std::size_t round{};
    ++round;
    const bool validStartingTotals = ready && fixed.valid
        && (round == 1 || matchesNextRound(cold, mainReady, workerReady, fixed));
    if (!validStartingTotals) {
        timeline.report(testName, round, pipeSampleCount);
        ASSERT_TRUE(validStartingTotals);
    }

    std::vector<std::shared_ptr<const BindingView>> oldPermits;
    RetainedQueryConnections oldQueries;
    exercisePipePairs(observation, timeline, oldPermits, oldQueries);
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
    EXPECT_EQ(oldPermits.size(), 4u);
    for (const auto& permit : oldPermits) {
        const bool retired = permit && !permit->valid();
        EXPECT_TRUE(retired);
    }
    for (std::size_t i = 0; i < oldQueries.size(); ++i) {
        const auto& retained = oldQueries[i];
        const auto expectedChannel = i < 2 ? Channel::Settings : Channel::Management;
        const bool retiredAfterDestruction = retained.view && retained.generation != 0
            && retained.view->generation() == retained.generation && retained.view->channel() == expectedChannel
            && retained.view->state() == QueryConnectionState::Retired && !retained.view->active();
        EXPECT_TRUE(retiredAfterDestruction);
        for (std::size_t j = 0; j < i; ++j) {
            const auto& other = oldQueries[j];
            const bool distinct = retained.view != other.view && retained.generation != other.generation;
            EXPECT_TRUE(distinct);
        }
    }

    const auto* drained = timeline.forStage(Stage::WaitClosed);
    const auto* destroyed = timeline.forStage(Stage::ScenarioDestroyed);
    const bool bothEndpointsSampled = drained != nullptr && destroyed != nullptr;
    ASSERT_TRUE(bothEndpointsSampled);
    ASSERT_TRUE(firstGrowth.has_value());
    const auto measuredRandomGrowth = firstGrowth->main + firstGrowth->worker;
    for (const auto* endpoint : {drained, destroyed}) {
        const bool idleTotalsMatch = matchesIdleTotals(endpoint->process, fixed, workerReady);
        EXPECT_TRUE(idleTotalsMatch);
        const auto growthSinceFirstCold = idleHandleGrowth(firstCold, endpoint->process);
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
}

class StableSampling final : public testing::Test {
private:
    void TestBody() override
    {
        ResourceObservation observation;
        Timeline timeline(observation);
        for (int i = 0; i < 3; ++i) { timeline.capture(Stage::CountControl); }
        timeline.report("IpcCountControl.StableSampling", 1, 3);
        const auto baseline = timeline.at(0).process;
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
        ResourceObservation observation;
        Timeline timeline(observation);
        const bool sampled = initialRandomSamples(timeline) && observedOnlyThreadSnapshots(timeline, 3)
            && callSystemRandom() && timeline.capture(Stage::MainRandomRepeated)
            && runWorkerRandom() && timeline.capture(Stage::WorkerRandomRepeated);
        timeline.report("IpcRngControl.ProcessInitialization", 1, std::size(expectedStages));
        ASSERT_TRUE(sampled);
        for (std::size_t i = 0; i < std::size(expectedStages); ++i) {
            EXPECT_EQ(timeline.at(i).stage, expectedStages[i]);
        }
        const bool onlySnapshotsObserved = observedOnlyThreadSnapshots(timeline, std::size(expectedStages));
        EXPECT_TRUE(onlySnapshotsObserved);
        const auto workerReady = timeline.at(2).process;
        const auto initial = randomGrowth(timeline.at(0).process, timeline.at(1).process, workerReady);
        EXPECT_TRUE(initial.has_value());
        const auto repeated = randomGrowth(workerReady, timeline.at(3).process, timeline.at(4).process);
        const bool repeatsStable = repeated && sameRandomGrowth(*repeated, {0, 0});
        EXPECT_TRUE(repeatsStable);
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
