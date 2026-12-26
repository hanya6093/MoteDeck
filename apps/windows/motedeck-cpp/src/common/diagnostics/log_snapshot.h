#pragma once

#include <vector>
#include <mutex>

#include "common/diagnostics/flush_coordinator.h"
#include "common/diagnostics/log_export.h"
#include "common/diagnostics/log_platform.h"

namespace motedeck::diagnostics {

namespace detail {
class SnapshotProbe;
}

enum class ReadStatus { Ready, NoLogs, ReadFailed, Cancelled, InvalidSelection };
enum class RefreshStatus { Complete, Offline, Unknown, Unconfirmed, Incomplete };

struct Observation {
    ProcessRole role;
    Event event;
    std::uint64_t runId;
    std::uint64_t sequence;
    UtcTime time;
};

struct FaultGroup {
    ProcessRole reporter;
    std::uint64_t runId;
    ProcessRole subject;
    Stage stage;
    Certainty certainty;
    bool missingCause;
    bool stopped;
    bool recovered;
    bool pinned;
    bool countIncomplete;
    std::uint32_t repeats;
    std::uint32_t omitted;
    std::vector<Observation> facts;
};

struct RequestSegment {
    ProcessRole role;
    std::uint64_t runId;
    std::uint64_t span;
    std::vector<Observation> records;
};

struct RequestGroup {
    ChannelTag channel;
    ProcessRole initiator;
    std::uint64_t requestId;
    bool confirmed;
    std::vector<RequestSegment> segments;
};

struct RequestHandoff {
    Observation record;
    bool confirmed;
};

struct FaultReport {
    ReadStatus status;
    bool incomplete = false;
    std::array<std::optional<RefreshStatus>, kProcessRoles.size()> refresh;
    std::vector<FaultGroup> groups;
    std::vector<RequestGroup> requests;
    std::vector<RequestHandoff> handoffs;
};

class LogReader {
public:
    explicit LogReader(std::unique_ptr<LogPlatform> platform,
                       std::shared_ptr<FlushCoordinator> coordinator = {});
    ~LogReader();

    LogLocation location();
    FaultReport faultReport(RoleSet roles, CancelFlag cancelled = {});
    ExportResult exportZip(const ExportRequest& request);

private:
    std::mutex calls_;
    std::unique_ptr<LogPlatform> platform_;
    std::shared_ptr<FlushCoordinator> coordinator_;
    std::unique_ptr<detail::SnapshotProbe> probe_;
};

} // namespace motedeck::diagnostics
