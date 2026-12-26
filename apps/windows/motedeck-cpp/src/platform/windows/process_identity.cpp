#include "platform/windows/process_identity.h"

#include <Windows.h>

namespace motedeck::windows {

std::uint32_t currentProcessId() noexcept
{
    return ::GetCurrentProcessId();
}

} // namespace motedeck::windows
