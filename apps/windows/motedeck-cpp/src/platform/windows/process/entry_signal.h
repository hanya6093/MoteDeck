#pragma once

#include <thread>

#include "platform/windows/diagnostics/windows_files.h"

namespace motedeck::windows {

class EntrySignal {
public:
    EntrySignal() noexcept;

    bool valid() const noexcept;
    void notify() noexcept;
    void wait() noexcept;

private:
    diagnostics_detail::Handle event_;
};

bool entryThreadFinished(std::thread& thread) noexcept;

} // namespace motedeck::windows
