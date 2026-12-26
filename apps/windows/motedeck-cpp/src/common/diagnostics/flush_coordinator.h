#pragma once

#include "common/diagnostics/process_log.h"
#include "common/diagnostics/log_platform.h"

namespace motedeck::diagnostics {

struct WriterIdentity {
    ProcessRole role;
    std::uint64_t runId;
    std::optional<SourceKey> source;
};

inline bool operator==(const WriterIdentity& first, const WriterIdentity& second) noexcept
{
    return first.role == second.role && first.runId == second.runId && first.source == second.source;
}

struct FlushTicket {
    WriterIdentity writer;
    std::uint64_t generation;
};

inline bool operator==(const FlushTicket& first, const FlushTicket& second) noexcept
{
    return first.writer == second.writer && first.generation == second.generation;
}

struct FlushReceipt {
    FlushTicket ticket;
    FlushResult status;
};

struct FlushAttempt {
    FlushResult status;
    std::optional<FlushTicket> issued;
    std::optional<FlushReceipt> receipt;
};

struct SnapshotFlushContext {
    using Clock = std::chrono::steady_clock;

    static constexpr std::uint8_t Abandoned = 1;
    static constexpr std::uint8_t Issued = 2;

    Clock::time_point deadline;
    CancelFlag stop;
    std::shared_ptr<std::atomic<std::uint8_t>> lifetime;

    void abandon() const noexcept
    {
        if (lifetime) {
            lifetime->fetch_or(Abandoned, std::memory_order_acq_rel);
        }
    }

    bool expired() const noexcept
    {
        return !lifetime || (lifetime->load(std::memory_order_acquire) & Abandoned) != 0
            || (stop && stop->load(std::memory_order_acquire)) || Clock::now() >= deadline;
    }

    bool reservePublication() const noexcept
    {
        if (expired()) {
            abandon();
            return false;
        }
        std::uint8_t available = 0;
        return lifetime->compare_exchange_strong(available, Issued, std::memory_order_acq_rel);
    }
};

class FlushCoordinator {
public:
    virtual ~FlushCoordinator() = default;
    virtual std::optional<WriterIdentity> currentWriter(ProcessRole role) = 0;
    virtual FlushAttempt flushForSnapshot(const WriterIdentity& expectedWriter,
                                          const SnapshotFlushContext& context) = 0;
};

class LocalFlushCoordinator final : public FlushCoordinator {
public:
    explicit LocalFlushCoordinator(const ProcessLog& writer) noexcept;

    std::optional<WriterIdentity> currentWriter(ProcessRole role) override;
    FlushAttempt flushForSnapshot(const WriterIdentity& expectedWriter,
                                  const SnapshotFlushContext& context) override;

private:
    std::weak_ptr<ProcessLog::State> writer_;
};

} // namespace motedeck::diagnostics
