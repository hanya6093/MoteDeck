#include "ble_fixture.h"
#include "../manual/probe_control.h"

#include <gtest/gtest.h>

#include <thread>

namespace motedeck::device::test {
namespace {

using namespace manual;

enum class Action { Choose, FirstConsent, OpenSource, FirstRead, SecondConsent, Qualify, Recheck, SecondRead };

struct Trace {
    void add(Action action) noexcept
    {
        if (size < actions.size()) {
            actions[size++] = action;
        }
    }

    bool is(std::initializer_list<Action> expected) const noexcept
    {
        return size == expected.size() && std::equal(expected.begin(), expected.end(), actions.begin());
    }

    std::array<Action, 12> actions{};
    std::size_t size = 0;
    std::atomic_bool interrupted = false;
};

class Interaction final : public ProbeInteraction {
public:
    explicit Interaction(Trace& trace) noexcept : m_trace(trace) {}

    ProbePermission permission() noexcept override { return rights; }
    bool prepareInput() noexcept override { return true; }
    Cleanup finishInput() noexcept override { return {CleanupState::Confirmed}; }

    ProbeConsole console() noexcept override
    {
        if (++consoleChecks >= loseConsoleAt) {
            return {true, true, false};
        }
        return streams;
    }

    bool interrupted() noexcept override { return m_trace.interrupted.load(); }

    std::optional<std::wstring_view> readLine() noexcept override
    {
        constexpr std::array sequence{Action::Choose, Action::FirstConsent, Action::SecondConsent};
        if (reads == input.size()) {
            return std::nullopt;
        }
        m_trace.add(sequence[reads]);
        if (interruptAtInput == reads) {
            m_trace.interrupted.store(true);
            ++reads;
            return std::nullopt;
        }
        return input[reads++];
    }

    void write(const ProbeEvent& event) noexcept override
    {
        if (events < output.size()) {
            output[events++] = event;
        }
    }

    const ProbeEvent* find(EventKind kind) const noexcept
    {
        const auto end = output.begin() + events;
        const auto found = std::find_if(output.begin(), end, [kind](const ProbeEvent& event) {
            return event.kind == kind;
        });
        return found != end ? &*found : nullptr;
    }

    std::size_t count(EventKind kind) const noexcept
    {
        return static_cast<std::size_t>(std::count_if(output.begin(), output.begin() + events,
            [kind](const ProbeEvent& event) { return event.kind == kind; }));
    }

    ProbePermission rights{true, false, true, true};
    ProbeConsole streams{true, true, true};
    std::array<std::optional<std::wstring_view>, 3> input{L"1", L"YES", L"YES"};
    std::size_t reads = 0;
    std::size_t consoleChecks = 0;
    std::size_t loseConsoleAt = 7;
    std::optional<std::size_t> interruptAtInput;
    std::array<ProbeEvent, 12> output{};
    std::size_t events = 0;

private:
    Trace& m_trace;
};

class ProbeSource final : public PairedSource {
public:
    explicit ProbeSource(Trace& trace) : m_trace(trace) {}

    PairedRead read(const QueryControl& control) override
    {
        const auto index = reads++;
        if (index >= rounds.size()) {
            return Failure{Step::ReadPaired, Reason::Unexpected};
        }
        m_trace.add(index == 0 ? Action::FirstRead : Action::SecondRead);
        if (interruptRound == index) {
            m_trace.interrupted.store(true);
            while (!control.interruption()) {
                control.waitFor(std::chrono::milliseconds(25));
            }
            observedInterruption = control.interruption();
        }
        if (cleanupFailureRound == index) {
            control.reportCleanupFailure(hresult(denied));
        }
        return rounds[index];
    }

    std::array<PairedRead, 2> rounds{ownBatch({record()}), ownBatch({record()})};
    std::optional<std::size_t> cleanupFailureRound;
    std::optional<std::size_t> interruptRound;
    std::optional<Failure> observedInterruption;
    std::size_t reads = 0;

private:
    Trace& m_trace;
};

class SettledWorker final : public Worker {
public:
    explicit SettledWorker(Trace& trace) noexcept : m_trace(trace) {}

    bool start(Task task) override
    {
        std::thread worker(std::move(task));
        worker.join();
        m_trace.interrupted.store(true);
        return true;
    }

    void requestStop() noexcept override {}
    void join() noexcept override {}

private:
    Trace& m_trace;
};

class Operations final : public ProbeOperations {
public:
    explicit Operations(Trace& trace) : source(std::make_shared<ProbeSource>(trace)), m_trace(trace) {}

    std::shared_ptr<PairedSource> openSource() override
    {
        m_trace.add(Action::OpenSource);
        ++opens;
        return source;
    }

    ChoiceResult checkChoice(Catalog& catalog, const Round& round, const config::EntityKey& key) noexcept override
    {
        m_trace.add(Action::Qualify);
        fullKeyChecked = key.text == keyA;
        if (revoke) {
            catalog.cancel();
        }
        return ProbeOperations::checkChoice(catalog, round, key);
    }

    std::unique_ptr<SelectedQuery> createRecheck(std::shared_ptr<PairedSource> provided) override
    {
        m_trace.add(Action::Recheck);
        sameSource = provided == source;
        ++rechecks;
        if (interruptAfterSettlement) {
            return std::make_unique<SelectedQuery>(std::move(provided), nullptr,
                                                   std::make_unique<SettledWorker>(m_trace));
        }
        return ProbeOperations::createRecheck(std::move(provided));
    }

    std::shared_ptr<ProbeSource> source;
    unsigned opens = 0;
    unsigned rechecks = 0;
    bool revoke = false;
    bool interruptAfterSettlement = false;
    bool fullKeyChecked = false;
    bool sameSource = false;

private:
    Trace& m_trace;
};

struct ProbeHarness {
    int run(int argc = 1, const wchar_t* arg = L"--paired") noexcept
    {
        return runProbe(argc, arg, interaction, operations);
    }

    void checkedCalls(unsigned reads, unsigned rechecks) const
    {
        EXPECT_EQ(operations.opens, reads == 0 ? 0U : 1U);
        EXPECT_EQ(operations.source->reads, reads);
        EXPECT_EQ(operations.rechecks, rechecks);
        EXPECT_EQ(interaction.count(EventKind::Cleanup), (reads == 0 ? 0U : 1U) + rechecks);
        EXPECT_LE(interaction.count(EventKind::RecheckObservation), rechecks);
        if (rechecks == 1) {
            EXPECT_TRUE(operations.sameSource);
            EXPECT_TRUE(operations.fullKeyChecked);
        }
    }

    Trace trace;
    Interaction interaction{trace};
    Operations operations{trace};
};

void checkPrerequisites()
{
    ProbeHarness arguments;
    EXPECT_EQ(arguments.run(0, nullptr), 2);
    EXPECT_EQ(arguments.run(2, L"--paired"), 2);
    EXPECT_EQ(arguments.run(1, L"--interfaces"), 2);
    EXPECT_EQ(arguments.run(1, L"--paired=Synthetic<identity>"), 2);
    EXPECT_TRUE(arguments.trace.is({}));
    arguments.checkedCalls(0, 0);
    EXPECT_EQ(arguments.interaction.events, 0U);

    constexpr std::array permissions{ProbePermission{}, ProbePermission{true, true, true, true},
        ProbePermission{true, false, false, true}, ProbePermission{true, false, true, false}};
    for (const auto permission : permissions) {
        ProbeHarness harness;
        harness.interaction.rights = permission;
        EXPECT_EQ(harness.run(), 2);
        harness.checkedCalls(0, 0);
        EXPECT_EQ(harness.interaction.events, 0U);
    }
    constexpr std::array redirected{ProbeConsole{false, true, true}, ProbeConsole{true, false, true},
                                    ProbeConsole{true, true, false}};
    for (const auto handles : redirected) {
        ProbeHarness harness;
        harness.interaction.streams = handles;
        EXPECT_EQ(harness.run(), 2);
        harness.checkedCalls(0, 0);
        EXPECT_EQ(harness.interaction.events, 0U);
    }

    for (const auto refused : {std::optional<std::wstring_view>(L"NO"),
                               std::optional<std::wstring_view>(L"YES Fixture<address>"),
                               std::optional<std::wstring_view>{}}) {
        ProbeHarness harness;
        harness.interaction.input[1] = refused;
        EXPECT_EQ(harness.run(), 3);
        harness.checkedCalls(0, 0);
        EXPECT_TRUE(harness.trace.is({Action::Choose, Action::FirstConsent}));
        EXPECT_EQ(harness.interaction.events, 3U);
    }

    for (const auto invalid : {std::optional<std::wstring_view>(L"Chromecast Fixture<identity>"),
                               std::optional<std::wstring_view>{}}) {
        ProbeHarness harness;
        harness.interaction.input[0] = invalid;
        EXPECT_EQ(harness.run(), 3);
        harness.checkedCalls(0, 0);
        EXPECT_TRUE(harness.trace.is({Action::Choose}));
        EXPECT_EQ(harness.interaction.events, 2U);
    }
}

void checkFirstRead()
{
    for (const auto count : {0U, 2U}) {
        ProbeHarness harness;
        harness.operations.source->rounds[0] = count == 0 ? ownBatch({record(containerA, googleTV)})
            : ownBatch({record(), record(containerB, chromecast, 2)});
        EXPECT_EQ(harness.run(), 3);
        harness.checkedCalls(1, 0);
        EXPECT_TRUE(harness.trace.is({Action::Choose, Action::FirstConsent, Action::OpenSource, Action::FirstRead}));
        const auto* output = harness.interaction.find(EventKind::CandidateCount);
        ASSERT_TRUE(output);
        EXPECT_EQ(output->name, NameClass::Chromecast);
        EXPECT_EQ(output->count, count);
        EXPECT_EQ(harness.interaction.count(EventKind::FirstObservation), 0U);
    }

    for (const auto refused : {std::optional<std::wstring_view>(L"NO"), std::optional<std::wstring_view>{}}) {
        ProbeHarness harness;
        harness.interaction.input[2] = refused;
        EXPECT_EQ(harness.run(), 3);
        harness.checkedCalls(1, 0);
        EXPECT_TRUE(harness.trace.is({Action::Choose, Action::FirstConsent, Action::OpenSource,
                                      Action::FirstRead, Action::SecondConsent}));
    }

    for (const auto loss : {5U, 6U}) {
        ProbeHarness harness;
        harness.interaction.loseConsoleAt = loss;
        EXPECT_EQ(harness.run(), 2);
        harness.checkedCalls(1, 0);
        EXPECT_EQ(harness.interaction.count(EventKind::AllowRecheck), loss == 5 ? 0U : 1U);
        EXPECT_EQ(harness.interaction.count(EventKind::RecheckObservation), 0U);
    }

    ProbeHarness stale;
    stale.operations.revoke = true;
    EXPECT_EQ(stale.run(), 4);
    stale.checkedCalls(1, 0);
    ASSERT_TRUE(stale.interaction.find(EventKind::Failure));
    EXPECT_TRUE(isFailure(stale.interaction.find(EventKind::Failure)->failure, Step::Request, Reason::Stale));
    EXPECT_TRUE(stale.operations.fullKeyChecked);
    EXPECT_TRUE(stale.trace.is({Action::Choose, Action::FirstConsent, Action::OpenSource, Action::FirstRead,
                                Action::SecondConsent, Action::Qualify}));

    ProbeHarness failedFirst;
    failedFirst.operations.source->rounds[0] = Failure{Step::ReadPaired, Reason::Access, hresult(denied)};
    EXPECT_EQ(failedFirst.run(), 4);
    failedFirst.checkedCalls(1, 0);
    ASSERT_TRUE(failedFirst.interaction.find(EventKind::Failure));
    EXPECT_TRUE(isFailure(failedFirst.interaction.find(EventKind::Failure)->failure,
                          Step::ReadPaired, Reason::Access, hresult(denied)));
    EXPECT_EQ(failedFirst.interaction.count(EventKind::AllowRecheck), 0U);
}

void checkRecheck()
{
    const std::array<PairedRead, 7> cases{ownBatch({}), ownBatch({record(containerB)}),
        ownBatch({record(containerA, googleTV)}), ownBatch({record(), record(containerB, chromecast, 2)}),
        ownBatch({record(containerA, u" ")}), Failure{Step::Request, Reason::Timeout},
        ownBatch({record(), record(containerB, chromecast, 2), record(containerB, u"unsupported", 3)})};
    constexpr std::array reasons{Reason::NotFound, Reason::NotFound, Reason::Unconfirmed, Reason::Unconfirmed,
                                 Reason::Unconfirmed, Reason::Timeout, Reason::ProfileConflict};
    for (std::size_t index = 0; index < cases.size(); ++index) {
        SCOPED_TRACE(index);
        ProbeHarness harness;
        harness.operations.source->rounds[1] = cases[index];
        EXPECT_EQ(harness.run(), 4);
        harness.checkedCalls(2, 1);
        EXPECT_TRUE(harness.trace.is({Action::Choose, Action::FirstConsent, Action::OpenSource, Action::FirstRead,
                                      Action::SecondConsent, Action::Qualify, Action::Recheck, Action::SecondRead}));
        ASSERT_TRUE(harness.interaction.find(EventKind::Failure));
        const auto step = reasons[index] == Reason::Timeout ? Step::Request : Step::Match;
        EXPECT_TRUE(isFailure(harness.interaction.find(EventKind::Failure)->failure, step, reasons[index]));
        EXPECT_EQ(harness.interaction.count(EventKind::RecheckObservation), 0U);
    }

    for (const auto connection : {Link::Connected, Link::Disconnected, Link::Unknown}) {
        ProbeHarness harness;
        harness.interaction.input[0] = L"2";
        const auto row = record(containerA, googleTV, 1, connection);
        harness.operations.source->rounds = {ownBatch({row}), ownBatch({row})};
        EXPECT_EQ(harness.run(), 0);
        harness.checkedCalls(2, 1);
        EXPECT_EQ(harness.interaction.events, 9U);
        EXPECT_EQ(harness.interaction.count(EventKind::Failure), 0U);
        ASSERT_TRUE(harness.interaction.find(EventKind::FirstObservation));
        ASSERT_TRUE(harness.interaction.find(EventKind::RecheckObservation));
        for (const auto phase : {EventKind::FirstObservation, EventKind::RecheckObservation}) {
            const auto* observation = harness.interaction.find(phase);
            EXPECT_EQ(observation->name, NameClass::GoogleTV);
            EXPECT_EQ(observation->count, 1U);
            EXPECT_EQ(observation->link, connection);
        }
    }

    for (std::size_t index = 0; index != 2; ++index) {
        ProbeHarness harness;
        harness.operations.source->rounds[index] = Failure{Step::ReadPaired, Reason::System, hresult(failed)};
        harness.operations.source->cleanupFailureRound = index;
        EXPECT_EQ(harness.run(), 5);
        harness.checkedCalls(static_cast<unsigned>(index) + 1, static_cast<unsigned>(index));
        const auto* cleanup = harness.interaction.find(EventKind::Cleanup);
        ASSERT_TRUE(cleanup);
        EXPECT_EQ(cleanup->cleanup.state, CleanupState::Unconfirmed);
        EXPECT_TRUE(isFailure(cleanup->cleanup.error, Step::Cleanup, Reason::CleanupFailed, hresult(denied)));
    }
}

TEST(ProbeControl, Paired)
{
    checkPrerequisites();
    checkFirstRead();
    checkRecheck();
}

TEST(ProbeControl, FirstPromptStreamLoss)
{
    for (std::size_t prompt = 0; prompt != 2; ++prompt) {
        for (const auto input : {std::optional<std::wstring_view>{}, std::optional<std::wstring_view>(L"")}) {
            ProbeHarness lost;
            lost.interaction.input[prompt] = input;
            lost.interaction.loseConsoleAt = prompt + 3;
            EXPECT_EQ(lost.run(), 2);
            lost.checkedCalls(0, 0);
            EXPECT_EQ(lost.interaction.reads, prompt + 1);

            ProbeHarness refused;
            refused.interaction.input[prompt] = input;
            EXPECT_EQ(refused.run(), 3);
            refused.checkedCalls(0, 0);
            EXPECT_EQ(refused.interaction.reads, prompt + 1);
        }
    }
}

TEST(ProbeControl, ConsoleInterruption)
{
    for (std::size_t prompt = 0; prompt != 3; ++prompt) {
        ProbeHarness harness;
        harness.interaction.interruptAtInput = prompt;
        EXPECT_EQ(harness.run(), 3);
        harness.checkedCalls(prompt == 2 ? 1U : 0U, 0);
    }

    for (unsigned round = 0; round != 2; ++round) {
        for (const bool cleanupFails : {false, true}) {
            ProbeHarness harness;
            harness.operations.source->interruptRound = round;
            if (cleanupFails) {
                harness.operations.source->cleanupFailureRound = round;
            }
            EXPECT_EQ(harness.run(), cleanupFails ? 5 : 3);
            harness.checkedCalls(round + 1, round);
            EXPECT_TRUE(isFailure(harness.operations.source->observedInterruption, Step::Request, Reason::Cancelled));
            EXPECT_EQ(harness.interaction.count(EventKind::FirstObservation), round);
            EXPECT_EQ(harness.interaction.count(EventKind::RecheckObservation), 0U);
            const auto* cleanup = harness.interaction.find(EventKind::Cleanup);
            ASSERT_TRUE(cleanup);
            EXPECT_EQ(cleanup->cleanup.state, cleanupFails ? CleanupState::Unconfirmed : CleanupState::Confirmed);
        }
    }

    for (const auto failure : {Failure{Step::ReadPaired, Reason::Access, hresult(denied)},
                               Failure{Step::Request, Reason::Timeout}}) {
        ProbeHarness harness;
        harness.operations.source->rounds[1] = failure;
        harness.operations.interruptAfterSettlement = true;
        EXPECT_EQ(harness.run(), 4);
        harness.checkedCalls(2, 1);
        ASSERT_TRUE(harness.interaction.find(EventKind::Failure));
        EXPECT_TRUE(isFailure(harness.interaction.find(EventKind::Failure)->failure,
                              failure.step, failure.reason, failure.system));
    }
}

} // namespace
} // namespace motedeck::device::test
