#include "common/diagnostics/snapshot_data.h"

#include <algorithm>
#include <map>
#include <utility>

namespace motedeck::diagnostics::detail {
namespace {

using Clock = std::chrono::steady_clock;
constexpr std::array kSlots{LogSlot::Backup, LogSlot::Current};

struct SlotSample {
    ProcessRole role;
    LogSlot slot;
    SlotStamp before;
    SlotRead read;
    SlotStamp after;
};

bool sameFile(const SlotStamp& first, const SlotStamp& second) noexcept
{
    return first.status == SlotStatus::Ready && second.status == SlotStatus::Ready
        && first.volume == second.volume && first.id == second.id;
}

bool sameStamp(const SlotStamp& first, const SlotStamp& second) noexcept
{
    if (first.status != second.status) {
        return false;
    }
    if (first.status != SlotStatus::Ready) {
        return true;
    }
    return sameFile(first, second) && first.length == second.length && first.modified == second.modified;
}

bool stableSlot(const SlotSample& sample) noexcept
{
    return sameStamp(sample.before, sample.read.stamp) && sameStamp(sample.before, sample.after);
}

bool knownLoss(const Record& record) noexcept
{
    const auto& event = record.event;
    return event.kind == EventKind::Dropped || event.kind == EventKind::Rejected
        || (event.kind == EventKind::Storage && (event.result == Result::Degraded || event.count.has_value()));
}

bool duplicatesLaterSlot(const std::vector<SlotSample>& samples, std::size_t index)
{
    const auto& sample = samples[index];
    for (++index; index < samples.size(); ++index) {
        if (sameFile(sample.read.stamp, samples[index].read.stamp)) {
            return true;
        }
    }
    return false;
}

SnapshotFile filter(const SlotSample& sample, bool duplicate)
{
    SnapshotFile source{};
    source.role = sample.role;
    source.slot = sample.slot;
    source.changed = !stableSlot(sample);
    if (sample.read.stamp.status == SlotStatus::Missing && sample.before.status == SlotStatus::Missing
        && sample.after.status == SlotStatus::Missing) {
        return source;
    }
    if (duplicate || (!sameFile(sample.before, sample.read.stamp) && !sameFile(sample.after, sample.read.stamp))) {
        source.status = MemberStatus::Unreadable;
        return source;
    }
    source.truncated = sample.read.stamp.length > kFileLimit;
    const auto rows = parseLines(sample.read.bytes, sample.role, source.truncated);
    auto retained = parseRetainedPrefix(rows);
    if (retained.valid) {
        source.retained = std::move(retained.incidents);
    }
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const auto& row = rows[index];
        if (!row || ((row->retention || row->event.kind == EventKind::Retained)
                     && (index >= retained.consumed || !retained.valid))) {
            source.discarded += (std::max)(row.discarded, std::size_t{1});
            continue;
        }
        source.contents += encodeRecord(*row);
        source.records.push_back(*row);
    }
    source.status = source.contents.empty() && source.discarded != 0 ? MemberStatus::Filtered : MemberStatus::Included;
    return source;
}

void checkSequence(const SnapshotFile& file, std::map<std::pair<ProcessRole, std::uint64_t>, std::uint64_t>& seen,
                   bool& incomplete)
{
    for (const auto& record : file.records) {
        auto& last = seen[{record.role, record.position.runId}];
        if (last != 0 && (record.position.sequence <= last || record.position.sequence - last != 1)) {
            incomplete = true;
        }
        last = (std::max)(last, record.position.sequence);
        incomplete |= knownLoss(record);
    }
}

void validateFaultHistory(Snapshot& snapshot)
{
    std::array<FaultBook, kProcessRoles.size()> books;
    std::array<bool, kProcessRoles.size()> gaps{};
    for (auto& member : snapshot.files) {
        const auto index = static_cast<std::size_t>(member.role);
        auto& book = books[index];
        const auto& retained = member.retained;
        const bool conflicting = !retained.empty() && !gaps[index] && !member.changed && !member.truncated
            && !book.preservesKnownPins(retained);
        if (conflicting) {
            member.retained.clear();
        } else if (!retained.empty()) {
            book.replace(retained);
        }
        bool changed = false;
        auto next = member.records.begin();
        for (auto item = member.records.begin(); item != member.records.end(); ++item) {
            const bool retainedRow = item->retention || item->event.kind == EventKind::Retained;
            if ((retainedRow && conflicting) || (item->faultCount && !book.applyCounts(*item))) {
                ++member.discarded;
                changed = true;
                continue;
            }
            snapshot.incomplete |= (item->retention && item->retention->countIncomplete.value_or(false))
                || (item->faultCount && item->faultCount->countIncomplete);
            if (!retainedRow && !item->faultCount) {
                book.observe(*item);
            }
            if (next != item) {
                *next = std::move(*item);
            }
            ++next;
        }
        member.records.erase(next, member.records.end());
        if (changed) {
            member.contents.clear();
            for (const auto& record : member.records) {
                member.contents += encodeRecord(record);
            }
            if (member.contents.empty()) {
                member.status = MemberStatus::Filtered;
            }
        }
        gaps[index] |= member.discarded != 0 || member.truncated || member.changed || member.status == MemberStatus::Unreadable;
        snapshot.incomplete |= gaps[index];
    }
}

} // namespace

bool cancelled(const CancelFlag& flag) noexcept
{
    return flag && flag->load(std::memory_order_acquire);
}

bool Snapshot::hasRecords() const noexcept
{
    return std::any_of(files.begin(), files.end(), [](const SnapshotFile& file) { return !file.records.empty(); });
}

Snapshot collectSnapshot(LogPlatform& platform, const std::shared_ptr<FlushCoordinator>& coordinator,
                         SnapshotProbe* probe, RoleSet roles, const CancelFlag& stop)
{
    Snapshot snapshot;
    std::array<RefreshObservation, kProcessRoles.size()> refreshed{};
    if (cancelled(stop)) {
        snapshot.cancelled = true;
        return snapshot;
    }
    const auto source = platform.openSnapshotSource();
    if (!source || !source->verify()) {
        snapshot.incomplete = true;
        return snapshot;
    }
    const auto deadline = Clock::now() + std::chrono::seconds{1};
    for (const auto role : kProcessRoles) {
        if (roles.contains(role)) {
            const auto index = static_cast<std::size_t>(role);
            refreshed[index] = probe ? probe->observe(source, coordinator, role, deadline, stop) : RefreshObservation{};
        }
    }
    std::vector<SlotSample> samples;
    for (unsigned attempt = 1; attempt <= 2; ++attempt) {
        snapshot.attempts = attempt;
        samples.clear();
        if (!source->verify()) {
            snapshot.incomplete = true;
            return snapshot;
        }
        for (const auto role : kProcessRoles) {
            if (!roles.contains(role)) {
                continue;
            }
            for (const auto slot : kSlots) {
                if (cancelled(stop)) {
                    snapshot.cancelled = true;
                    return snapshot;
                }
                samples.push_back({role, slot, source->inspectSlot(role, slot), {}, {}});
            }
        }
        for (auto& sample : samples) {
            if (cancelled(stop)) {
                snapshot.cancelled = true;
                return snapshot;
            }
            sample.read = source->readSlot(sample.role, sample.slot);
        }
        for (auto& sample : samples) {
            sample.after = source->inspectSlot(sample.role, sample.slot);
        }
        if (!source->verify()) {
            snapshot.incomplete = true;
            return snapshot;
        }
        snapshot.stable = std::all_of(samples.begin(), samples.end(), stableSlot);
        if (snapshot.stable) {
            break;
        }
    }
    snapshot.incomplete = !snapshot.stable;
    for (const auto role : kProcessRoles) {
        if (roles.contains(role)) {
            const auto index = static_cast<std::size_t>(role);
            const auto& observed = refreshed[index];
            const auto final = probe ? probe->observe(source, coordinator, role, deadline, stop, &observed).status
                                     : RefreshStatus::Unknown;
            snapshot.refresh[index] = final;
            snapshot.incomplete |= (final != RefreshStatus::Complete && final != RefreshStatus::Offline)
                || observed.status == RefreshStatus::Incomplete;
        }
    }
    if (cancelled(stop)) {
        snapshot.cancelled = true;
        return snapshot;
    }
    if (!source->verify()) {
        snapshot.incomplete = true;
        return snapshot;
    }
    std::map<std::pair<ProcessRole, std::uint64_t>, std::uint64_t> sequences;
    for (std::size_t index = 0; index < samples.size(); ++index) {
        auto member = filter(samples[index], duplicatesLaterSlot(samples, index));
        snapshot.incomplete |= member.discarded != 0 || member.truncated || member.status == MemberStatus::Unreadable;
        checkSequence(member, sequences, snapshot.incomplete);
        snapshot.files.push_back(std::move(member));
    }
    validateFaultHistory(snapshot);
    return snapshot;
}

} // namespace motedeck::diagnostics::detail
