#include "ui/shell/shell_startup.h"

#include <utility>

#include <QApplication>
#include <QScopedValueRollback>
#include <QThread>

#include "ui/main_window.h"
#include "ui/shell/appearance_read_task.h"

namespace motedeck::ui {

ShellStartup::ShellStartup(QApplication& application, std::unique_ptr<StyleSource> styleSource,
    WindowSetup& setup, resources::ResourceObserver* observer)
    : application_(application), styleSource_(std::move(styleSource)), setup_(&setup), observer_(observer)
{
    Q_ASSERT(QThread::currentThread() == application_.thread());
}

ShellStartup::~ShellStartup()
{
    stop();
}

std::optional<ShellOutcome> ShellStartup::start(ShellIntent intent, PresentReading* reading)
{
    if (started_ || stopped_) {
        return std::nullopt;
    }
    started_ = true;
    intent_ = intent;
    if (!setup_ || !styleSource_) {
        outcome_.state = ShellState::Failed;
    } else if (intent == ShellIntent::HiddenIdle) {
        assemble({AppearanceStatus::NotRequested, {}});
    } else if (!startReading(reading)) {
        outcome_.state = ShellState::Failed;
    }
    return outcome_;
}

bool ShellStartup::startReading(PresentReading* reading)
{
    if (!reading || !reading->source || !reading->launcher || reading->receiver.attempted()) {
        return false;
    }
    outcome_.stage = ShellStage::Reading;
    reader_ = &reading->receiver;
    connect(reader_, &AppearanceReadTask::reclaimed, this, &ShellStartup::appearanceReclaimed, Qt::QueuedConnection);
    connect(reader_, &AppearanceReadTask::reclaimFailed, this, &ShellStartup::appearanceReclaimFailed, Qt::QueuedConnection);
    if (reader_->start(std::move(reading->launcher), std::move(reading->source))) {
        return true;
    }
    return QMetaObject::invokeMethod(this, &ShellStartup::continueWithoutRead, Qt::QueuedConnection);
}

void ShellStartup::appearanceReclaimed()
{
    if (reader_ && !reader_->pending() && !reader_->cleanupFailed()
        && reader_->result().status != AppearanceStatus::NotRequested) {
        finishPresent(reader_->result());
    }
}

void ShellStartup::appearanceReclaimFailed()
{
    if (active()) {
        outcome_.state = ShellState::Failed;
        emit completed();
    }
}

void ShellStartup::continueWithoutRead()
{
    finishPresent({AppearanceStatus::StartFailed, {}});
}

bool ShellStartup::active() const noexcept
{
    return !stopped_ && outcome_.state == ShellState::Pending;
}

void ShellStartup::finishPresent(AppearanceRead appearance)
{
    if (!active()) {
        return;
    }
    assemble(appearance);
    if (!stopped_) {
        emit completed();
    }
}

void ShellStartup::assemble(AppearanceRead appearance)
{
    outcome_.appearance = appearance;
    {
        const QScopedValueRollback<bool> assembling(assembling_, true);
        auto state = ShellState::Failed;
        try {
            state = assembleWindow();
        } catch (...) {
            // The stage was recorded before attempting the operation.
        }
        if (!stopped_) {
            outcome_.state = state;
        }
    }
    if (outcome_.state != ShellState::HiddenReady && outcome_.state != ShellState::Shown) {
        releaseConsumers();
    }
}

ShellState ShellStartup::assembleWindow()
{
    if (!active() || !setup_) {
        return ShellState::Failed;
    }
    outcome_.stage = ShellStage::Theme;
    theme_ = std::make_unique<ThemeController>(application_, std::move(styleSource_), observer_);
    if (!active() || !setup_) {
        return ShellState::Failed;
    }
    theme_->applyMode(outcome_.appearance.mode);
    if (!active() || !setup_) {
        return ShellState::Failed;
    }
    const auto theme = theme_->current();
    outcome_.effectiveTheme = theme.effective;

    outcome_.stage = ShellStage::Setup;
    if (!setup_->acceptPresentation(outcome_.appearance, theme) || !active() || !setup_) {
        return ShellState::Failed;
    }

    outcome_.stage = ShellStage::Window;
    window_ = std::make_unique<MainWindow>();
    if (!active() || !setup_) {
        return ShellState::Failed;
    }
    window_->ensurePolished();
    if (!active() || !setup_ || !window_->isHidden()) {
        return ShellState::Failed;
    }
    if (intent_ == ShellIntent::HiddenIdle) {
        return ShellState::HiddenReady;
    }

    outcome_.stage = ShellStage::Display;
    window_->show();
    return active() && setup_ && window_->isVisible() ? ShellState::Shown : ShellState::Failed;
}

MainWindow* ShellStartup::window() const noexcept
{
    return !stopped_ && (outcome_.state == ShellState::HiddenReady || outcome_.state == ShellState::Shown)
        ? window_.get() : nullptr;
}

void ShellStartup::stop() noexcept
{
    if (stopped_) {
        return;
    }
    stopped_ = true;
    if (reader_) {
        disconnect(reader_, nullptr, this, nullptr);
    }
    if (outcome_.state == ShellState::Pending) {
        outcome_.state = ShellState::Cancelled;
        if (outcome_.stage == ShellStage::Reading) {
            outcome_.appearance = {AppearanceStatus::Cancelled, {}};
        }
    }
    if (!assembling_) {
        releaseConsumers();
    }
}

void ShellStartup::releaseConsumers() noexcept
{
    window_.reset();
    theme_.reset();
    styleSource_.reset();
}

} // namespace motedeck::ui
