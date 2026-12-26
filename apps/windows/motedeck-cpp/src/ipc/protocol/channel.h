#pragma once

#include <optional>

#include "core/process_role.h"

namespace motedeck::ipc {

enum class Channel {
    Settings,
    Management,
    ServiceHealth,
    ReceiverHealth,
    ReceiverControl,
};

struct ChannelEndpoints {
    ProcessRole creator;
    ProcessRole connector;
};

std::optional<ChannelEndpoints> channelEndpoints(Channel channel) noexcept;

} // namespace motedeck::ipc
