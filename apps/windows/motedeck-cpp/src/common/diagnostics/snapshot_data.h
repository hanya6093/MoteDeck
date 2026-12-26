#pragma once

#include "common/diagnostics/fault_book.h"

namespace motedeck::diagnostics::detail {

enum class MemberStatus { Included, Missing, Unreadable, Filtered };

struct SnapshotFile {
    ProcessRole role;
    LogSlot slot;
    MemberStatus status = MemberStatus::Missing;
    bool changed = false;
    bool truncated = false;
    std::size_t discarded = 0;
    std::string contents;
    std::vector<Record> records;
    std::vector<Incident> retained;
};

struct Snapshot {
    bool cancelled = false;
    bool incomplete = false;
    bool stable = false;
    unsigned attempts = 0;
    std::array<std::optional<RefreshStatus>, kProcessRoles.size()> refresh;
    std::vector<SnapshotFile> files;

    bool hasRecords() const noexcept;
};

struct RefreshObservation {
    std::optional<WriterIdentity> expected;
    RefreshStatus status = RefreshStatus::Unknown;
    bool knownOnline = false;
};

class SnapshotProbe {
public:
    SnapshotProbe();
    ~SnapshotProbe();
    SnapshotProbe(const SnapshotProbe&) = delete;
    SnapshotProbe& operator=(const SnapshotProbe&) = delete;

    RefreshObservation observe(const std::shared_ptr<SnapshotSource>& source,
                               const std::shared_ptr<FlushCoordinator>& coordinator,
                               ProcessRole role, std::chrono::steady_clock::time_point deadline,
                               const CancelFlag& stop, const RefreshObservation* previous = nullptr);

private:
    struct State;
    std::unique_ptr<State> state_;
};

bool cancelled(const CancelFlag& flag) noexcept;
Snapshot collectSnapshot(LogPlatform& platform, const std::shared_ptr<FlushCoordinator>& coordinator,
                         SnapshotProbe* probe, RoleSet roles, const CancelFlag& stop);
void addCorrelations(const Snapshot& snapshot, FaultReport& report);
ExportResult writeArchive(ArchiveTarget& target, const Snapshot& snapshot, const CancelFlag& stop);

} // namespace motedeck::diagnostics::detail
