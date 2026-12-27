#include "platform/windows/device/paired/selected_query.h"
#include "platform/windows/device/paired/paired_work_p.h"

#include "core/remote_profile.h"

namespace motedeck::device {
namespace {

PairedRead readBatch(PairedSource& source, const QueryControl& control) noexcept
{
    try {
        return source.read(control);
    } catch (const std::bad_alloc&) {
        return Failure{Step::ReadPaired, Reason::Capacity};
    } catch (...) {
        return Failure{Step::ReadPaired, Reason::Unexpected};
    }
}

std::optional<Failure> confirmUniqueName(const PairedBatch& batch, const SelectedObservation& selected,
                                         NameClass name, const QueryControl& control) noexcept
{
    const auto candidates = buildCandidates(batch, kRemoteProfileId, &control);
    if (const auto* failure = std::get_if<Failure>(&candidates)) {
        return *failure;
    }
    const auto bit = nameBit(name);
    const Candidate* matchingRow = nullptr;
    for (const auto& row : *std::get<std::shared_ptr<const CandidateRows>>(candidates)) {
        if ((row.nameMask & bit) != 0) {
            if (matchingRow) {
                return Failure{Step::Match, Reason::Unconfirmed};
            }
            matchingRow = &row;
        }
    }
    if (!matchingRow || matchingRow->key != selected.key || (selected.nameMask & bit) == 0) {
        return Failure{Step::Match, Reason::Unconfirmed};
    }
    return std::nullopt;
}

struct ReadSelected {
    std::shared_ptr<PairedSource> source;
    config::EntityKey target;
    std::optional<NameClass> requiredUniqueName;

    SelectedResult operator()(const QueryControl& control)
    {
        auto selected = paired_detail::readSelected(source.get(), target, requiredUniqueName, control,
                                                    detail::SelectionScope::ObservationOnly);
        if (const auto* failure = std::get_if<Failure>(&selected)) {
            return *failure;
        }
        return std::move(std::get<detail::SelectedMatch>(selected).observation);
    }
};

void noAcceptanceSideEffect() noexcept {}

} // namespace

detail::MatchResult paired_detail::readSelected(PairedSource* source, const config::EntityKey& target,
                                                std::optional<NameClass> requiredUniqueName,
                                                const QueryControl& control, detail::SelectionScope scope) noexcept
{
    if (!source) {
        return Failure{Step::ReadPaired, Reason::Unexpected};
    }
    if (requiredUniqueName && nameBit(*requiredUniqueName) == 0) {
        return Failure{Step::Match, Reason::Unconfirmed};
    }
    const auto batch = readBatch(*source, control);
    if (const auto stopped = control.interruption()) {
        return *stopped;
    }
    if (const auto* failure = std::get_if<Failure>(&batch)) {
        return *failure;
    }
    const auto& rows = std::get<std::shared_ptr<const PairedBatch>>(batch);
    if (!rows) {
        return Failure{Step::ReadPaired, Reason::Malformed};
    }
    auto selected = detail::matchSelectedImpl(*rows, kRemoteProfileId, target, &control, scope);
    if (requiredUniqueName) {
        if (const auto* match = std::get_if<detail::SelectedMatch>(&selected)) {
            if (const auto failure = confirmUniqueName(*rows, *match->observation, *requiredUniqueName, control)) {
                return *failure;
            }
        }
    }
    return selected;
}

SelectedQuery::SelectedQuery(std::shared_ptr<PairedSource> source,
                             std::unique_ptr<Clock> clock, std::unique_ptr<Worker> worker)
    : m_source(std::move(source)), m_slot(std::move(clock), std::move(worker))
{
}

StartResult SelectedQuery::startSelected(std::string_view profileId, const config::EntityKey& target,
                                         std::optional<NameClass> requiredUniqueName,
                                         std::optional<MonotonicTime> deadline)
{
    const auto prepare = [this, &target, requiredUniqueName] {
        const ReadSelected request{m_source, target, requiredUniqueName};
        return QuerySlot<SelectedObservation>::Work(request);
    };
    return m_slot.start(profileId, &target, deadline, prepare, noAcceptanceSideEffect);
}

} // namespace motedeck::device
