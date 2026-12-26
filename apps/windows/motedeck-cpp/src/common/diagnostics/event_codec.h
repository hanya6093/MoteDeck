#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "common/diagnostics/event.h"

namespace motedeck::diagnostics::detail {

inline constexpr std::size_t kRecordLimit = 2048;
inline constexpr std::size_t kFileLimit = 524288;
inline constexpr std::size_t kEventCount = static_cast<std::size_t>(EventKind::CorrelationUnavailable) + 1;

struct Origin {
    std::uint64_t runId;
    std::uint64_t sequence;
    UtcTime time;
};

struct Retention {
    Origin origin;
    std::uint32_t groupIndex;
    std::optional<std::uint32_t> repeats;
    std::optional<std::uint32_t> omitted;
    std::optional<bool> pinned;
    std::optional<bool> countIncomplete;
};

struct FaultCount {
    std::uint64_t anchorRun;
    std::uint64_t anchorSeq;
    std::uint32_t repeats;
    std::uint32_t omitted;
    bool countIncomplete;
};

struct Record {
    Event event;
    ProcessRole role;
    Origin position;
    std::optional<EventKind> source;
    std::optional<Retention> retention;
    std::optional<FaultCount> faultCount;
};

struct RequestDirection {
    ProcessRole initiator;
    ProcessRole recipient;
};

std::optional<RequestDirection> requestDirection(ChannelTag channel) noexcept;
bool validateSubmission(ProcessRole role, const Event& event) noexcept;
bool isDetail(EventKind kind) noexcept;
bool isRecovery(EventKind kind) noexcept;
bool canUseReserve(const Event& event) noexcept;
std::size_t counterIndex(EventKind kind) noexcept;
std::string encodeRecord(const Record& record);
std::optional<Record> decodeRecord(std::string_view line, ProcessRole expectedRole);

} // namespace motedeck::diagnostics::detail
