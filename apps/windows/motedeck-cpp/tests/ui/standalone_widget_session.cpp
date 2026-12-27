#include "standalone_widget_session.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

#include <QApplication>
#include <QEventLoop>

#include "platform/windows/ui/appearance_thread.h"

namespace motedeck::ui::test {
namespace {

using namespace resources;

CatalogLoadResults failedReads(const std::vector<CatalogId>& requested, ResourceError error)
{
    CatalogLoadResults result;
    if (std::find(requested.begin(), requested.end(), CatalogId::QtWidgetsZh) != requested.end()) {
        result.qt.error = error;
    }
    if (std::find(requested.begin(), requested.end(), CatalogId::ApplicationZh) != requested.end()) {
        result.application.error = error;
    }
    return result;
}

bool completeLanguage(const TranslationOutcome& language)
{
    return language.language == TranslationLanguage::EnglishBuild
        || (language.language == TranslationLanguage::Chinese && language.qt.status == CatalogDisposition::Installed
            && language.application.status == CatalogDisposition::Installed);
}

} // namespace

class StandaloneCatalogTask {
public:
    enum class Check { Pending, Reclaimed, FailedWait };

    std::future<CatalogLoadResults> start(std::vector<CatalogId> requested, std::unique_ptr<CatalogSource> source,
        std::unique_ptr<CatalogLoader> loader, CatalogHandoff* handoff)
    {
        std::promise<CatalogLoadResults> promise;
        auto proxy = promise.get_future();
        work_ = std::make_unique<Work>(Work{std::move(requested), std::move(source), std::move(loader),
            handoff, std::move(promise)});
        try {
            worker_ = std::thread(receive, std::ref(*work_));
        } catch (...) {
            work_.reset();
            return {};
        }
        return proxy;
    }

    bool pending() const noexcept { return worker_.joinable(); }
    bool deliveryFailed() const noexcept { return deliveryFailed_; }

    Check check()
    {
        switch (appearanceThreadState(worker_)) {
        case ThreadState::Running:
            return Check::Pending;
        case ThreadState::Unknown:
            return Check::FailedWait;
        case ThreadState::Finished:
            worker_.join();
            deliveryFailed_ = work_->deliveryFailed;
            work_.reset();
            return Check::Reclaimed;
        }
        Q_UNREACHABLE();
    }

private:
    struct Work {
        std::vector<CatalogId> requested;
        std::unique_ptr<CatalogSource> source;
        std::unique_ptr<CatalogLoader> loader;
        CatalogHandoff* handoff;
        std::optional<std::promise<CatalogLoadResults>> promise;
        bool deliveryFailed = false;
    };

    static CatalogLoadResults load(Work& work)
    {
        auto loader = std::move(work.loader);
        auto source = std::move(work.source);
        std::future<CatalogLoadResults> actual;
        try {
            actual = loader->launch(work.requested, std::move(source));
            if (!actual.valid() || actual.wait_for(std::chrono::seconds::zero()) == std::future_status::deferred) {
                return failedReads(work.requested, ResourceError::WorkerStart);
            }
        } catch (...) {
            return failedReads(work.requested, ResourceError::WorkerStart);
        }
        try {
            return actual.get();
        } catch (...) {
            return failedReads(work.requested, ResourceError::ReadException);
        }
    }

    static void receive(Work& work) noexcept
    {
        try {
            auto result = load(work);
            if (work.handoff) {
                work.handoff->deliver(*work.promise, std::move(result));
            } else {
                work.promise->set_value(std::move(result));
            }
        } catch (...) {
            work.deliveryFailed = true;
        }
        work.promise.reset();
        if (work.handoff) {
            work.handoff->beforeReclaim();
        }
    }

    std::unique_ptr<Work> work_;
    std::thread worker_;
    bool deliveryFailed_ = false;
};

namespace {

class StandaloneCatalogLoader final : public CatalogLoader {
public:
    StandaloneCatalogLoader(StandaloneCatalogTask& task, std::unique_ptr<CatalogLoader> loader, CatalogHandoff* handoff)
        : task_(task), loader_(std::move(loader)), handoff_(handoff) {}

    std::future<CatalogLoadResults> launch(std::vector<CatalogId> requested, std::unique_ptr<CatalogSource> source) override
    {
        return task_.start(std::move(requested), std::move(source), std::move(loader_), handoff_);
    }

private:
    StandaloneCatalogTask& task_;
    std::unique_ptr<CatalogLoader> loader_;
    CatalogHandoff* const handoff_;
};

} // namespace

void CatalogHandoff::deliver(std::promise<CatalogLoadResults>& promise, CatalogLoadResults result)
{
    promise.set_value(std::move(result));
}

StandaloneWidgetSession::StandaloneWidgetSession(QApplication& application, ShellIntent intent, WindowSetup& setup,
    StandaloneInputs inputs)
    : application_(application), intent_(intent), setup_(&setup), inputs_(std::move(inputs)),
      catalog_(std::make_unique<StandaloneCatalogTask>())
{
    connect(&timer_, &QTimer::timeout, this, &StandaloneWidgetSession::poll);
    connect(&application_, &QCoreApplication::aboutToQuit, this, &StandaloneWidgetSession::requestStop);
}

StandaloneWidgetSession::~StandaloneWidgetSession()
{
    Q_ASSERT(!translations_ && !catalogPending() && !appearancePending());
}

bool StandaloneWidgetSession::start()
{
    if (started_ || stopping_) {
        return false;
    }
    started_ = true;
    try {
        if (!inputs_.catalogLoader) {
            inputs_.catalogLoader = makeCatalogLoader();
        }
        translations_ = std::make_unique<TranslationSession>(Audience::Widget, makeCatalogSource(),
            std::make_unique<StandaloneCatalogLoader>(*catalog_, std::move(inputs_.catalogLoader), inputs_.catalogHandoff),
            makeTranslatorRegistry(), inputs_.observer);
        readyConnection_ = connect(translations_.get(), &TranslationSession::ready, this, &StandaloneWidgetSession::translationReady);
        if (translations_->start()) {
            ++counts_.sessionStarts;
            timer_.start(5);
            return true;
        }
    } catch (...) {
        // The common stop path also releases a partially prepared session.
    }
    requestStop();
    return false;
}

void StandaloneWidgetSession::translationReady()
{
    if (!stopping_) {
        language_ = translations_->outcome();
        ++counts_.ready;
    }
}

void StandaloneWidgetSession::appearanceReclaimed()
{
    if (appearance_ && !appearance_->pending() && counts_.appearanceReclaimed == 0
        && appearance_->result().status != AppearanceStatus::NotRequested) {
        ++counts_.appearanceReclaimed;
    }
}

void StandaloneWidgetSession::recordShellCompletion()
{
    ++counts_.shellCompletions;
}

void StandaloneWidgetSession::requestStop() noexcept
{
    if (stopping_) {
        return;
    }
    stopping_ = true;
    disconnect(readyConnection_);
    if (shell_) {
        shell_->stop();
    }
    if (!timer_.isActive()) {
        timer_.start(5);
    }
}

bool StandaloneWidgetSession::catalogPending() const noexcept
{
    return catalog_->pending();
}

bool StandaloneWidgetSession::appearancePending() const noexcept
{
    return appearance_ && appearance_->pending();
}

void StandaloneWidgetSession::drainAfterLoop()
{
    requestStop();
    QEventLoop cleanup;
    while (!done_) {
        cleanup.processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::ExcludeSocketNotifiers
            | QEventLoop::WaitForMoreEvents);
    }
}

void StandaloneWidgetSession::poll()
{
    if (catalogPending()) {
        switch (catalog_->check()) {
        case StandaloneCatalogTask::Check::Reclaimed:
            ++counts_.catalogReclaimed;
            break;
        case StandaloneCatalogTask::Check::FailedWait:
            cleanupFailed_ = true;
            requestStop();
            break;
        case StandaloneCatalogTask::Check::Pending:
            break;
        }
    }
    if (catalog_->deliveryFailed() || (appearance_ && appearance_->cleanupFailed())) {
        cleanupFailed_ = true;
        requestStop();
    }
    if (stopping_) {
        finishStop();
    } else if (language_.state == TranslationState::Ready && !catalogPending() && counts_.shellStarts == 0) {
        admitShell();
    }
}

void StandaloneWidgetSession::admitShell()
{
    if (inputs_.requireCompleteLanguage && !completeLanguage(language_)) {
        languageRejected_ = true;
        requestStop();
        return;
    }
    if (!setup_) {
        requestStop();
        return;
    }

    try {
        shell_ = std::make_unique<ShellStartup>(application_, std::move(inputs_.style), *setup_, inputs_.observer);
        connect(shell_.get(), &ShellStartup::completed, this, &StandaloneWidgetSession::recordShellCompletion);
        ++counts_.shellStarts;
        if (intent_ == ShellIntent::HiddenIdle) {
            startResult_ = shell_->start(intent_);
        } else {
            appearance_ = std::make_unique<AppearanceReadTask>(inputs_.threadFactory, inputs_.appearanceObserver);
            connect(appearance_.get(), &AppearanceReadTask::reclaimed, this, &StandaloneWidgetSession::appearanceReclaimed);
            PresentReading reading{*appearance_, std::move(inputs_.readLauncher), std::move(inputs_.appearance)};
            startResult_ = shell_->start(intent_, &reading);
        }
        emit enteredShell();
    } catch (...) {
        requestStop();
    }
}

void StandaloneWidgetSession::finishStop()
{
    shell_.reset();
    if (translations_ && counts_.sessionStops == 0) {
        translations_->stop();
        ++counts_.sessionStops;
    }
    if (catalogPending() || appearancePending()) {
        return;
    }
    if (translations_) {
        translations_.reset();
        ++counts_.sessionDestroyed;
    }
    appearance_.reset();
    timer_.stop();
    done_ = true;
}

} // namespace motedeck::ui::test
