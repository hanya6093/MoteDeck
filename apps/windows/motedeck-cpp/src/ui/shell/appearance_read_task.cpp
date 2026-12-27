#include "ui/shell/appearance_read_task.h"

#include <chrono>
#include <utility>

#include "platform/windows/ui/appearance_thread.h"

namespace motedeck::ui {
namespace {

AppearanceRead readAppearance(std::unique_ptr<AppearanceSource> source)
{
    return source->read();
}

class AsyncReadLauncher final : public ReadLauncher {
public:
    std::future<AppearanceRead> launch(std::unique_ptr<AppearanceSource> source) override
    {
        return std::async(std::launch::async, readAppearance, std::move(source));
    }
};

std::thread startReceiver(AppearanceThreadEntry run, void* payload)
{
    return std::thread(run, payload);
}

AppearanceRead receiveResult(ReadLauncher& launcher, std::unique_ptr<AppearanceSource> source,
    AppearanceTaskObserver* observer) noexcept
{
    std::future<AppearanceRead> result;
    try {
        result = launcher.launch(std::move(source));
        if (!result.valid() || result.wait_for(std::chrono::seconds::zero()) == std::future_status::deferred) {
            return {AppearanceStatus::StartFailed, {}};
        }
    } catch (...) {
        return {AppearanceStatus::StartFailed, {}};
    }

    if (observer) {
        observer->takingResult();
    }
    try {
        return result.get();
    } catch (...) {
        return {AppearanceStatus::Io, {}};
    }
}

} // namespace

struct AppearanceReadTask::Work {
    std::unique_ptr<ReadLauncher> launcher;
    std::unique_ptr<AppearanceSource> source;
    AppearanceTaskObserver* observer;
    AppearanceRead result;
};

std::unique_ptr<ReadLauncher> makeAppearanceReadLauncher()
{
    return std::make_unique<AsyncReadLauncher>();
}

AppearanceReadTask::AppearanceReadTask(AppearanceThreadFactory factory, AppearanceTaskObserver* observer)
    : factory_(factory ? factory : startReceiver), observer_(observer)
{
    connect(&timer_, &QTimer::timeout, this, &AppearanceReadTask::checkThread);
}

AppearanceReadTask::~AppearanceReadTask()
{
    Q_ASSERT(!pending());
}

bool AppearanceReadTask::start(std::unique_ptr<ReadLauncher> launcher, std::unique_ptr<AppearanceSource> source)
{
    if (attempted_ || !launcher || !source) {
        return false;
    }
    attempted_ = true;
    try {
        work_ = std::make_unique<Work>(Work{std::move(launcher), std::move(source), observer_, {}});
        worker_ = factory_(receive, work_.get());
    } catch (...) {
        work_.reset();
        result_ = {AppearanceStatus::StartFailed, {}};
        return false;
    }
    if (!worker_.joinable()) {
        work_.reset();
        result_ = {AppearanceStatus::StartFailed, {}};
        return false;
    }
    timer_.start(5);
    return true;
}

void AppearanceReadTask::receive(void* payload) noexcept
{
    auto& work = *static_cast<Work*>(payload);
    auto launcher = std::move(work.launcher);
    work.result = receiveResult(*launcher, std::move(work.source), work.observer);
}

void AppearanceReadTask::checkThread()
{
    switch (appearanceThreadState(worker_)) {
    case ThreadState::Running:
        return;
    case ThreadState::Unknown:
        if (!cleanupFailed_) {
            cleanupFailed_ = true;
            emit reclaimFailed();
        }
        return;
    case ThreadState::Finished:
        worker_.join();
        break;
    }

    timer_.stop();
    result_ = work_->result;
    work_.reset();
    emit reclaimed();
}

} // namespace motedeck::ui
