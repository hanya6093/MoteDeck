#pragma once

#include <memory>

#include <QMetaObject>
#include <QPointer>
#include <QTimer>

#include "app/resources/translation_session.h"
#include "ui/shell/appearance_read_task.h"
#include "ui/shell/shell_startup.h"

namespace motedeck::ui::test {

class CatalogHandoff {
public:
    virtual ~CatalogHandoff() = default;
    virtual void deliver(std::promise<resources::CatalogLoadResults>& promise, resources::CatalogLoadResults result);
    virtual void beforeReclaim() noexcept {}
};

struct StandaloneInputs {
    std::unique_ptr<StyleSource> style;
    std::unique_ptr<AppearanceSource> appearance;
    std::unique_ptr<ReadLauncher> readLauncher;
    std::unique_ptr<resources::CatalogLoader> catalogLoader;
    CatalogHandoff* catalogHandoff = nullptr;
    resources::ResourceObserver* observer = nullptr;
    AppearanceThreadFactory threadFactory = nullptr;
    AppearanceTaskObserver* appearanceObserver = nullptr;
    bool requireCompleteLanguage = false;
};

struct StandaloneCounts {
    unsigned sessionStarts = 0;
    unsigned ready = 0;
    unsigned catalogReclaimed = 0;
    unsigned appearanceReclaimed = 0;
    unsigned shellStarts = 0;
    unsigned shellCompletions = 0;
    unsigned sessionStops = 0;
    unsigned sessionDestroyed = 0;
};

class StandaloneCatalogTask;

class StandaloneWidgetSession final : public QObject {
    Q_OBJECT

public:
    StandaloneWidgetSession(QApplication& application, ShellIntent intent, WindowSetup& setup, StandaloneInputs inputs);
    ~StandaloneWidgetSession() override;

    bool start();
    void requestStop() noexcept;
    void drainAfterLoop();
    bool done() const noexcept { return done_; }
    bool cleanupFailed() const noexcept { return cleanupFailed_; }
    bool catalogPending() const noexcept;
    bool appearancePending() const noexcept;
    bool languageRejected() const noexcept { return languageRejected_; }
    const StandaloneCounts& counts() const noexcept { return counts_; }
    const resources::TranslationOutcome& language() const noexcept { return language_; }
    const std::optional<ShellOutcome>& startResult() const noexcept { return startResult_; }
    ShellStartup* shell() const noexcept { return shell_.get(); }
    AppearanceReadTask* appearanceTask() const noexcept { return appearance_.get(); }

signals:
    void enteredShell();

private:
    void translationReady();
    void appearanceReclaimed();
    void recordShellCompletion();
    void poll();
    void admitShell();
    void finishStop();

    QApplication& application_;
    const ShellIntent intent_;
    QPointer<WindowSetup> setup_;
    StandaloneInputs inputs_;
    QTimer timer_;
    std::unique_ptr<StandaloneCatalogTask> catalog_;
    std::unique_ptr<AppearanceReadTask> appearance_;
    std::unique_ptr<resources::TranslationSession> translations_;
    std::unique_ptr<ShellStartup> shell_;
    QMetaObject::Connection readyConnection_;
    resources::TranslationOutcome language_;
    std::optional<ShellOutcome> startResult_;
    StandaloneCounts counts_;
    bool started_ = false;
    bool stopping_ = false;
    bool done_ = false;
    bool cleanupFailed_ = false;
    bool languageRejected_ = false;
};

} // namespace motedeck::ui::test
