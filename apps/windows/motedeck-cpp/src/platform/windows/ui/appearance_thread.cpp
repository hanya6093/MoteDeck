#include "platform/windows/ui/appearance_thread.h"

#include <windows.h>

namespace motedeck::ui {

ThreadState appearanceThreadState(std::thread& thread) noexcept
{
    switch (::WaitForSingleObject(thread.native_handle(), 0)) {
    case WAIT_OBJECT_0:
        return ThreadState::Finished;
    case WAIT_TIMEOUT:
        return ThreadState::Running;
    default:
        return ThreadState::Unknown;
    }
}

} // namespace motedeck::ui
