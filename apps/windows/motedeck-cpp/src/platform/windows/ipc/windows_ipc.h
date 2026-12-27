#pragma once

#include "ipc/transport/local_transport.h"

namespace motedeck::ipc {

struct WindowsIpc {
    std::unique_ptr<LocalTransport> transport;
    std::shared_ptr<const IpcClock> clock;
    std::shared_ptr<IpcIdSource> ids;
};

std::optional<WindowsIpc> makeWindowsIpc(ProcessRole role, Channel channel, EndpointSide side);

} // namespace motedeck::ipc
