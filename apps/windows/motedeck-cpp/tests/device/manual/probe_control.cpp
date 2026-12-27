#include "probe_control.h"

#include "core/remote_profile.h"

#include <thread>

namespace motedeck::device::manual {
namespace {

constexpr auto pollInterval = std::chrono::milliseconds(25);
enum class ProbeMode { Paired, Interfaces };

void showFailure(ProbeInteraction& interaction, Failure failure) noexcept
{
    ProbeEvent event{EventKind::Failure};
    event.failure = failure;
    interaction.write(event);
}

void showCleanup(ProbeInteraction& interaction, const Cleanup& cleanup) noexcept
{
    ProbeEvent event{EventKind::Cleanup};
    event.cleanup = cleanup;
    interaction.write(event);
}

std::optional<NameClass> chooseName(ProbeInteraction& interaction) noexcept
{
    interaction.write({EventKind::ChooseName});
    const auto input = interaction.readLine();
    if (input == L"1") {
        return NameClass::Chromecast;
    }
    if (input == L"2") {
        return NameClass::GoogleTV;
    }
    return std::nullopt;
}

bool confirm(ProbeInteraction& interaction, EventKind prompt) noexcept
{
    interaction.write({prompt});
    return interaction.readLine() == L"YES";
}

int checkInteraction(ProbeInteraction& interaction) noexcept
{
    if (!interaction.console().ready()) {
        return 2;
    }
    return interaction.interrupted() ? 3 : 0;
}

int reportQueryFailure(ProbeInteraction& interaction, const std::optional<Failure>& failure) noexcept
{
    if (failure && failure->step == Step::Request && failure->reason == Reason::Cancelled) {
        return 3;
    }
    showFailure(interaction, failure.value_or(Failure{Step::Request, Reason::Unexpected}));
    return 4;
}

template<class Query>
auto waitForOutput(Query& query, ProbeInteraction& interaction) noexcept
{
    for (;;) {
        if (interaction.interrupted()) {
            const auto withdrawn = query.cancel();
            decltype(query.poll()) result{};
            result.status = PollStatus::Failure;
            result.failure = withdrawn.failure.value_or(Failure{Step::Request, Reason::Cancelled});
            result.cleanup = withdrawn.cleanup;
            return result;
        }
        auto result = query.poll();
        if (result.status != PollStatus::Pending) {
            return result;
        }
        std::this_thread::sleep_for(pollInterval);
    }
}

template<class Query>
int closeQuery(Query& query, ProbeInteraction& interaction, int code) noexcept
{
    query.close();
    const auto wait = query.waitClosed();
    showCleanup(interaction, wait.cleanup);
    return wait.status == WaitStatus::ClosedConfirmed ? code : 5;
}

void showRecheck(ProbeInteraction& interaction, NameClass name, const SelectedObservation& observation) noexcept
{
    interaction.write({EventKind::RecheckObservation, name, 1, observation.link});
}

void showRecheck(ProbeInteraction& interaction, NameClass name, const InterfaceSummary& summary) noexcept
{
    ProbeEvent event{EventKind::RecheckObservation, name, 1, summary.link};
    event.interfaces = summary;
    interaction.write(event);
}

template<class Query>
int finishRecheck(const std::unique_ptr<Query>& query, ProbeInteraction& interaction,
                  const config::EntityKey& key, NameClass name)
{
    if (!query) {
        showFailure(interaction, {Step::Request, Reason::StartFailed});
        return 4;
    }
    if (interaction.interrupted()) {
        return closeQuery(*query, interaction, 3);
    }
    const auto start = query->startSelected(kRemoteProfileId, key, name);
    if (start.failure) {
        showFailure(interaction, *start.failure);
        return closeQuery(*query, interaction, 4);
    }
    const auto result = waitForOutput(*query, interaction);
    if (result.status != PollStatus::Success) {
        return closeQuery(*query, interaction, reportQueryFailure(interaction, result.failure));
    }
    if (interaction.interrupted()) {
        return closeQuery(*query, interaction, 3);
    }
    showRecheck(interaction, name, *result.value);
    return closeQuery(*query, interaction, 0);
}

int runRounds(Catalog& catalog, const std::shared_ptr<PairedSource>& source, ProbeOperations& operations,
              ProbeInteraction& interaction, NameClass name, ProbeMode mode)
{
    if (interaction.interrupted()) {
        return 3;
    }
    const auto start = catalog.startRefresh(kRemoteProfileId);
    if (start.failure) {
        showFailure(interaction, *start.failure);
        return 4;
    }
    const auto result = waitForOutput(catalog, interaction);
    if (result.status != PollStatus::Success) {
        return reportQueryFailure(interaction, result.failure);
    }
    if (interaction.interrupted()) {
        return 3;
    }

    std::size_t count = 0;
    const Candidate* target = nullptr;
    for (const auto& row : catalog.view().rows()) {
        if ((row.nameMask & nameBit(name)) != 0) {
            ++count;
            target = &row;
        }
    }
    interaction.write({EventKind::CandidateCount, name, count});
    if (count != 1) {
        return 3;
    }
    // Own the values through the prompt and qualification, even if the current round is revoked.
    const auto round = *catalog.view().round();
    const auto key = target->key;
    interaction.write({EventKind::FirstObservation, name, count, target->link});
    if (const auto code = checkInteraction(interaction)) {
        return code;
    }
    const auto approved = confirm(interaction, EventKind::AllowRecheck);
    if (const auto code = checkInteraction(interaction)) {
        return code;
    }
    if (!approved) {
        return 3;
    }
    const auto choice = operations.checkChoice(catalog, round, key);
    if (const auto* failure = std::get_if<Failure>(&choice)) {
        showFailure(interaction, *failure);
        return 4;
    }
    if (interaction.interrupted()) {
        return 3;
    }
    if (mode == ProbeMode::Interfaces) {
        return finishRecheck(operations.createInterfaceRecheck(source), interaction, key, name);
    }
    return finishRecheck(operations.createRecheck(source), interaction, key, name);
}

int runQueries(ProbeInteraction& interaction, ProbeOperations& operations, NameClass name, ProbeMode mode)
{
    if (interaction.interrupted()) {
        return 3;
    }
    const auto source = operations.openSource();
    if (!source) {
        showFailure(interaction, {Step::Request, Reason::StartFailed});
        return 4;
    }

    Catalog catalog(source);
    int code = 4;
    try {
        code = runRounds(catalog, source, operations, interaction, name, mode);
    } catch (const std::bad_alloc&) {
        showFailure(interaction, {Step::Request, Reason::Capacity});
    } catch (...) {
        showFailure(interaction, {Step::Request, Reason::Unexpected});
    }
    return closeQuery(catalog, interaction, code);
}

int runPreparedProbe(ProbeInteraction& interaction, ProbeOperations& operations, ProbeMode mode) noexcept
{
    const auto name = chooseName(interaction);
    if (const auto code = checkInteraction(interaction)) {
        return code;
    }
    if (!name) {
        return 3;
    }
    const auto approved = confirm(interaction, EventKind::AllowFirstRead);
    if (const auto code = checkInteraction(interaction)) {
        return code;
    }
    if (!approved) {
        return 3;
    }
    try {
        return runQueries(interaction, operations, *name, mode);
    } catch (const std::bad_alloc&) {
        showFailure(interaction, {Step::Request, Reason::Capacity});
    } catch (...) {
        showFailure(interaction, {Step::Request, Reason::Unexpected});
    }
    return 4;
}

int runWithInput(ProbeInteraction& interaction, ProbeOperations& operations, ProbeMode mode) noexcept
{
    const bool prepared = interaction.prepareInput();
    auto code = checkInteraction(interaction);
    if (code == 0) {
        code = prepared ? runPreparedProbe(interaction, operations, mode) : 2;
    }
    ProbeEvent event{EventKind::InputCleanup};
    event.cleanup = interaction.finishInput();
    interaction.write(event);
    return event.cleanup.state == CleanupState::Confirmed ? code : 5;
}

} // namespace

ChoiceResult ProbeOperations::checkChoice(Catalog& catalog, const Round& round,
                                          const config::EntityKey& key) noexcept
{
    return catalog.checkChoice(round, kRemoteProfileId, key);
}

std::unique_ptr<SelectedQuery> ProbeOperations::createRecheck(std::shared_ptr<PairedSource> source)
{
    return std::make_unique<SelectedQuery>(std::move(source));
}

int runProbe(int argumentCount, const wchar_t* argument, ProbeInteraction& interaction,
             ProbeOperations& operations) noexcept
{
    if (argumentCount != 1 || !argument) {
        return 2;
    }
    const std::wstring_view option(argument);
    auto mode = ProbeMode::Paired;
    if (option == L"--interfaces" && operations.supportsInterfaces()) {
        mode = ProbeMode::Interfaces;
    } else if (option != L"--paired") {
        return 2;
    }
    const auto permission = interaction.permission();
    if (!permission.known || permission.elevated || !permission.interactiveSession || !permission.ordinaryUser) {
        return 2;
    }
    if (const auto code = checkInteraction(interaction)) {
        return code;
    }
    return runWithInput(interaction, operations, mode);
}

} // namespace motedeck::device::manual
