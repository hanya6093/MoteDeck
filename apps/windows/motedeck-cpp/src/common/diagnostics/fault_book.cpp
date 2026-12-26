#include "common/diagnostics/fault_book.h"

#include <algorithm>
#include <limits>
#include <set>
#include <tuple>
#include <utility>

#include "common/diagnostics/log_writer.h"

namespace motedeck::diagnostics::detail {
namespace {

bool terminal(EventKind kind) noexcept
{
    return kind == EventKind::Halt || kind == EventKind::Resume;
}

bool basis(const Record& record) noexcept
{
    const auto kind = record.event.kind;
    return kind != EventKind::Invalid && !isRecovery(kind)
        && (kind < EventKind::Storage || kind == EventKind::Export
            || kind == EventKind::QtWarning || kind == EventKind::QtCritical || kind == EventKind::QtFatal
            || kind == EventKind::CorrelationUnavailable);
}

bool sameRun(const Record& first, const Record& second) noexcept
{
    return first.role == second.role && first.position.runId == second.position.runId;
}

bool sameOrigin(const Record& first, const Record& second) noexcept
{
    return sameRun(first, second) && first.position.sequence == second.position.sequence;
}

bool sameIncident(const Record& first, const Record& second) noexcept
{
    return sameRun(first, second) && first.event.fault && second.event.fault
        && first.event.fault->subject == second.event.fault->subject
        && first.event.fault->stage == second.event.fault->stage;
}

bool sameFault(const Record& first, const Record& second) noexcept
{
    return first.event.kind == EventKind::Fault && second.event.kind == EventKind::Fault
        && first.event.fault->certainty == second.event.fault->certainty
        && first.event.reason == second.event.reason && first.event.errorCode == second.event.errorCode;
}

bool confirmed(const Record& record) noexcept
{
    return record.event.fault && record.event.fault->certainty == Certainty::Confirmed;
}

bool firstFact(const Record& record) noexcept
{
    return record.event.kind == EventKind::Fault;
}

bool confirmedFault(const Record& record) noexcept
{
    return firstFact(record) && confirmed(record);
}

bool fixedRecord(const std::vector<Record>& records, std::vector<Record>::const_iterator item)
{
    return item == records.begin() || (basis(records.front()) && item == std::next(records.begin()))
        || item == std::find_if(records.begin(), records.end(), firstFact)
        || item == std::find_if(records.begin(), records.end(), confirmedFault)
        || (std::next(item) == records.end() && terminal(item->event.kind));
}

void add(std::uint32_t& value, std::uint32_t increment, Incident& incident) noexcept
{
    if (increment > std::numeric_limits<std::uint32_t>::max() - value) {
        incident.countIncomplete = true;
    }
    value = saturatingAdd(value, increment);
    incident.dirty = true;
}

void trim(Incident& incident)
{
    auto& records = incident.records;
    if (records.size() <= kIncidentRecordLimit) {
        return;
    }
    auto oldest = records.end();
    auto preferred = records.end();
    for (auto item = records.begin(); item != records.end(); ++item) {
        if (fixedRecord(records, item)) {
            continue;
        }
        if (oldest == records.end()) {
            oldest = item;
        }
        if (!confirmed(*item) || item->event.kind == EventKind::Retry) {
            preferred = item;
            break;
        }
    }
    const auto erased = preferred == records.end() ? oldest : preferred;
    incident.countIncomplete |= erased->event.kind == EventKind::Fault;
    records.erase(erased);
    add(incident.omitted, 1, incident);
}

Record original(const Record& record)
{
    auto restored = record;
    restored.position = record.retention->origin;
    restored.retention.reset();
    return restored;
}

bool validIncident(const Incident& incident)
{
    const auto& records = incident.records;
    if (records.empty() || records.size() > kIncidentRecordLimit) {
        return false;
    }
    const bool context = basis(records.front());
    if (context && records.size() < 2) {
        return false;
    }
    const auto& initial = records[context ? 1 : 0];
    if (!initial.event.fault || (context && !sameRun(records.front(), initial))) {
        return false;
    }
    for (std::size_t index = context ? 1 : 0; index < records.size(); ++index) {
        const auto& record = records[index];
        if (!sameIncident(initial, record)
            || (index > 0 && record.position.sequence <= records[index - 1].position.sequence)
            || (terminal(record.event.kind) && index + 1 < records.size())) {
            return false;
        }
    }
    return true;
}

bool distinctOrigins(const std::vector<Incident>& incidents)
{
    std::set<std::pair<std::uint64_t, std::uint64_t>> seen;
    for (const auto& incident : incidents) {
        for (const auto& record : incident.records) {
            if (!seen.emplace(record.position.runId, record.position.sequence).second) {
                return false;
            }
        }
    }
    return true;
}

bool consistentPins(const std::vector<Incident>& incidents)
{
    for (const auto& incident : incidents) {
        if (!incident.pinned) {
            continue;
        }
        const auto& stop = incident.records.back();
        if (stop.event.kind != EventKind::Halt || !stop.event.fault) {
            return false;
        }
        for (const auto& other : incidents) {
            const auto& terminal = other.records.back();
            if (&incident != &other && terminal.event.fault->subject == stop.event.fault->subject
                && (other.pinned || (sameRun(stop, terminal) && terminal.position.sequence > stop.position.sequence
                     && (terminal.event.kind == EventKind::Halt || (terminal.event.kind == EventKind::Resume && confirmed(terminal)))))) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

const Record& anchor(const Incident& incident) noexcept
{
    return incident.records[basis(incident.records.front()) ? 1 : 0];
}

const Incident* FaultBook::active(const Record& record) const noexcept
{
    for (auto incident = incidents_.rbegin(); incident != incidents_.rend(); ++incident) {
        const auto& last = incident->records.back();
        if (sameIncident(last, record) && !terminal(last.event.kind)) {
            return &*incident;
        }
    }
    return nullptr;
}

Incident* FaultBook::active(const Record& record) noexcept
{
    return const_cast<Incident*>(std::as_const(*this).active(record));
}

bool FaultBook::repeatsFault(const Record& record) const noexcept
{
    const auto* current = active(record);
    if (!current || record.event.kind != EventKind::Fault) {
        return false;
    }
    for (const auto& fact : current->records) {
        if (sameFault(fact, record)) {
            return true;
        }
    }
    return false;
}

bool FaultBook::mayEvict(const Record& record) const noexcept
{
    return isRecovery(record.event.kind) && incidents_.size() == kIncidentLimit && !active(record);
}

bool FaultBook::applyCounts(const Record& record) noexcept
{
    const auto& update = *record.faultCount;
    for (auto& incident : incidents_) {
        const auto& begin = anchor(incident);
        if (begin.role != record.role || begin.position.runId != update.anchorRun || begin.position.sequence != update.anchorSeq) {
            continue;
        }
        if (update.repeats < incident.repeats || update.omitted != incident.omitted
            || (incident.countIncomplete && !update.countIncomplete)) {
            incident.countIncomplete = true;
            return false;
        }
        incident.repeats = update.repeats;
        incident.countIncomplete = update.countIncomplete;
        incident.dirty = false;
        return true;
    }
    return false;
}

bool FaultBook::preservesKnownPins(const std::vector<Incident>& replacement) const noexcept
{
    for (const auto& incident : incidents_) {
        const auto& initial = anchor(incident);
        const auto& final = incident.records.back();
        bool represented = false;
        for (const auto& candidate : replacement) {
            if (sameOrigin(initial, anchor(candidate))) {
                represented = true;
                if (sameOrigin(final, candidate.records.back()) && incident.pinned != candidate.pinned) {
                    return false;
                }
                break;
            }
        }
        if (incident.pinned && !represented) {
            return false;
        }
    }
    return true;
}

void FaultBook::markCountIncomplete(std::size_t group) noexcept
{
    auto& incident = incidents_[group];
    if (!incident.countIncomplete) {
        incident.countIncomplete = true;
        incident.dirty = true;
    }
}

void FaultBook::reportKnownLoss() noexcept
{
    for (std::size_t group = 0; group < incidents_.size(); ++group) {
        markCountIncomplete(group);
    }
}

void FaultBook::clearDirty() noexcept
{
    for (auto& incident : incidents_) {
        incident.dirty = false;
    }
}

void FaultBook::unpin(ProcessRole subject) noexcept
{
    for (auto& incident : incidents_) {
        if (incident.records.back().event.fault->subject == subject) {
            incident.pinned = false;
        }
    }
}

void FaultBook::addIncident(Incident incident)
{
    if (incidents_.size() == kIncidentLimit) {
        auto old = std::find_if(incidents_.begin(), incidents_.end(), [](const Incident& value) { return !value.pinned; });
        if (old == incidents_.end()) {
            return;
        }
        add(incident.omitted, old->omitted, incident);
        add(incident.omitted, static_cast<std::uint32_t>(old->records.size()), incident);
        incidents_.erase(old);
    }
    incidents_.push_back(std::move(incident));
}

void FaultBook::observe(const Record& record)
{
    if (!isRecovery(record.event.kind)) {
        if (basis(record)) {
            preceding_ = record;
        }
        return;
    }
    const auto kind = record.event.kind;
    if (kind == EventKind::Halt || (kind == EventKind::Resume && confirmed(record))) {
        unpin(record.event.fault->subject);
    }
    auto* incident = active(record);
    if (!incident) {
        Incident created;
        if (kind == EventKind::Fault && preceding_ && sameRun(*preceding_, record)) {
            bool repeatedContext = false;
            for (const auto& previous : incidents_) {
                repeatedContext |= sameOrigin(previous.records.front(), *preceding_);
            }
            if (!repeatedContext) {
                created.records.push_back(*preceding_);
            }
        }
        created.records.push_back(record);
        created.pinned = kind == EventKind::Halt;
        addIncident(std::move(created));
        return;
    }
    if (repeatsFault(record)) {
        add(incident->repeats, 1, *incident);
        return;
    }
    incident->records.push_back(record);
    incident->pinned = kind == EventKind::Halt;
    trim(*incident);
}

void FaultBook::replace(std::vector<Incident> incidents)
{
    preceding_.reset();
    incidents_ = std::move(incidents);
}

const std::vector<Incident>& FaultBook::incidents() const noexcept
{
    return incidents_;
}

std::vector<FaultGroup> FaultBook::view() const
{
    std::vector<FaultGroup> groups;
    for (const auto& incident : incidents_) {
        const auto& records = incident.records;
        const auto& first = records[basis(records.front()) ? 1 : 0];
        const auto& end = records.back();
        const auto certainty = std::any_of(records.begin(), records.end(), confirmed)
            ? Certainty::Confirmed : Certainty::Suspected;
        FaultGroup group{first.role, first.position.runId, first.event.fault->subject, first.event.fault->stage,
                         certainty, first.event.kind != EventKind::Fault, end.event.kind == EventKind::Halt,
                         end.event.kind == EventKind::Resume && confirmed(end), incident.pinned, incident.countIncomplete,
                         incident.repeats, incident.omitted, {}};
        for (const auto& record : records) {
            group.facts.push_back(observation(record));
        }
        groups.push_back(std::move(group));
    }
    return groups;
}

RetainedPrefix parseRetainedPrefix(const std::vector<LogLine>& rows)
{
    RetainedPrefix result;
    if (rows.empty() || !rows.front() || (!rows.front()->retention && rows.front()->event.kind != EventKind::Retained)) {
        return result;
    }
    result.valid = false;
    const auto& first = *rows.front();
    while (result.consumed < rows.size()) {
        const auto& item = rows[result.consumed];
        if (!item || (!item->retention && item->event.kind != EventKind::Retained)) {
            break;
        }
        if (!sameRun(first, *item) || item->position.sequence < first.position.sequence
            || item->position.sequence - first.position.sequence != result.consumed) {
            return result;
        }
        ++result.consumed;
        if (!item->retention) {
            result.valid = *item->event.count == result.consumed - 1 && !result.incidents.empty()
                && std::all_of(result.incidents.begin(), result.incidents.end(), validIncident)
                && distinctOrigins(result.incidents) && consistentPins(result.incidents);
            return result;
        }
        const auto& retained = *item->retention;
        if (retained.groupIndex == result.incidents.size() + 1 && retained.repeats && retained.omitted
            && retained.pinned && retained.countIncomplete) {
            result.incidents.push_back({{}, *retained.repeats, *retained.omitted, *retained.pinned,
                                        *retained.countIncomplete, false});
        } else if (retained.groupIndex != result.incidents.size() || retained.repeats || retained.omitted) {
            return result;
        }
        result.incidents.back().records.push_back(original(*item));
    }
    return result;
}

std::vector<LogLine> parseLines(std::string_view data, ProcessRole role, bool truncated)
{
    std::vector<LogLine> rows;
    if (truncated) {
        const auto first = data.find('\n');
        rows.push_back({{}, 1});
        if (first == std::string_view::npos) {
            return rows;
        }
        data.remove_prefix(first + 1);
    }
    while (!data.empty()) {
        const auto limit = data.find('\n');
        if (limit == std::string_view::npos) {
            rows.push_back({{}, 1, true});
            break;
        }
        auto decoded = decodeRecord(data.substr(0, limit + 1), role);
        if (decoded) {
            rows.push_back({std::move(decoded), 0});
        } else if (rows.empty() || rows.back()) {
            rows.push_back({{}, 1});
        } else {
            ++rows.back().discarded;
        }
        data.remove_prefix(limit + 1);
    }
    return rows;
}

Observation observation(const Record& record)
{
    return {record.role, record.event, record.position.runId, record.position.sequence, record.position.time};
}

} // namespace motedeck::diagnostics::detail
