#include "windows_pipe_factory.h"
#include "windows_resource_observation.h"

#define MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION
#include "platform/windows/ipc/windows_pipe_impl.h"
#undef MOTEDECK_IPC_TEST_RESOURCE_OBSERVATION

namespace motedeck::ipc::test {

std::optional<std::wstring> randomTestPipeNamespace()
{
    windows_detail::SystemIds ids;
    const auto suffix = ids.next();
    if (!suffix || !*suffix) { return {}; }
    return L"\\\\.\\pipe\\MoteDeck.Cpp.Tests." + std::to_wstring(*suffix) + L".";
}

TransportPair makeWindowsTestPair(const std::wstring& name, Channel channel)
{
    const auto executable = windows_detail::executablePath();
    if (executable.empty()) { return {}; }
    const std::array<std::wstring, 4> images{executable, executable, executable, executable};
    auto a = windows_detail::makePipe({channel, EndpointSide::Creator, name, images});
    auto b = windows_detail::makePipe({channel, EndpointSide::Connector, name, images});
    if (!a || !b) { return {}; }
    return {std::move(a->transport), std::move(b->transport), std::move(a->clock), std::move(a->ids)};
}

std::optional<WindowsIpc> makeWindowsIntegrationEndpoint(const std::wstring& name, ProcessRole role,
                                                         Channel channel, EndpointSide side)
{
    if (!validEndpoint(channel, role, side)) { return {}; }
    const auto path = windows_detail::executablePath();
    const auto split = path.find_last_of(L"\\/");
    if (split == std::wstring::npos) { return {}; }
    const auto directory = path.substr(0, split + 1);
    return windows_detail::makePipe({channel, side, name, {
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Widget)),
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Service)),
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Receiver)),
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Watchdog)),
    }});
}

} // namespace motedeck::ipc::test
