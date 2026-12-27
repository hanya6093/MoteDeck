#pragma once

#include <thread>

namespace motedeck::ui {

enum class ThreadState { Running, Finished, Unknown };
ThreadState appearanceThreadState(std::thread& thread) noexcept;

} // namespace motedeck::ui
