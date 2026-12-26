#include "platform/windows/process/entry_signal.h"

namespace motedeck::windows {

EntrySignal::EntrySignal() noexcept : event_(::CreateEventW(nullptr, FALSE, FALSE, nullptr)) {}

bool EntrySignal::valid() const noexcept
{
    return static_cast<bool>(event_);
}

void EntrySignal::notify() noexcept
{
    ::SetEvent(event_.get());
}

void EntrySignal::wait() noexcept
{
    ::WaitForSingleObject(event_.get(), 100);
}

bool entryThreadFinished(std::thread& thread) noexcept
{
    return ::WaitForSingleObject(thread.native_handle(), 0) == WAIT_OBJECT_0;
}

} // namespace motedeck::windows
