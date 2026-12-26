#pragma once

#include "pipe_fixtures.h"
#include "platform/windows/ipc/windows_ipc.h"

namespace motedeck::ipc::test {

std::optional<std::wstring> randomTestPipeNamespace();
TransportPair makeWindowsTestPair(const std::wstring& name, Channel channel);
std::optional<WindowsIpc> makeWindowsIntegrationEndpoint(const std::wstring& name, ProcessRole role,
                                                         Channel channel, EndpointSide side);

} // namespace motedeck::ipc::test
