#pragma once

#include <array>
#include <map>
#include <tuple>

#include "common/diagnostics/event_codec.h"
#include "common/diagnostics/fault_book.h"
#include "common/diagnostics/log_platform.h"

namespace motedeck::diagnostics::detail {

enum class CounterKind { Dropped, Rejected };
using EventCounts = std::array<std::uint32_t, kEventCount>;

struct DebugOutputCounts {
    std::uint32_t attempts = 0;
    std::uint32_t rejected = 0;
};

std::uint32_t saturatingAdd(std::uint32_t value, std::uint32_t delta) noexcept;
void emitDebug(LogPlatform& platform, const Record& record, DebugOutputCounts& counts);

class WriterSourceObserver {
public:
    virtual ~WriterSourceObserver() = default;
    virtual void setSource(std::optional<SourceKey> source) = 0;
};

class LogWriter {
public:
    LogWriter(ProcessRole role, std::uint64_t runId, LogPlatform& platform, WriterSourceObserver& sourceObserver);

    void open();
    void accept(const Event& event, UtcTime time);
    void addCounters(CounterKind kind, const EventCounts& counts);
    void advance();
    void flush();
    bool incomplete() const noexcept;

private:
    using Position = std::chrono::steady_clock::time_point;
    using RateKey = std::tuple<EventKind, Result, std::optional<Reason>, std::optional<ProcessRole>,
                               std::optional<Stage>, std::optional<Certainty>>;

    struct RateBucket {
        std::uint32_t emitted = 0;
        std::uint32_t suppressed = 0;
    };

    void writeEvent(const Event& event, UtcTime time, std::optional<EventKind> source = std::nullopt,
                    std::optional<FaultCount> counts = std::nullopt);
    void flushSummaries();
    void reportStorage(LogFailure failure);
    void storageRecovered();
    void storageFailed(LogFailure failure, const Record* unwritten);
    void flushFile();
    void flushFaultCounts();
    void tryOpen();
    bool sample(const Event& event, bool repeatedFault);
    IoStatus restore();
    IoStatus writeRetainedPrefix();

    ProcessRole role_;
    std::uint64_t runId_;
    LogPlatform& platform_;
    WriterSourceObserver& sourceObserver_;
    std::uint64_t sequence_ = 0;
    Position windowStart_;
    Position lastFlush_;
    Position retryAt_;
    bool ready_ = false;
    bool workedDegraded_ = false;
    bool incomplete_ = false;
    bool writingCounts_ = false;
    std::uint32_t unconfirmed_ = 0;
    std::uint32_t unsettled_ = 0;
    DebugOutputCounts debug_;
    EventCounts details_{};
    std::map<RateKey, RateBucket> samples_;
    FaultBook faults_;
};

} // namespace motedeck::diagnostics::detail
