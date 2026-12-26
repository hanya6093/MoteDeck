#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>

#include "core/process_role.h"

namespace motedeck::diagnostics {

inline constexpr std::array kProcessRoles{
    ProcessRole::Widget, ProcessRole::Service, ProcessRole::Receiver, ProcessRole::Watchdog
};

using UtcTime = std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>;

enum class EventKind : std::uint8_t {
    Invalid,
    ProcessStart, ProcessReady, ProcessStop, ProcessExit, ProcessCleanup,
    ConfigLoad, ConfigCommit, ConfigVerify, ConfigRollback,
    Translation, CommonStyle, LightStyle, DarkStyle,
    IpcConnect, IpcDisconnect, IpcReject, IpcRequest, IpcReply, IpcHandoff,
    DeviceSelect, DeviceConnect, DeviceSwitch, DeviceDisconnect, DeviceReconnect,
    InputReceive, InputMap, InputDispatch, InputCancel, InputRelease,
    Fault, Retry, Resume, Halt,
    Storage, Export, Suppressed, Dropped, Rejected,
    QtDebug, QtInfo, QtWarning, QtCritical, QtFatal,
    Frames, Mappings, Heartbeats, Retained, FaultCounts, CorrelationUnavailable,
};

enum class Result : std::uint8_t {
    Begin, Ok, Cancelled, Stopped, Recovered, Skipped, Rejected, Degraded, Retry, Failed,
};

enum class Reason : std::uint8_t {
    Invalid, Unsupported, Identity, Stale, Timeout, Busy, Capacity, Unavailable,
    Access, Io, Format, Cancelled, Interrupted, Unconfirmed, Unknown,
};

enum class Stage : std::uint8_t {
    Startup, Config, Resources, Ipc, Device, Input, Cleanup, Shutdown, Storage,
};

enum class ChannelTag : std::uint8_t {
    Settings, Management, ServiceHealth, ReceiverControl, ReceiverHealth,
};

enum class Certainty : std::uint8_t { Confirmed, Suspected };

using TraceId = std::array<std::uint8_t, 16>;

struct RequestRef {
    ChannelTag channel;
    ProcessRole initiator;
    std::uint64_t requestId;
    std::uint64_t span;
    TraceId traceId{};
};

struct FaultFacts {
    ProcessRole subject;
    Stage stage;
    Certainty certainty;
    std::optional<std::uint32_t> exitCode;
    std::optional<std::uint64_t> uptimeMs;
    std::optional<UtcTime> lastHeartbeat;
    std::optional<std::uint32_t> retryDelayMs;
    std::optional<std::uint32_t> attempt;
};

struct Event {
    EventKind kind = EventKind::Invalid;
    Result result = Result::Ok;
    std::optional<Reason> reason;
    std::optional<std::uint32_t> errorCode;
    std::optional<RequestRef> request;
    std::optional<RequestRef> parentRequest;
    std::optional<FaultFacts> fault;
    std::optional<Stage> stage;
    std::optional<std::uint32_t> count;
};

} // namespace motedeck::diagnostics
