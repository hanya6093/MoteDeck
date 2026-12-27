#include "ble_fixture.h"
#include "private_console_process.h"
#include "../manual/console_input.h"
#include "../manual/probe_control.h"

#include <gtest/gtest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

namespace motedeck::device::test {
namespace {

using namespace manual;
using namespace std::chrono_literals;

constexpr std::uint32_t processed = ENABLE_PROCESSED_INPUT;
constexpr std::uint32_t otherBit = ENABLE_WINDOW_INPUT;

enum class Operation { Install, Enable, Duplicate, Validate, Read, Write, Key, Release, Remove, Count };

struct Fault {
    Operation operation;
    unsigned call;
    std::uint32_t code = ERROR_ACCESS_DENIED;
};

class FakeConsole final : public ConsoleAccess {
public:
    ConsoleStatus installHandler() noexcept override
    {
        const auto status = call(Operation::Install);
        handler.store(status.ok);
        return status;
    }

    ConsoleStatus enableHandler() noexcept override { return call(Operation::Enable); }
    ConsoleStatus duplicateInput() noexcept override
    {
        const auto status = call(Operation::Duplicate);
        if (status.ok) {
            duplicate = standardInput;
            ownsInput.store(true);
        }
        return status;
    }

    ConsoleStatus validateInput() noexcept override { return call(Operation::Validate); }
    ConsoleStatus readMode(std::uint32_t& value) noexcept override
    {
        const auto status = call(Operation::Read);
        if (status.ok) {
            value = duplicate->load();
        }
        return status;
    }

    ConsoleStatus writeMode(std::uint32_t value) noexcept override
    {
        const auto status = call(Operation::Write);
        const auto skip = (value & processed) ? ignoreEnable : ignoreRestore;
        if (!skip && (status.ok || applyFailedEnable && (value & processed) != 0)) {
            duplicate->store(value);
        }
        return status;
    }

    ConsoleKey readKey() noexcept override
    {
        call(Operation::Key);
        if (signalOnKey) {
            signalOnKey->signal(keySignal);
        }
        return keyIndex < keys.size() ? keys[keyIndex++] : ConsoleKey{KeyKind::End};
    }

    ConsoleStatus releaseInput() noexcept override
    {
        ownsInput.store(false);
        return call(Operation::Release);
    }

    ConsoleStatus removeHandler() noexcept override
    {
        handler.store(false);
        return call(Operation::Remove);
    }

    unsigned calls(Operation operation) const noexcept { return counts[static_cast<std::size_t>(operation)]; }

    ConsoleStatus call(Operation operation) noexcept
    {
        const auto index = ++counts[static_cast<std::size_t>(operation)];
        if (historySize < history.size()) {
            history[historySize++] = operation;
        }
        for (const auto fault : faults) {
            if (fault.operation == operation && fault.call == index) {
                return {false, fault.code};
            }
        }
        return {};
    }

    bool ends(Operation first, Operation last) const noexcept
    {
        return historySize >= 2 && history[historySize - 2] == first && history[historySize - 1] == last;
    }

    std::atomic_uint32_t mode = 0;
    std::atomic_uint32_t replacement = 0;
    std::atomic_uint32_t* standardInput = &mode;
    std::atomic_uint32_t* duplicate = nullptr;
    std::atomic_bool handler = false;
    std::atomic_bool ownsInput = false;
    std::vector<Fault> faults;
    std::vector<ConsoleKey> keys;
    std::size_t keyIndex = 0;
    ConsoleInterrupt* signalOnKey = nullptr;
    DWORD keySignal = CTRL_C_EVENT;
    bool applyFailedEnable = false;
    bool ignoreEnable = false;
    bool ignoreRestore = false;

private:
    std::array<unsigned, static_cast<std::size_t>(Operation::Count)> counts{};
    std::array<Operation, 64> history{};
    std::size_t historySize = 0;
};

class ConsoleFixtureInteraction final : public ProbeInteraction {
public:
    explicit ConsoleFixtureInteraction(ConsoleInput& input) noexcept : m_input(input) {}

    ProbePermission permission() noexcept override { return rights; }
    ProbeConsole console() noexcept override { return streams; }
    bool prepareInput() noexcept override { return m_input.prepare(); }
    Cleanup finishInput() noexcept override
    {
        if (beforeFinish) {
            beforeFinish();
        }
        return m_input.finish();
    }
    bool interrupted() noexcept override { return m_input.interrupted(); }

    std::optional<std::wstring_view> readLine() noexcept override
    {
        const auto index = prompts++;
        if (isolatePrompt) {
            return index == 0 ? L"1" : L"YES";
        }
        return m_input.readLine();
    }

    void write(const ProbeEvent& event) noexcept override
    {
        if (event.kind == EventKind::Cleanup) {
            ++queryCleanups;
        } else if (event.kind == EventKind::InputCleanup) {
            inputAfterQueries = queryCleanups;
            inputCleanup = event.cleanup;
        }
    }

    ProbePermission rights{true, false, true, true};
    ProbeConsole streams{true, true, true};
    std::function<void()> beforeFinish;
    unsigned prompts = 0;
    unsigned queryCleanups = 0;
    unsigned inputAfterQueries = 0;
    std::optional<Cleanup> inputCleanup;
    bool isolatePrompt = false;

private:
    ConsoleInput& m_input;
};

class ConsoleFixtureSource final : public PairedSource {
public:
    PairedRead read(const QueryControl& control) override
    {
        ++reads;
        if (holdAt == reads) {
            return waitForCancellation(control);
        }
        if (failAt == reads) {
            return Failure{Step::ReadPaired, Reason::Access};
        }
        return ownBatch({record()});
    }

    PairedRead waitForCancellation(const QueryControl& control)
    {
        if (onHold && !onHold()) {
            return Failure{Step::ReadPaired, Reason::Unexpected};
        }
        while (!control.interruption()) {
            control.waitFor(25ms);
        }
        ++canceled;
        interruption = control.interruption();
        if (onCancel) {
            onCancel();
        }
        return ownBatch({record()});
    }

    std::function<bool()> onHold;
    std::function<void()> onCancel;
    unsigned reads = 0;
    unsigned canceled = 0;
    unsigned holdAt = 0;
    unsigned failAt = 0;
    std::optional<Failure> interruption;
};

class ConsoleFixtureOperations final : public ProbeOperations {
public:
    std::shared_ptr<PairedSource> openSource() override
    {
        ++opens;
        return source;
    }

    std::shared_ptr<ConsoleFixtureSource> source = std::make_shared<ConsoleFixtureSource>();
    unsigned opens = 0;
};

enum class ExitPath { FirstRefusal, RecheckRefusal, Success, FirstFailure, RecheckFailure };

struct SyntheticConsole {
    void use(ExitPath path)
    {
        answer(L"1");
        answer(path == ExitPath::FirstRefusal ? L"NO" : L"YES");
        answer(path == ExitPath::RecheckRefusal ? L"NO" : L"YES");
        if (path == ExitPath::FirstFailure || path == ExitPath::RecheckFailure) {
            ops.source->failAt = path == ExitPath::FirstFailure ? 1 : 2;
        }
    }

    void answer(std::wstring_view line)
    {
        for (const auto character : line) {
            access.keys.push_back({KeyKind::Character, character});
        }
        access.keys.push_back({KeyKind::Return});
    }

    int run(const wchar_t* arg = L"--paired") noexcept { return runProbe(1, arg, interaction, ops); }

    FakeConsole access;
    ConsoleInterrupt interrupt;
    ConsoleInput input{access, interrupt};
    ConsoleFixtureInteraction interaction{input};
    ConsoleFixtureOperations ops;
};

TEST(ProbeControl, ConsoleModeAdmission)
{
    SyntheticConsole invalid;
    EXPECT_EQ(invalid.run(L"--invalid"), 2);
    invalid.interaction.rights.elevated = true;
    EXPECT_EQ(invalid.run(), 2);
    invalid.interaction.rights.elevated = false;
    for (const auto streams : {ProbeConsole{false, true, true}, ProbeConsole{true, false, true},
                               ProbeConsole{true, true, false}}) {
        invalid.interaction.streams = streams;
        EXPECT_EQ(invalid.run(), 2);
    }
    EXPECT_EQ(invalid.access.calls(Operation::Install), 0U);
    EXPECT_EQ(invalid.access.calls(Operation::Write), 0U);
    EXPECT_EQ(invalid.ops.opens, 0U);
    for (const auto fault : {Operation::Install, Operation::Enable, Operation::Duplicate, Operation::Validate, Operation::Read}) {
        SCOPED_TRACE(static_cast<unsigned>(fault));
        SyntheticConsole fixture;
        fixture.access.faults.push_back({fault, 1});
        EXPECT_EQ(fixture.run(), 2);
        EXPECT_EQ(fixture.ops.opens, 0U);
        EXPECT_EQ(fixture.interaction.prompts, 0U);
        EXPECT_EQ(fixture.access.calls(Operation::Write), 0U);
        EXPECT_EQ(fixture.access.calls(Operation::Release), fault == Operation::Validate || fault == Operation::Read ? 1U : 0U);
        EXPECT_EQ(fixture.access.calls(Operation::Remove), fault == Operation::Install ? 0U : 1U);
        EXPECT_TRUE(fixture.access.standardInput == &fixture.access.mode);
    }
}

TEST(ProbeControl, ConsoleModeOwnership)
{
    constexpr std::array paths{ExitPath::FirstRefusal, ExitPath::RecheckRefusal, ExitPath::Success,
                               ExitPath::FirstFailure, ExitPath::RecheckFailure};
    constexpr std::array codes{3, 3, 0, 4, 4};
    constexpr std::array queries{0U, 1U, 2U, 1U, 2U};
    for (const auto initial : {0U, processed}) {
        for (std::size_t i = 0; i < paths.size(); ++i) {
            SCOPED_TRACE(i);
            SyntheticConsole fixture;
            fixture.access.mode.store(initial);
            fixture.use(paths[i]);
            fixture.interaction.beforeFinish = [&fixture] {
                fixture.access.mode.fetch_or(otherBit);
                fixture.access.replacement.store(processed);
                fixture.access.standardInput = &fixture.access.replacement;
            };
            EXPECT_EQ(fixture.run(), codes[i]);
            EXPECT_EQ(fixture.ops.source->reads, queries[i]);
            EXPECT_EQ(fixture.access.calls(Operation::Duplicate), 1U);
            EXPECT_EQ(fixture.access.calls(Operation::Write), initial == 0 ? 2U : 0U);
            EXPECT_EQ(fixture.access.mode.load(), initial | otherBit);
            EXPECT_EQ(fixture.access.replacement.load(), processed);
            EXPECT_EQ(fixture.interaction.inputAfterQueries, (queries[i] != 0) + (queries[i] == 2));
            EXPECT_TRUE(fixture.access.ends(Operation::Release, Operation::Remove));
        }
    }
    SyntheticConsole externallyCleared;
    externallyCleared.use(ExitPath::FirstRefusal);
    externallyCleared.interaction.beforeFinish = [&externallyCleared] { externallyCleared.access.mode.store(otherBit); };
    EXPECT_EQ(externallyCleared.run(), 3);
    EXPECT_EQ(externallyCleared.access.calls(Operation::Write), 1U);
    EXPECT_EQ(externallyCleared.access.mode.load(), otherBit);

    SyntheticConsole originallyOn;
    originallyOn.access.mode.store(processed);
    originallyOn.use(ExitPath::FirstRefusal);
    originallyOn.interaction.beforeFinish = [&originallyOn] { originallyOn.access.mode.store(otherBit); };
    EXPECT_EQ(originallyOn.run(), 3);
    EXPECT_EQ(originallyOn.access.calls(Operation::Write), 0U);
    EXPECT_EQ(originallyOn.access.mode.load(), otherBit);
}

TEST(ProbeControl, ConsoleModePreparationFailures)
{
    for (unsigned scenario = 0; scenario != 4; ++scenario) {
        SCOPED_TRACE(scenario);
        SyntheticConsole fixture;
        if (scenario <= 1) {
            fixture.access.faults.push_back({Operation::Write, 1});
            fixture.access.applyFailedEnable = scenario == 1;
        } else if (scenario == 2) {
            fixture.access.faults.push_back({Operation::Read, 2});
        } else {
            fixture.access.ignoreEnable = true;
        }
        EXPECT_EQ(fixture.run(), 2);
        EXPECT_EQ(fixture.ops.opens, 0U);
        EXPECT_EQ(fixture.interaction.prompts, 0U);
        EXPECT_EQ(fixture.access.calls(Operation::Write), scenario == 1 || scenario == 2 ? 2U : 1U);
        EXPECT_EQ(fixture.access.calls(Operation::Read), scenario == 1 ? 3U : scenario == 2 ? 4U : scenario == 3 ? 3U : 2U);
        EXPECT_EQ(fixture.access.mode.load(), 0U);
        EXPECT_TRUE(fixture.access.ends(Operation::Release, Operation::Remove));
    }
}

TEST(ProbeControl, ConsoleModeCleanupFailures)
{
    constexpr std::array faults{Fault{Operation::Read, 3}, Fault{Operation::Write, 2}, Fault{Operation::Read, 4},
        Fault{Operation::Count, 0, 0}, Fault{Operation::Release, 1}, Fault{Operation::Remove, 1}};
    for (std::size_t index = 0; index < faults.size(); ++index) {
        SCOPED_TRACE(index);
        SyntheticConsole fixture;
        fixture.use(index == 1 ? ExitPath::RecheckFailure : index == 2 ? ExitPath::FirstRefusal : ExitPath::Success);
        fixture.access.faults.push_back(faults[index]);
        fixture.access.ignoreRestore = index == 3;
        if (index == 0) {
            fixture.access.faults.push_back({Operation::Remove, 1, ERROR_INVALID_HANDLE});
        }
        if (index == 5) {
            fixture.access.faults.push_back({Operation::Write, 1});
            fixture.access.applyFailedEnable = true;
        }
        EXPECT_EQ(fixture.run(), 5);
        ASSERT_TRUE(fixture.interaction.inputCleanup);
        EXPECT_EQ(fixture.interaction.inputCleanup->state, CleanupState::Unconfirmed);
        const auto system = index == 3 ? std::optional<SystemError>{}
            : std::optional<SystemError>{{ErrorDomain::Win32, ERROR_ACCESS_DENIED}};
        EXPECT_TRUE(isFailure(fixture.interaction.inputCleanup->error, Step::Cleanup, Reason::CleanupFailed, system));
        EXPECT_EQ(fixture.access.calls(Operation::Write), index == 0 ? 1U : 2U);
        EXPECT_EQ(fixture.access.calls(Operation::Release), 1U);
        EXPECT_EQ(fixture.access.calls(Operation::Remove), 1U);
        EXPECT_TRUE(fixture.access.ends(Operation::Release, Operation::Remove));
        EXPECT_EQ(fixture.input.finish().state, CleanupState::Unconfirmed);
        EXPECT_EQ(fixture.access.calls(Operation::Release), 1U);
        EXPECT_EQ(fixture.access.calls(Operation::Remove), 1U);
    }
}

TEST(ProbeControl, ConsoleInputSignals)
{
    for (const DWORD signal : {CTRL_C_EVENT, CTRL_BREAK_EVENT}) {
        SyntheticConsole prompt;
        prompt.access.signalOnKey = &prompt.interrupt;
        prompt.access.keySignal = signal;
        EXPECT_EQ(prompt.run(), 3);
        EXPECT_EQ(prompt.ops.opens, 0U);
        for (const auto query : {1U, 2U}) {
            SyntheticConsole fixture;
            fixture.use(ExitPath::Success);
            fixture.access.keys.push_back({KeyKind::Character, L'x'});
            auto& source = *fixture.ops.source;
            source.holdAt = query;
            source.onHold = [&fixture, signal] { return fixture.interrupt.signal(signal); };
            bool heldDuringCleanup = false;
            source.onCancel = [&fixture, &heldDuringCleanup, signal] {
                fixture.interrupt.signal(signal);
                Sleep(30);
                heldDuringCleanup = fixture.access.handler.load() && fixture.access.ownsInput.load()
                    && (fixture.access.mode.load() & processed) != 0;
            };
            EXPECT_EQ(fixture.run(), 3);
            EXPECT_EQ(source.reads, query);
            EXPECT_EQ(source.canceled, 1U);
            EXPECT_TRUE(isFailure(source.interruption, Step::Request, Reason::Cancelled));
            EXPECT_TRUE(heldDuringCleanup);
            EXPECT_EQ(fixture.access.keyIndex, query == 1 ? 6U : 10U);
            EXPECT_EQ(fixture.access.calls(Operation::Key), query == 1 ? 6U : 10U);
            EXPECT_EQ(fixture.access.keys.back().character, L'x');
            EXPECT_TRUE(fixture.access.ends(Operation::Release, Operation::Remove));
        }
    }
    SyntheticConsole queued;
    queued.access.keys.push_back({KeyKind::Character, L'\x03'});
    EXPECT_FALSE(queued.interrupt.signal(CTRL_CLOSE_EVENT));
    EXPECT_EQ(queued.run(), 3);
    EXPECT_EQ(queued.ops.opens, 0U);
    EXPECT_EQ(queued.access.calls(Operation::Key), 1U);
}

class PrivateConsoleStreams {
public:
    ~PrivateConsoleStreams()
    {
        if (m_rebound) {
            for (std::size_t index = 0; index < streamIds.size(); ++index) {
                SetStdHandle(streamIds[index], m_previous[index]);
            }
        }
        if (m_input != INVALID_HANDLE_VALUE) {
            CloseHandle(m_input);
        }
        if (m_output != INVALID_HANDLE_VALUE) {
            CloseHandle(m_output);
        }
    }

    bool bind() noexcept
    {
        // Called only after verifying the launcher ticket and sole membership of the private ConPTY.
        m_input = open(L"CONIN$");
        m_output = open(L"CONOUT$");
        DWORD events = 0;
        DWORD mode = 0;
        if (!GetNumberOfConsoleInputEvents(m_input, &events) || !GetConsoleMode(m_output, &mode)) {
            return false;
        }
        for (std::size_t index = 0; index < streamIds.size(); ++index) {
            m_previous[index] = GetStdHandle(streamIds[index]);
        }
        m_rebound = true;
        return SetStdHandle(STD_INPUT_HANDLE, m_input) && SetStdHandle(STD_OUTPUT_HANDLE, m_output)
            && SetStdHandle(STD_ERROR_HANDLE, m_output);
    }

private:
    static HANDLE open(const wchar_t* name) noexcept
    {
        return CreateFileW(name, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    }

    static constexpr std::array<DWORD, 3> streamIds{STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    std::array<HANDLE, streamIds.size()> m_previous{};
    HANDLE m_input = INVALID_HANDLE_VALUE;
    HANDLE m_output = INVALID_HANDLE_VALUE;
    bool m_rebound = false;
};

void exercisePrivateConsole(ConsoleChild mode)
{
    ASSERT_TRUE(confirmPrivateConsoleChild());
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    if (mode == ConsoleChild::NoReady) {
        Sleep(5000);
        FAIL() << "MD012-PRIVATE-CONSOLE-NO-READY";
    }
    if (mode == ConsoleChild::AbnormalExit) {
        ExitProcess(17);
    }

    PrivateConsoleStreams streams;
    ASSERT_TRUE(streams.bind());
    const auto input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD events = 0;
    DWORD current = 0;
    ASSERT_TRUE(GetNumberOfConsoleInputEvents(input, &events));
    ASSERT_TRUE(GetConsoleMode(input, &current));
    ASSERT_TRUE(SetConsoleMode(input, current & ~processed));
    ASSERT_TRUE(GetConsoleMode(input, &current));
    ASSERT_EQ(current & processed, 0U);

    constexpr WORD witnessScan = 0x2d;
    INPUT_RECORD witness{};
    witness.EventType = KEY_EVENT;
    witness.Event.KeyEvent = {TRUE, 1, 'X', witnessScan, {L'x'}, 0};
    DWORD written = 0;
    ASSERT_TRUE(WriteConsoleInputW(input, &witness, 1, &written));
    ASSERT_EQ(written, 1U);

    WindowsConsoleAccess access;
    ConsoleInput scopedInput(access, windowsInterrupt());
    ConsoleFixtureInteraction interaction(scopedInput);
    interaction.isolatePrompt = true;
    ConsoleFixtureOperations ops;
    auto& source = *ops.source;
    source.holdAt = mode == ConsoleChild::Initial ? 1 : 2;
    DWORD expectedMode = 0;
    source.onHold = [input, &expectedMode] {
        DWORD active = 0;
        if (!GetConsoleMode(input, &active) || (active & processed) == 0) {
            return false;
        }
        expectedMode = (active ^ otherBit) & ~processed;
        return SetConsoleMode(input, expectedMode | processed) && announceActiveConsoleQuery();
    };
    ASSERT_EQ(runProbe(1, L"--paired", interaction, ops), 3);
    EXPECT_EQ(ops.opens, 1U);
    ASSERT_EQ(source.reads, source.holdAt);
    EXPECT_EQ(source.canceled, 1U);
    EXPECT_TRUE(isFailure(source.interruption, Step::Request, Reason::Cancelled));
    EXPECT_EQ(interaction.inputAfterQueries, source.holdAt);
    ASSERT_TRUE(interaction.inputCleanup);
    ASSERT_EQ(interaction.inputCleanup->state, CleanupState::Confirmed);
    ASSERT_TRUE(GetConsoleMode(input, &current));
    EXPECT_EQ(current, expectedMode);
    std::array<INPUT_RECORD, 64> pending{};
    DWORD peeked = 0;
    ASSERT_TRUE(PeekConsoleInputW(input, pending.data(), static_cast<DWORD>(pending.size()), &peeked));
    EXPECT_TRUE(std::any_of(pending.begin(), pending.begin() + peeked, [witnessScan](const INPUT_RECORD& entry) {
        return entry.EventType == KEY_EVENT && entry.Event.KeyEvent.wVirtualScanCode == witnessScan
            && entry.Event.KeyEvent.uChar.UnicodeChar == L'x';
    }));
    if (!::testing::Test::HasFailure()) {
        EXPECT_TRUE(announceClosedConsoleQuery());
    }
}

TEST(ProbeControl, NativeConsoleInterruption)
{
    if (const auto child = consoleChildMode()) {
        exercisePrivateConsole(*child);
        return;
    }
    for (const auto mode : {ConsoleChild::Initial, ConsoleChild::Recheck}) {
        SCOPED_TRACE(static_cast<unsigned>(mode));
        const auto result = runPrivateConsoleChild(mode);
        EXPECT_TRUE(result.launched);
        EXPECT_TRUE(result.active);
        EXPECT_TRUE(result.inputSent);
        EXPECT_TRUE(result.exited);
        EXPECT_EQ(result.exitCode, 0U);
        EXPECT_TRUE(result.passed);
        EXPECT_TRUE(result.cleaned);
    }
}

TEST(ProbeControl, NativeConsoleIsolationFailures)
{
    for (const auto mode : {ConsoleChild::LaunchFailure, ConsoleChild::NoReady, ConsoleChild::AbnormalExit}) {
        SCOPED_TRACE(static_cast<unsigned>(mode));
        const auto result = runPrivateConsoleChild(mode);
        EXPECT_EQ(result.launched, mode != ConsoleChild::LaunchFailure);
        EXPECT_FALSE(result.active);
        EXPECT_FALSE(result.inputSent);
        EXPECT_EQ(result.exited, mode == ConsoleChild::AbnormalExit);
        if (mode == ConsoleChild::AbnormalExit) {
            EXPECT_EQ(result.exitCode, 17U);
        }
        EXPECT_FALSE(result.passed);
        EXPECT_TRUE(result.cleaned);
    }
}

TEST(ProbeControl, NativeConsoleDrainFailures)
{
    for (const auto fault : {ConsoleOutputFault::Peek, ConsoleOutputFault::Read}) {
        SCOPED_TRACE(static_cast<unsigned>(fault));
        const auto result = runPrivateConsoleChild(ConsoleChild::Initial, fault);
        EXPECT_TRUE(result.launched);
        EXPECT_TRUE(result.active);
        EXPECT_FALSE(result.inputSent);
        EXPECT_FALSE(result.exited);
        EXPECT_FALSE(result.passed);
        EXPECT_EQ(result.outputError, fault == ConsoleOutputFault::Peek ? ERROR_ACCESS_DENIED : ERROR_READ_FAULT);
        EXPECT_TRUE(result.readerClosedBeforeConsole);
        EXPECT_TRUE(result.cleaned);
    }
}

} // namespace
} // namespace motedeck::device::test
