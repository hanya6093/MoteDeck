#pragma once

#include "common/diagnostics/event_codec.h"
#include "common/diagnostics/log_snapshot.h"

namespace motedeck::diagnostics::detail {

inline constexpr std::size_t kIncidentLimit = 3;
inline constexpr std::size_t kIncidentRecordLimit = 32;

struct Incident {
    std::vector<Record> records;
    std::uint32_t repeats = 0;
    std::uint32_t omitted = 0;
    bool pinned = false;
    bool countIncomplete = false;
    bool dirty = false;
};

class FaultBook {
public:
    void observe(const Record& record);
    bool repeatsFault(const Record& record) const noexcept;
    bool mayEvict(const Record& record) const noexcept;
    bool applyCounts(const Record& record) noexcept;
    bool preservesKnownPins(const std::vector<Incident>& replacement) const noexcept;
    void markCountIncomplete(std::size_t group) noexcept;
    void reportKnownLoss() noexcept;
    void clearDirty() noexcept;
    void replace(std::vector<Incident> incidents);
    const std::vector<Incident>& incidents() const noexcept;
    std::vector<FaultGroup> view() const;

private:
    Incident* active(const Record& record) noexcept;
    const Incident* active(const Record& record) const noexcept;
    void addIncident(Incident incident);
    void unpin(ProcessRole subject) noexcept;

    std::vector<Incident> incidents_;
    std::optional<Record> preceding_;
};

struct LogLine {
    std::optional<Record> record;
    std::size_t discarded = 0;
    bool trailingFragment = false;

    explicit operator bool() const noexcept { return record.has_value(); }
    const Record* operator->() const noexcept { return &*record; }
    const Record& operator*() const noexcept { return *record; }
};

struct RetainedPrefix {
    std::size_t consumed = 0;
    bool valid = true;
    std::vector<Incident> incidents;
};

RetainedPrefix parseRetainedPrefix(const std::vector<LogLine>& rows);
std::vector<LogLine> parseLines(std::string_view data, ProcessRole role, bool truncated);
Observation observation(const Record& record);
const Record& anchor(const Incident& incident) noexcept;

} // namespace motedeck::diagnostics::detail
