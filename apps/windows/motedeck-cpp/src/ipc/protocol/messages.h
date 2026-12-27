#pragma once

#include "core/input_snapshot.h"
#include "ipc/protocol/channel.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <variant>

namespace motedeck::ipc {

enum class EndpointSide { Creator, Connector };
enum class MessageType : std::uint16_t {
    Offer = 0x0001, Accept = 0x0002, Ready = 0x0003, Confirm = 0x0004,
    GetStatus = 0x0101, Status = 0x0102,
    QueryService = 0x0201, ServiceState = 0x0202,
    RegisterReceiver = 0x0301, Registered = 0x0302, ServiceProgress = 0x0303,
    UnregisterReceiver = 0x0304, Unregistered = 0x0305,
    ReceiverProgress = 0x0401,
    BindStream = 0x0501, Bound = 0x0502, Snapshot = 0x0503,
    StopStream = 0x0504, Stopped = 0x0505,
};

inline constexpr std::uint16_t kWireVersion = 2;
inline constexpr std::size_t kHeaderSize = 40;
using TraceId = std::array<std::uint8_t, 16>;
inline constexpr std::size_t kTraceSize = std::tuple_size<TraceId>::value;
inline constexpr std::size_t kMaxPayloadSize = 1024;
inline constexpr std::size_t kMaxFrameSize = kHeaderSize + kMaxPayloadSize;

struct Header {
    std::uint16_t version{kWireVersion};
    MessageType type{};
    std::uint32_t payloadSize{};
    std::uint64_t requestId{};
    std::uint64_t sessionId{};
    std::uint64_t sequence{};
    std::uint64_t connectionId{};
    std::optional<TraceId> traceId;
};

struct ProcessInstance {
    std::uint32_t pid{};
    std::uint64_t createdAt{};
    bool valid() const noexcept { return pid != 0 && createdAt != 0; }
};

inline bool operator==(ProcessInstance left, ProcessInstance right) noexcept
{
    return left.pid == right.pid && left.createdAt == right.createdAt;
}

inline bool operator!=(ProcessInstance left, ProcessInstance right) noexcept
{
    return !(left == right);
}

using EntityKey = std::array<char, 64>;

enum class WorkPhase : std::uint8_t { Startup = 1, Idle = 2, Running = 3, Waiting = 4, Cleanup = 5 };
struct WorkProgress {
    std::uint64_t completedProbe{};
    CaptureTicks oldestPendingAt{};
    CaptureTicks deadline{};
    WorkPhase phase{};
};
struct Progress {
    ProcessInstance instance;
    WorkPhase phase{};
    ReceiverSessionId receiverSessionId{};
    CaptureTicks sentAt{};
    std::array<WorkProgress, 5> slots{};
};

struct Offer { Channel channel; };
struct Accept { Channel channel; };
struct Ready { Channel channel; std::uint64_t readyId; };
struct Confirm { Channel channel; std::uint64_t readyId; };
struct GetStatus {};
struct Status { bool receiving; };
struct QueryService {};
struct ServiceState { bool servicePresent; };
struct RegisterReceiver { ReceiverSessionId receiverSessionId; ProcessInstance receiver; };
struct Registered { ReceiverSessionId receiverSessionId; bool accepted; };
struct UnregisterReceiver { ReceiverSessionId receiverSessionId; };
struct Unregistered { ReceiverSessionId receiverSessionId; bool accepted; };
struct ServiceProgress { Progress progress; };
struct ReceiverProgress { Progress progress; };
struct BindStream { EntityKey entity; ReceiverSessionId receiverSessionId; };
struct Bound { ReceiverSessionId receiverSessionId; bool accepted; };
struct StopStream { ReceiverSessionId receiverSessionId; };
struct Stopped { ReceiverSessionId receiverSessionId; bool clean; };

using Message = std::variant<Offer, Accept, Ready, Confirm, GetStatus, Status, QueryService,
                             ServiceState, RegisterReceiver, Registered, ServiceProgress,
                             UnregisterReceiver, Unregistered, ReceiverProgress, BindStream,
                             Bound, UsageSnapshot, StopStream, Stopped>;

enum class MessageKind { Handshake, Request, Reply, Event };
struct MessageRule {
    MessageType type;
    std::optional<Channel> channel;
    EndpointSide sender;
    MessageKind kind;
    std::size_t maximumPayload;
    MessageType reply{};

    bool hasTrace() const noexcept { return kind == MessageKind::Request || kind == MessageKind::Reply; }
    std::size_t headerSize() const noexcept { return kHeaderSize + (hasTrace() ? kTraceSize : 0); }
};

std::string_view channelName(Channel channel) noexcept;
bool validEndpoint(Channel channel, ProcessRole role, EndpointSide side) noexcept;
const MessageRule* messageRule(MessageType type) noexcept;
bool permitsMessage(const MessageRule& rule, Channel channel, EndpointSide sender) noexcept;
MessageType messageType(const Message& message) noexcept;
bool validEntity(const EntityKey& entity) noexcept;

} // namespace motedeck::ipc
