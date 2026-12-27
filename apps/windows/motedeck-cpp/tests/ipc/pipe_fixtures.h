#pragma once

#include "ipc/channel/channel_session.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace motedeck::ipc::test {

struct PairDefinition {
    Channel channel;
    ProcessRole creator;
    ProcessRole connector;
};

inline constexpr PairDefinition pairs[]{
    {Channel::Settings, ProcessRole::Service, ProcessRole::Widget},
    {Channel::Management, ProcessRole::Watchdog, ProcessRole::Widget},
    {Channel::ServiceHealth, ProcessRole::Watchdog, ProcessRole::Service},
    {Channel::ReceiverHealth, ProcessRole::Watchdog, ProcessRole::Receiver},
    {Channel::ReceiverControl, ProcessRole::Service, ProcessRole::Receiver},
};

struct TransportPair {
    std::unique_ptr<LocalTransport> creator, connector;
    std::shared_ptr<const IpcClock> clock;
    std::shared_ptr<IpcIdSource> ids;
    std::shared_ptr<IpcIdSource> connectorIds;
};

using PairFactory = std::function<TransportPair(Channel)>;

enum class ActiveChannels { FirstHealthConnection, ReconnectedHealth };
using ActiveChannelsObserver = std::function<void(ActiveChannels)>;
struct RetainedQueryConnection {
    std::shared_ptr<const QueryConnection> view;
    ConnectionGeneration generation{};
};
using RetainedQueryConnections = std::array<RetainedQueryConnection, 4>;

void runFiveChannels(const PairFactory& factory, bool exerciseRestart,
                     std::vector<std::shared_ptr<const BindingView>>* retainedPermits = nullptr,
                     const std::function<void()>& afterDrain = {},
                     const ActiveChannelsObserver& whileActive = {},
                     RetainedQueryConnections* retainedQueries = nullptr);
} // namespace motedeck::ipc::test
