#include "platform/windows/ipc/windows_pipe_impl.h"

namespace motedeck::ipc {

std::optional<WindowsIpc> makeWindowsIpc(ProcessRole role, Channel channel, EndpointSide side)
{
    if (!validEndpoint(channel, role, side)) { return std::nullopt; }
    const auto path = windows_detail::executablePath();
    const auto separator = path.find_last_of(L"\\/");
    if (separator == std::wstring::npos) { return std::nullopt; }
    const auto directory = path.substr(0, separator + 1);
    return windows_detail::makePipe({channel, side, L"\\\\.\\pipe\\MoteDeck.Cpp.v1.", {
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Widget)),
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Service)),
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Receiver)),
        directory + std::wstring(windows_detail::roleImage(ProcessRole::Watchdog)),
    }});
}

} // namespace motedeck::ipc
