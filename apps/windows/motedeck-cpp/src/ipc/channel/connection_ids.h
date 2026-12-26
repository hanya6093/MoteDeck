#pragma once

#include "ipc/transport/local_transport.h"

#include <initializer_list>

namespace motedeck::ipc {

std::uint64_t claimIpcId(IpcIdSource& source, bool requestStart, std::initializer_list<std::uint64_t> exclude);
void releaseIpcId(std::uint64_t available) noexcept;

class TraceReservation final {
public:
    TraceReservation() = default;
    ~TraceReservation();
    TraceReservation(const TraceReservation&) = delete;
    TraceReservation& operator=(const TraceReservation&) = delete;
    TraceReservation(TraceReservation&& other) noexcept;
    TraceReservation& operator=(TraceReservation&& other) noexcept;

    static TraceReservation claim(IpcIdSource& source) noexcept;
    const TraceId& value() const noexcept { return trace_; }

private:
    TraceReservation(TraceId trace, std::size_t slot) noexcept : trace_(trace), slot_(slot) {}
    void release() noexcept;
    static constexpr std::size_t capacity = 85;
    TraceId trace_{};
    std::size_t slot_{capacity};
};

} // namespace motedeck::ipc
