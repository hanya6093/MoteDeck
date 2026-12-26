#include "ipc/protocol/channel.h"

namespace motedeck::ipc {

std::optional<ChannelEndpoints> channelEndpoints(Channel channel) noexcept
{
    switch (channel) {
    case Channel::Settings:
        return ChannelEndpoints{ProcessRole::Service, ProcessRole::Widget};
    case Channel::Management:
        return ChannelEndpoints{ProcessRole::Watchdog, ProcessRole::Widget};
    case Channel::ServiceHealth:
        return ChannelEndpoints{ProcessRole::Watchdog, ProcessRole::Service};
    case Channel::ReceiverHealth:
        return ChannelEndpoints{ProcessRole::Watchdog, ProcessRole::Receiver};
    case Channel::ReceiverControl:
        return ChannelEndpoints{ProcessRole::Service, ProcessRole::Receiver};
    }

    return std::nullopt;
}

} // namespace motedeck::ipc
