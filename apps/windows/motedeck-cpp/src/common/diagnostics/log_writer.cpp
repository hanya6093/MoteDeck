#include "common/diagnostics/log_writer.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace motedeck::diagnostics::detail {
namespace {

constexpr auto kSampleWindow = std::chrono::seconds{1};
constexpr auto kRetryWindow = std::chrono::seconds{1};
constexpr auto kFlushInterval = std::chrono::milliseconds{250};
constexpr std::uint32_t kSampleLimit = 8;
constexpr std::uint32_t kFlushCount = 64;

Event eventFor(EventKind kind, Result result) noexcept
{
    Event event;
    event.kind = kind;
    event.result = result;
    return event;
}

bool maySample(const Event& event) noexcept
{
    if (event.request) {
        return false;
    }
    if (event.kind == EventKind::QtWarning) {
        return true;
    }
    return event.result == Result::Ok && (event.kind == EventKind::InputReceive
        || event.kind == EventKind::InputMap || event.kind == EventKind::InputDispatch);
}

bool matchesOriginal(const Record& row, const Record& original)
{
    auto record = row;
    record.position = row.retention->origin;
    record.retention.reset();
    return encodeRecord(record) == encodeRecord(original);
}

bool matchesMetadata(const Retention& retention, const Incident& incident, std::size_t group, bool first)
{
    if (retention.groupIndex != group + 1) {
        return false;
    }
    if (!first) {
        return !retention.repeats;
    }
    return retention.repeats && *retention.repeats >= incident.repeats && retention.omitted == incident.omitted
        && retention.pinned == incident.pinned && retention.countIncomplete
        && (!incident.countIncomplete || *retention.countIncomplete);
}

using IncompleteCounts = std::array<bool, kIncidentLimit>;

std::optional<IncompleteCounts> incompleteBlock(const std::vector<LogLine>& rows, std::string_view bytes,
                                                const FaultBook& backup)
{
    if (rows.empty() || !rows.front() || !rows.front()->retention) {
        return std::nullopt;
    }
    IncompleteCounts incomplete{};
    const auto& incidents = backup.incidents();
    const auto& first = *rows.front();
    std::size_t groupIndex = 0;
    std::size_t recordIndex = 0;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const auto& row = rows[index];
        if (!row) {
            const auto lastLine = bytes.rfind('\n');
            if (index + 1 != rows.size() || !row.trailingFragment || lastLine == std::string_view::npos
                || bytes.size() - lastLine - 1 >= kRecordLimit) {
                return std::nullopt;
            }
            break;
        }
        if (groupIndex >= incidents.size() || !row->retention || row->position.runId != first.position.runId
            || row->position.sequence < first.position.sequence
            || row->position.sequence - first.position.sequence != index) {
            return std::nullopt;
        }
        const auto& incident = incidents[groupIndex];
        const auto& retention = *row->retention;
        if (!matchesMetadata(retention, incident, groupIndex, recordIndex == 0)
            || !matchesOriginal(*row, incident.records[recordIndex])) {
            return std::nullopt;
        }
        if (recordIndex == 0) {
            incomplete[groupIndex] = *retention.repeats > incident.repeats
                || *retention.countIncomplete != incident.countIncomplete;
        }
        if (++recordIndex == incident.records.size()) {
            ++groupIndex;
            recordIndex = 0;
        }
    }
    return incomplete;
}

bool applyFile(FaultBook& faults, const std::vector<LogLine>& rows, bool confirmPriorPins = false)
{
    auto prefix = parseRetainedPrefix(rows);
    if (!prefix.valid || (prefix.consumed != 0 && confirmPriorPins && !faults.preservesKnownPins(prefix.incidents))) {
        return false;
    }
    if (prefix.consumed != 0) {
        faults.replace(std::move(prefix.incidents));
    }
    for (std::size_t index = prefix.consumed; index < rows.size(); ++index) {
        const auto& row = rows[index];
        if (row && row->faultCount) {
            if (!faults.applyCounts(*row)) {
                return false;
            }
        } else if (!row || row->retention || row->event.kind == EventKind::Retained) {
            return false;
        } else {
            faults.observe(*row);
        }
    }
    return true;
}

bool verifiedSlot(LogPlatform& platform, ProcessRole role, LogSlot slot, const SlotStamp& observed)
{
    const auto current = platform.inspectSlot(role, slot);
    if (observed.status == SlotStatus::Missing) {
        return current.status == SlotStatus::Missing;
    }
    return current.status == SlotStatus::Ready && current.volume == observed.volume && current.id == observed.id
        && current.length == observed.length && current.modified == observed.modified;
}

bool retentionRow(const LogLine& row)
{
    return row && (row->retention || row->event.kind == EventKind::Retained);
}

bool invalidCompleteLine(const LogLine& row) noexcept
{
    return !row && !row.trailingFragment;
}

} // namespace

std::uint32_t saturatingAdd(std::uint32_t value, std::uint32_t delta) noexcept
{
    const auto maximum = std::numeric_limits<std::uint32_t>::max();
    return delta > maximum - value ? maximum : value + delta;
}

void emitDebug(LogPlatform& platform, const Record& record, DebugOutputCounts& counts)
{
    const auto line = encodeRecord(record);
    if (line.empty()) {
        counts.rejected = saturatingAdd(counts.rejected, 1);
        return;
    }
    counts.attempts = saturatingAdd(counts.attempts, 1);
    if (!platform.tryDebugOutput(line)) {
        counts.rejected = saturatingAdd(counts.rejected, 1);
    }
}

LogWriter::LogWriter(ProcessRole role, std::uint64_t runId, LogPlatform& platform, WriterSourceObserver& sourceObserver)
    : role_(role), runId_(runId), platform_(platform), sourceObserver_(sourceObserver),
      windowStart_(platform.steadyNow()), lastFlush_(windowStart_)
{
}

void LogWriter::open()
{
    tryOpen();
}

void LogWriter::tryOpen()
{
    auto failed = platform_.openWriter(role_);
    if (!failed) {
        failed = restore();
    }
    if (failed) {
        storageFailed(*failed, nullptr);
        return;
    }
    sourceObserver_.setSource(platform_.writerSource());
    ready_ = true;
    lastFlush_ = platform_.steadyNow();
}

void LogWriter::accept(const Event& event, UtcTime time)
{
    advance();
    if (isDetail(event.kind)) {
        auto& count = details_[counterIndex(event.kind)];
        count = saturatingAdd(count, *event.count);
    } else {
        const Record candidate{event, role_, {runId_, sequence_ + 1, time}, {}, {}, {}};
        if (ready_ && faults_.mayEvict(candidate)
            && std::any_of(faults_.incidents().begin(), faults_.incidents().end(),
                           [](const Incident& incident) { return incident.dirty; })) {
            flushFaultCounts();
        }
        const bool repeatedFault = faults_.repeatsFault(candidate);
        if (sample(event, repeatedFault)) {
            writeEvent(event, time);
        } else if (repeatedFault) {
            faults_.observe(candidate);
        }
    }
}

bool LogWriter::sample(const Event& event, bool repeatedFault)
{
    if (event.request || (!repeatedFault && !maySample(event))) {
        return true;
    }
    const RateKey key{event.kind, event.result, event.reason,
                      event.fault ? std::optional{event.fault->subject} : std::nullopt,
                      event.fault ? std::optional{event.fault->stage} : event.stage,
                      event.fault ? std::optional{event.fault->certainty} : std::nullopt};
    auto& bucket = samples_[key];
    if (bucket.emitted < kSampleLimit) {
        ++bucket.emitted;
        return true;
    }
    bucket.suppressed = saturatingAdd(bucket.suppressed, 1);
    return false;
}

void LogWriter::addCounters(CounterKind kind, const EventCounts& counts)
{
    for (std::size_t index = 0; index < counts.size(); ++index) {
        if (counts[index] == 0) {
            continue;
        }
        incomplete_ = true;
        Event event;
        if (kind == CounterKind::Dropped) {
            event = eventFor(EventKind::Dropped, Result::Degraded);
            event.reason = Reason::Capacity;
        } else {
            event = eventFor(EventKind::Rejected, Result::Rejected);
            event.reason = Reason::Invalid;
        }
        event.count = counts[index];
        writeEvent(event, platform_.utcNow(), static_cast<EventKind>(index));
    }
}

void LogWriter::flushSummaries()
{
    for (std::size_t index = 0; index < details_.size(); ++index) {
        if (details_[index] != 0) {
            auto summary = eventFor(static_cast<EventKind>(index), Result::Ok);
            summary.count = std::exchange(details_[index], 0);
            writeEvent(summary, platform_.utcNow());
        }
    }
    EventCounts suppressed{};
    for (auto& [key, sample] : samples_) {
        auto& count = suppressed[counterIndex(std::get<0>(key))];
        count = saturatingAdd(count, std::exchange(sample.suppressed, 0));
    }
    for (std::size_t index = 0; index < suppressed.size(); ++index) {
        if (suppressed[index] != 0) {
            auto summary = eventFor(EventKind::Suppressed, Result::Skipped);
            summary.reason = Reason::Capacity;
            summary.count = suppressed[index];
            writeEvent(summary, platform_.utcNow(), static_cast<EventKind>(index));
        }
    }
}

void LogWriter::advance()
{
    const auto now = platform_.steadyNow();
    if (now - windowStart_ >= kSampleWindow) {
        flushSummaries();
        if (ready_) {
            flushFile();
        }
        samples_.clear();
        windowStart_ = now;
    }
    if (ready_ && now - lastFlush_ >= kFlushInterval
        && (unsettled_ || std::any_of(faults_.incidents().begin(), faults_.incidents().end(),
                                      [](const Incident& incident) { return incident.dirty; }))) {
        flushFile();
    }
}

void LogWriter::flush()
{
    flushSummaries();
    if (ready_) {
        flushFile();
    }
}

bool LogWriter::incomplete() const noexcept
{
    return incomplete_;
}

void LogWriter::writeEvent(const Event& event, UtcTime time, std::optional<EventKind> source, std::optional<FaultCount> counts)
{
    if (!ready_ && platform_.steadyNow() >= retryAt_) {
        tryOpen();
    }
    Record record{event, role_, {runId_, sequence_ + 1, time}, source, {}, counts};
    auto line = encodeRecord(record);
    if (line.empty()) {
        incomplete_ = true;
        unconfirmed_ = saturatingAdd(unconfirmed_, 1);
        debug_.rejected = saturatingAdd(debug_.rejected, 1);
        return;
    }
    if (!ready_) {
        ++sequence_;
        unconfirmed_ = saturatingAdd(unconfirmed_, 1);
        emitDebug(platform_, record, debug_);
        return;
    }
    if (platform_.currentSize() > kFileLimit - line.size()) {
        const auto flush = platform_.flushWriter();
        if (flush) {
            ++sequence_;
            storageFailed(*flush, &record);
            return;
        }
        unsettled_ = 0;
        const auto rotated = platform_.rotate();
        if (rotated) {
            ++sequence_;
            storageFailed(*rotated, &record);
            return;
        }
        const auto preserved = writeRetainedPrefix();
        record.position.sequence = sequence_ + 1;
        if (preserved) {
            ++sequence_;
            storageFailed(*preserved, &record);
            return;
        }
        if (counts) {
            return;
        }
        line = encodeRecord(record);
    }
    ++sequence_;
    const auto failed = platform_.append(line);
    if (failed) {
        storageFailed(*failed, &record);
        return;
    }
    unsettled_ = saturatingAdd(unsettled_, 1);
    const auto repeated = faults_.repeatsFault(record);
    if (!counts) {
        faults_.observe(record);
    }
    if (!writingCounts_ && (unsettled_ >= kFlushCount || workedDegraded_ || (event.result == Result::Failed && !repeated))) {
        flushFile();
    }
    if (!writingCounts_ && ready_ && workedDegraded_) {
        storageRecovered();
    }
}

IoStatus LogWriter::restore()
{
    FaultBook restored;
    const auto backup = platform_.readSlot(role_, LogSlot::Backup);
    bool validBackup = false;
    if (backup.stamp.status == SlotStatus::Ready && backup.stamp.length <= kFileLimit
        && backup.bytes.size() == backup.stamp.length) {
        const auto rows = parseLines(backup.bytes, role_, false);
        FaultBook prior;
        validBackup = applyFile(prior, rows);
        if (validBackup) {
            restored = std::move(prior);
        }
    }
    const auto current = platform_.readSlot(role_, LogSlot::Current);
    if (current.stamp.status != SlotStatus::Ready || current.stamp.length > kFileLimit
        || current.bytes.size() != current.stamp.length || current.bytes.size() != platform_.currentSize()) {
        return LogFailure{Reason::Identity, std::nullopt};
    }
    if (!current.bytes.empty()) {
        auto rows = parseLines(current.bytes, role_, false);
        if (std::any_of(rows.begin(), rows.end(), invalidCompleteLine)) {
            return LogFailure{Reason::Format, std::nullopt};
        }
        auto prefix = parseRetainedPrefix(rows);
        if (!prefix.valid) {
            const auto missing = validBackup ? incompleteBlock(rows, current.bytes, restored) : std::nullopt;
            if (!missing
                || !verifiedSlot(platform_, role_, LogSlot::Backup, backup.stamp)
                || !verifiedSlot(platform_, role_, LogSlot::Current, current.stamp)) {
                return LogFailure{Reason::Format, std::nullopt};
            }
            if (const auto truncated = platform_.truncateCurrent(0)) {
                return truncated;
            }
            for (std::size_t group = 0; group < restored.incidents().size(); ++group) {
                if ((*missing)[group]) {
                    restored.markCountIncomplete(group);
                    incomplete_ = true;
                }
            }
        } else {
            const auto afterPrefix = std::next(rows.begin(), prefix.consumed);
            if (std::any_of(afterPrefix, rows.end(), retentionRow)) {
                return LogFailure{Reason::Format, std::nullopt};
            }
            // The platform resolves a recorded short write before exposing the slot.
            if (rows.back().trailingFragment || !applyFile(restored, rows, validBackup)) {
                return LogFailure{Reason::Format, std::nullopt};
            }
        }
    }
    faults_ = std::move(restored);
    if (unconfirmed_ != 0) {
        faults_.reportKnownLoss();
    }
    if (platform_.currentSize() == 0 && !faults_.incidents().empty()) {
        return writeRetainedPrefix();
    }
    return std::nullopt;
}

IoStatus LogWriter::writeRetainedPrefix()
{
    if (faults_.incidents().empty()) {
        return std::nullopt;
    }
    std::uint32_t index = 0;
    std::uint32_t count = 0;
    for (const auto& incident : faults_.incidents()) {
        ++index;
        bool first = true;
        for (const auto& original : incident.records) {
            auto row = original;
            row.position = {runId_, ++sequence_, platform_.utcNow()};
            row.retention = Retention{original.position, index, first ? std::optional{incident.repeats} : std::nullopt,
                                      first ? std::optional{incident.omitted} : std::nullopt,
                                      first ? std::optional{incident.pinned} : std::nullopt,
                                      first ? std::optional{incident.countIncomplete} : std::nullopt};
            const auto bytes = encodeRecord(row);
            if (bytes.empty()) {
                return LogFailure{Reason::Format, std::nullopt};
            }
            if (const auto failed = platform_.append(bytes)) {
                return failed;
            }
            ++unsettled_;
            ++count;
            first = false;
        }
    }
    auto tag = eventFor(EventKind::Retained, Result::Ok);
    tag.count = count;
    const Record marker{tag, role_, {runId_, ++sequence_, platform_.utcNow()}, {}, {}, {}};
    const auto bytes = encodeRecord(marker);
    if (bytes.empty()) {
        return LogFailure{Reason::Format, std::nullopt};
    }
    if (const auto failed = platform_.append(bytes)) {
        return failed;
    }
    ++unsettled_;
    if (const auto failed = platform_.flushWriter()) {
        return failed;
    }
    unsettled_ = 0;
    faults_.clearDirty();
    lastFlush_ = platform_.steadyNow();
    return std::nullopt;
}

void LogWriter::flushFile()
{
    flushFaultCounts();
}

void LogWriter::flushFaultCounts()
{
    if (writingCounts_ || !ready_) {
        return;
    }
    writingCounts_ = true;
    for (const auto& incident : faults_.incidents()) {
        if (!incident.dirty || !ready_) {
            continue;
        }
        const auto& origin = anchor(incident).position;
        const auto counts = FaultCount{origin.runId, origin.sequence, incident.repeats, incident.omitted,
                                       incident.countIncomplete};
        writeEvent(eventFor(EventKind::FaultCounts, Result::Ok), platform_.utcNow(), std::nullopt, counts);
    }
    writingCounts_ = false;
    if (ready_) {
        const auto failed = platform_.flushWriter();
        if (failed) {
            storageFailed(*failed, nullptr);
        } else {
            unsettled_ = 0;
            lastFlush_ = platform_.steadyNow();
            faults_.clearDirty();
        }
    }
}

void LogWriter::storageRecovered()
{
    auto event = eventFor(EventKind::Storage, Result::Recovered);
    event.stage = Stage::Storage;
    if (unconfirmed_ != 0) {
        event.count = unconfirmed_;
    }
    workedDegraded_ = false;
    writeEvent(event, platform_.utcNow());
    if (ready_) {
        flushFile();
        if (ready_) {
            unconfirmed_ = 0;
        }
    }
}

void LogWriter::reportStorage(LogFailure failure)
{
    auto event = eventFor(EventKind::Storage, Result::Degraded);
    event.stage = Stage::Storage;
    event.reason = failure.reason;
    event.errorCode = failure.code;
    Record record{event, role_, {runId_, ++sequence_, platform_.utcNow()}, {}, {}, {}};
    emitDebug(platform_, record, debug_);
}

void LogWriter::storageFailed(LogFailure failure, const Record* unwritten)
{
    sourceObserver_.setSource(std::nullopt);
    platform_.suspendWriter();
    ready_ = false;
    workedDegraded_ = true;
    incomplete_ = true;
    retryAt_ = platform_.steadyNow() + kRetryWindow;
    unconfirmed_ = saturatingAdd(unconfirmed_, std::exchange(unsettled_, 0));
    if (unwritten) {
        unconfirmed_ = saturatingAdd(unconfirmed_, 1);
        emitDebug(platform_, *unwritten, debug_);
    }
    reportStorage(failure);
}

} // namespace motedeck::diagnostics::detail
