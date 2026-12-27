#pragma once

#include <chrono>
#include <functional>
#include <memory>

namespace motedeck::device {

using MonotonicTime = std::chrono::steady_clock::time_point;
using MonotonicDuration = std::chrono::steady_clock::duration;

class Clock {
public:
    virtual ~Clock() = default;
    virtual MonotonicTime now() const noexcept = 0;
};

class Worker {
public:
    using Task = std::function<void()>;

    virtual ~Worker() = default;

    // Only an accepted task may run. It must run once, off the controller thread.
    virtual bool start(Task task) = 0;
    virtual void requestStop() noexcept = 0;
    virtual void join() noexcept = 0;
};

std::unique_ptr<Clock> makeSteadyClock();
std::unique_ptr<Worker> makeThreadWorker();

} // namespace motedeck::device
