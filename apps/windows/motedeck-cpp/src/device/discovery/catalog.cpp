#include "device/discovery/catalog.h"

#include "core/remote_profile.h"

#include <algorithm>
#include <new>
#include <type_traits>
#include <utility>

namespace motedeck::device {
namespace {

PairedRead readPaired(PairedSource& source, const QueryControl& control) noexcept
{
    try {
        return source.read(control);
    } catch (const std::bad_alloc&) {
        return Failure{Step::ReadPaired, Reason::Capacity};
    } catch (...) {
        return Failure{Step::ReadPaired, Reason::Unexpected};
    }
}

bool compareKey(const Candidate& candidate, const config::EntityKey& key) noexcept
{
    return candidate.key.text < key.text;
}

const CandidateRows& emptyRows()
{
    static const CandidateRows rows(std::initializer_list<Candidate>{});
    return rows;
}

} // namespace

static_assert(std::is_nothrow_copy_assignable_v<std::optional<Round>>);
static_assert(std::is_nothrow_copy_assignable_v<std::optional<Failure>>);

CatalogView::CatalogView()
{
    static_cast<void>(emptyRows());
}

const CandidateRows& CatalogView::rows() const noexcept
{
    return m_rows ? *m_rows : emptyRows();
}

Catalog::Catalog(std::shared_ptr<PairedSource> source, std::unique_ptr<Clock> clock,
                 std::unique_ptr<Worker> worker)
    : m_source(std::move(source)), m_owner(std::make_shared<const Round::Owner>()),
      m_slot(std::move(clock), std::move(worker))
{
}

StartResult Catalog::startRefresh(std::string_view profileId, std::optional<MonotonicTime> deadline)
{
    bool accepted = false;
    const auto result = m_slot.start(profileId, nullptr, deadline, [this] { return prepareRefresh(); },
                                     [this, &accepted] { beginRefresh(); accepted = true; });
    if (accepted && result.failure) {
        fail(*result.failure);
    }
    return result;
}

CatalogPoll Catalog::poll() noexcept
{
    auto result = m_slot.poll();
    if (result.status == PollStatus::Success) {
        m_view.m_rows = result.value->rows;
        m_view.m_round = result.value->round;
        m_view.m_failure.reset();
        m_view.m_phase = CatalogPhase::Ready;
    } else if (result.status == PollStatus::Failure) {
        fail(*result.failure);
    }
    return {result.status, result.failure, result.cleanup};
}

CancelResult Catalog::cancel() noexcept
{
    const auto withdrawal = m_slot.withdraw();
    const auto& result = withdrawal.result;
    if (result.status == CancelStatus::Retired && result.failure
        && !withdrawal.newlyCancelled) {
        fail(*result.failure);
    } else if (result.status == CancelStatus::Retired || m_view.m_phase == CatalogPhase::Ready) {
        m_view.m_round.reset();
        m_view.m_failure.reset();
        m_view.m_phase = CatalogPhase::Cancelled;
    }
    return result;
}

CloseResult Catalog::close() noexcept
{
    const auto result = m_slot.close();
    if (result.status == CloseStatus::Closing) {
        m_view.m_rows.reset();
        m_view.m_round.reset();
        m_view.m_failure.reset();
        m_view.m_phase = CatalogPhase::Closed;
    }
    return result;
}

WaitResult Catalog::waitClosed() noexcept
{
    return m_slot.waitClosed();
}

ChoiceResult Catalog::checkChoice(const Round& round, std::string_view profileId,
                                 const config::EntityKey& key) const noexcept
{
    if (const auto failure = validateRequest(profileId, &key)) {
        return *failure;
    }
    if (m_view.m_phase != CatalogPhase::Ready || !round.m_token
        || round.m_token->owner != m_owner || m_view.m_round->m_token != round.m_token) {
        return Failure{Step::Request, Reason::Stale};
    }
    const auto& rows = m_view.rows();
    const auto match = std::lower_bound(rows.begin(), rows.end(), key, compareKey);
    if (match == rows.end() || match->key != key) {
        return Failure{Step::Match, Reason::NotFound};
    }
    return Eligible{};
}

QuerySlot<Catalog::Result>::Work Catalog::prepareRefresh()
{
    return Refresh{m_source, Round(std::make_shared<const Round::Token>(Round::Token{m_owner}))};
}

void Catalog::beginRefresh() noexcept
{
    m_view.m_round.reset();
    m_view.m_failure.reset();
    m_view.m_phase = CatalogPhase::Refreshing;
}

void Catalog::fail(Failure failure) noexcept
{
    m_view.m_round.reset();
    m_view.m_failure = failure;
    m_view.m_phase = CatalogPhase::Failed;
}

QuerySlot<Catalog::Result>::Outcome Catalog::Refresh::operator()(const QueryControl& control)
{
    if (!source) {
        return Failure{Step::ReadPaired, Reason::Unexpected};
    }
    auto batch = readPaired(*source, control);
    if (const auto stopped = control.interruption()) {
        return *stopped;
    }
    if (const auto* failure = std::get_if<Failure>(&batch)) {
        return *failure;
    }
    const auto& input = std::get<std::shared_ptr<const PairedBatch>>(batch);
    if (!input) {
        return Failure{Step::ReadPaired, Reason::Malformed};
    }
    auto candidates = buildCandidates(*input, kRemoteProfileId, &control);
    if (const auto* failure = std::get_if<Failure>(&candidates)) {
        return *failure;
    }
    try {
        auto rows = std::get<std::shared_ptr<const CandidateRows>>(std::move(candidates));
        return std::make_shared<const Result>(Result{std::move(rows), std::move(round)});
    } catch (const std::bad_alloc&) {
        return Failure{Step::Match, Reason::Capacity};
    }
}

} // namespace motedeck::device
