#include "ipc/protocol/messages.h"

#include <algorithm>

namespace motedeck::ipc {
namespace {

constexpr MessageRule rules[]{
    {MessageType::Offer, {}, EndpointSide::Creator, MessageKind::Handshake, 96},
    {MessageType::Accept, {}, EndpointSide::Connector, MessageKind::Handshake, 96},
    {MessageType::Ready, {}, EndpointSide::Creator, MessageKind::Handshake, 128},
    {MessageType::Confirm, {}, EndpointSide::Connector, MessageKind::Handshake, 128},
    {MessageType::GetStatus, Channel::Settings, EndpointSide::Connector, MessageKind::Request, 2, MessageType::Status},
    {MessageType::Status, Channel::Settings, EndpointSide::Creator, MessageKind::Reply, 19},
    {MessageType::QueryService, Channel::Management, EndpointSide::Connector, MessageKind::Request, 2, MessageType::ServiceState},
    {MessageType::ServiceState, Channel::Management, EndpointSide::Creator, MessageKind::Reply, 24},
    {MessageType::RegisterReceiver, Channel::ServiceHealth, EndpointSide::Connector, MessageKind::Request, 100, MessageType::Registered},
    {MessageType::Registered, Channel::ServiceHealth, EndpointSide::Creator, MessageKind::Reply, 64},
    {MessageType::ServiceProgress, Channel::ServiceHealth, EndpointSide::Connector, MessageKind::Event, 192},
    {MessageType::UnregisterReceiver, Channel::ServiceHealth, EndpointSide::Connector, MessageKind::Request, 44, MessageType::Unregistered},
    {MessageType::Unregistered, Channel::ServiceHealth, EndpointSide::Creator, MessageKind::Reply, 64},
    {MessageType::ReceiverProgress, Channel::ReceiverHealth, EndpointSide::Connector, MessageKind::Event, 192},
    {MessageType::BindStream, Channel::ReceiverControl, EndpointSide::Creator, MessageKind::Request, 150, MessageType::Bound},
    {MessageType::Bound, Channel::ReceiverControl, EndpointSide::Connector, MessageKind::Reply, 64},
    {MessageType::Snapshot, Channel::ReceiverControl, EndpointSide::Connector, MessageKind::Event, 20 + 12 * kRemoteConsumerUsages.size()},
    {MessageType::StopStream, Channel::ReceiverControl, EndpointSide::Creator, MessageKind::Request, 44, MessageType::Stopped},
    {MessageType::Stopped, Channel::ReceiverControl, EndpointSide::Connector, MessageKind::Reply, 64},
};

template<typename T> struct Type;
#define MOTEDECK_WIRE_TYPE(Name) template<> struct Type<Name> { static constexpr auto value = MessageType::Name; }
MOTEDECK_WIRE_TYPE(Offer);
MOTEDECK_WIRE_TYPE(Accept);
MOTEDECK_WIRE_TYPE(Ready);
MOTEDECK_WIRE_TYPE(Confirm);
MOTEDECK_WIRE_TYPE(GetStatus);
MOTEDECK_WIRE_TYPE(Status);
MOTEDECK_WIRE_TYPE(QueryService);
MOTEDECK_WIRE_TYPE(ServiceState);
MOTEDECK_WIRE_TYPE(RegisterReceiver);
MOTEDECK_WIRE_TYPE(Registered);
MOTEDECK_WIRE_TYPE(ServiceProgress);
MOTEDECK_WIRE_TYPE(UnregisterReceiver);
MOTEDECK_WIRE_TYPE(Unregistered);
MOTEDECK_WIRE_TYPE(ReceiverProgress);
MOTEDECK_WIRE_TYPE(BindStream);
MOTEDECK_WIRE_TYPE(Bound);
MOTEDECK_WIRE_TYPE(StopStream);
MOTEDECK_WIRE_TYPE(Stopped);
#undef MOTEDECK_WIRE_TYPE
template<> struct Type<UsageSnapshot> { static constexpr auto value = MessageType::Snapshot; };

struct MessageTypeVisitor {
    template<typename T>
    MessageType operator()(const T&) const noexcept { return Type<T>::value; }
};

bool lowerHex(char digit) noexcept
{
    return (digit >= '0' && digit <= '9') || (digit >= 'a' && digit <= 'f');
}

} // namespace

std::string_view channelName(Channel channel) noexcept
{
    switch (channel) {
    case Channel::Settings: return "Settings";
    case Channel::Management: return "Management";
    case Channel::ServiceHealth: return "ServiceHealth";
    case Channel::ReceiverHealth: return "ReceiverHealth";
    case Channel::ReceiverControl: return "ReceiverControl";
    }
    return {};
}

bool validEndpoint(Channel channel, ProcessRole role, EndpointSide side) noexcept
{
    const auto endpoints = channelEndpoints(channel);
    return endpoints && ((side == EndpointSide::Creator && endpoints->creator == role)
                      || (side == EndpointSide::Connector && endpoints->connector == role));
}

const MessageRule* messageRule(MessageType type) noexcept
{
    for (const auto& rule : rules) {
        if (rule.type == type) {
            return &rule;
        }
    }
    return nullptr;
}

bool permitsMessage(const MessageRule& rule, Channel channel, EndpointSide sender) noexcept
{
    return channelEndpoints(channel) && rule.sender == sender && (!rule.channel || *rule.channel == channel);
}

MessageType messageType(const Message& message) noexcept
{
    return std::visit(MessageTypeVisitor{}, message);
}

bool validEntity(const EntityKey& entity) noexcept
{
    return std::all_of(entity.begin(), entity.end(), lowerHex);
}

} // namespace motedeck::ipc
