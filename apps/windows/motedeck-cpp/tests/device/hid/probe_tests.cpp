#include "inventory_fixture.h"
#include "../manual/probe_interfaces.h"

#include <gtest/gtest.h>

namespace motedeck::device::test {
namespace {

using namespace manual;

class InterfaceInteraction final : public ProbeInteraction {
public:
    ProbePermission permission() noexcept override { return rights; }
    ProbeConsole console() noexcept override
    {
        return ++checks == loseConsoleAt ? ProbeConsole{true, false, true} : streams;
    }
    bool prepareInput() noexcept override { return true; }
    Cleanup finishInput() noexcept override { return {CleanupState::Confirmed}; }
    bool interrupted() noexcept override { return false; }
    std::optional<std::wstring_view> readLine() noexcept override
    {
        return readCount < answers.size() ? answers[readCount++] : std::nullopt;
    }
    void write(const ProbeEvent& event) noexcept override
    {
        if (event.kind == EventKind::RecheckObservation) {
            observed = event.interfaces;
        }
        if (event.kind == EventKind::Cleanup) {
            ++closed;
        }
        if (event.kind == EventKind::InputCleanup) {
            inputClosed = event.cleanup.state == CleanupState::Confirmed;
        }
    }

    ProbePermission rights{true, false, true, true};
    ProbeConsole streams{true, true, true};
    std::array<std::optional<std::wstring_view>, 3> answers{L"1", L"YES", L"YES"};
    unsigned loseConsoleAt = 0;
    unsigned checks = 0;
    unsigned closed = 0;
    bool inputClosed = false;
    std::size_t readCount = 0;
    std::optional<InterfaceSummary> observed;
};

class InterfaceOperations final : public ProbeOperations {
public:
    std::shared_ptr<PairedSource> openSource() override
    {
        ++opens;
        return source;
    }
    bool supportsInterfaces() const noexcept override { return enabled; }
    std::unique_ptr<InterfaceProbeQuery> createInterfaceRecheck(std::shared_ptr<PairedSource> paired) override
    {
        ++rechecks;
        return std::make_unique<InterfaceRecheck>(std::move(paired), api);
    }
    ChoiceResult checkChoice(Catalog& catalog, const Round& round, const config::EntityKey& key) noexcept override
    {
        if (stale) {
            catalog.cancel();
        }
        return ProbeOperations::checkChoice(catalog, round, key);
    }

    bool enabled = true;
    bool stale = false;
    unsigned opens = 0;
    unsigned rechecks = 0;
    std::shared_ptr<InventorySource> source = std::make_shared<InventorySource>();
    std::shared_ptr<InventoryApi> api = std::make_shared<InventoryApi>();
};

enum class ProbeCase {
    BadArgument, Disabled, Elevated, UnknownRights, NotInteractive, Redirected,
    FirstReject, FirstEof, BadName, None, Ambiguous, SecondReject, SecondEof, StreamLoss,
    Stale, FirstError, TargetGone, ChangedContainer, Renamed, RecheckAmbiguous, Blank, RecheckError,
    Connected, Disconnected, UnknownLink, HidError, HidCleanup
};

struct Expectation {
    ProbeCase scenario;
    int code;
    unsigned reads;
    unsigned hid;
};

TEST(ProbeControl, Interfaces)
{
    constexpr Expectation examples[]{
        {ProbeCase::BadArgument, 2, 0, 0}, {ProbeCase::Disabled, 2, 0, 0},
        {ProbeCase::Elevated, 2, 0, 0}, {ProbeCase::UnknownRights, 2, 0, 0},
        {ProbeCase::NotInteractive, 2, 0, 0}, {ProbeCase::Redirected, 2, 0, 0},
        {ProbeCase::FirstReject, 3, 0, 0}, {ProbeCase::FirstEof, 3, 0, 0}, {ProbeCase::BadName, 3, 0, 0},
        {ProbeCase::None, 3, 1, 0}, {ProbeCase::Ambiguous, 3, 1, 0}, {ProbeCase::SecondReject, 3, 1, 0},
        {ProbeCase::SecondEof, 3, 1, 0}, {ProbeCase::StreamLoss, 2, 1, 0},
        {ProbeCase::Stale, 4, 1, 0}, {ProbeCase::FirstError, 4, 1, 0},
        {ProbeCase::TargetGone, 4, 2, 0}, {ProbeCase::ChangedContainer, 4, 2, 0}, {ProbeCase::Renamed, 4, 2, 0},
        {ProbeCase::RecheckAmbiguous, 4, 2, 0}, {ProbeCase::Blank, 4, 2, 0}, {ProbeCase::RecheckError, 4, 2, 0},
        {ProbeCase::Connected, 0, 2, 1}, {ProbeCase::Disconnected, 0, 2, 1}, {ProbeCase::UnknownLink, 0, 2, 1},
        {ProbeCase::HidError, 4, 2, 1}, {ProbeCase::HidCleanup, 5, 2, 1}
    };
    for (const auto example : examples) {
        SCOPED_TRACE(static_cast<int>(example.scenario));
        InterfaceOperations operations;
        InterfaceInteraction interaction;
        PairedRead initial = ownBatch({record()});
        PairedRead later = initial;
        Link link = Link::Connected;
        const wchar_t* option = L"--interfaces";
        switch (example.scenario) {
        case ProbeCase::BadArgument: option = L"--interfaces=invalid"; break;
        case ProbeCase::Disabled: operations.enabled = false; break;
        case ProbeCase::Elevated: interaction.rights.elevated = true; break;
        case ProbeCase::UnknownRights: interaction.rights.known = false; break;
        case ProbeCase::NotInteractive: interaction.rights.interactiveSession = false; break;
        case ProbeCase::Redirected: interaction.streams.error = false; break;
        case ProbeCase::FirstReject: interaction.answers[1] = L"NO<private-input>"; break;
        case ProbeCase::FirstEof: interaction.answers[1] = std::nullopt; break;
        case ProbeCase::BadName: interaction.answers[0] = L"<private-name>"; break;
        case ProbeCase::None: initial = ownBatch({}); break;
        case ProbeCase::Ambiguous: initial = ownBatch({record(), record(containerB, chromecast, 2)}); break;
        case ProbeCase::SecondReject: interaction.answers[2] = L"NO<private-input>"; break;
        case ProbeCase::SecondEof: interaction.answers[2] = std::nullopt; break;
        case ProbeCase::StreamLoss: interaction.loseConsoleAt = 6; break;
        case ProbeCase::Stale: operations.stale = true; break;
        case ProbeCase::FirstError: initial = Failure{Step::ReadPaired, Reason::Access}; break;
        case ProbeCase::TargetGone: later = ownBatch({}); break;
        case ProbeCase::ChangedContainer: later = ownBatch({record(containerB)}); break;
        case ProbeCase::Renamed: later = ownBatch({record(containerA, googleTV)}); break;
        case ProbeCase::RecheckAmbiguous: later = ownBatch({record(), record(containerB, chromecast, 2)}); break;
        case ProbeCase::Blank: later = ownBatch({record(containerA, u"")}); break;
        case ProbeCase::RecheckError: later = Failure{Step::ReadPaired, Reason::Access}; break;
        case ProbeCase::Connected: break;
        case ProbeCase::Disconnected: link = Link::Disconnected; later = ownBatch({record(containerA, chromecast, 1, link)}); break;
        case ProbeCase::UnknownLink: link = Link::Unknown; later = ownBatch({record(containerA, chromecast, 1, link)}); break;
        case ProbeCase::HidError: operations.api->entries.clear(); break;
        case ProbeCase::HidCleanup: operations.api->destroyError = ERROR_INVALID_HANDLE; break;
        }
        operations.source->rounds = {initial, later};
        EXPECT_EQ(runProbe(1, option, interaction, operations), example.code);
        EXPECT_EQ(operations.opens, example.reads == 0 ? 0U : 1U);
        EXPECT_EQ(operations.source->reads, example.reads);
        EXPECT_EQ(operations.rechecks, example.reads == 2 ? 1U : 0U);
        EXPECT_EQ(operations.api->classCalls, static_cast<int>(example.hid));
        EXPECT_EQ(operations.api->created, operations.api->destroyed);
        EXPECT_EQ(interaction.closed, example.reads);
        EXPECT_EQ(interaction.observed.has_value(), example.code == 0);
        if (interaction.observed) {
            EXPECT_EQ(interaction.observed->link, link);
            EXPECT_EQ(interaction.observed->interfaceCount, 1U);
        }
    }
}

} // namespace
} // namespace motedeck::device::test
