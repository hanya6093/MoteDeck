#include "device/discovery/worker.h"

#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace motedeck::device {
namespace {

class SteadyClock final : public Clock {
public:
    MonotonicTime now() const noexcept override
    {
        return std::chrono::steady_clock::now();
    }
};

class ThreadWorker final : public Worker {
public:
    ~ThreadWorker() override
    {
        requestStop();
        join();
    }

    bool start(Task task) override
    {
        std::unique_lock lock(m_mutex);
        if (!m_thread.joinable()) {
            lock.unlock();
            m_thread = std::thread(&ThreadWorker::run, this);
            lock.lock();
        }
        m_task.swap(task);
        lock.unlock();
        m_changed.notify_one();
        return true;
    }

    void requestStop() noexcept override
    {
        {
            std::lock_guard lock(m_mutex);
            m_stopping = true;
        }
        m_changed.notify_one();
    }

    void join() noexcept override
    {
        if (m_thread.joinable()) {
            m_thread.join();
        }
    }

private:
    void run() noexcept
    {
        std::unique_lock lock(m_mutex);
        for (;;) {
            m_changed.wait(lock, [this] { return m_stopping || m_task; });
            if (!m_task) {
                return;
            }
            Task task;
            task.swap(m_task);
            lock.unlock();
            task();
            task = {};
            lock.lock();
        }
    }

    std::mutex m_mutex;
    std::condition_variable m_changed;
    Task m_task;
    bool m_stopping = false;
    std::thread m_thread;
};

} // namespace

std::unique_ptr<Clock> makeSteadyClock()
{
    return std::make_unique<SteadyClock>();
}

std::unique_ptr<Worker> makeThreadWorker()
{
    return std::make_unique<ThreadWorker>();
}

} // namespace motedeck::device
