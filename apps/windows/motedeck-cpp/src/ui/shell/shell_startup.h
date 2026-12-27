#pragma once

#include <memory>
#include <optional>

#include <QObject>
#include <QPointer>

#include "ui/shell/appearance_source.h"
#include "ui/theme_controller.h"

namespace motedeck::ui {

class AppearanceReadTask;
class MainWindow;
class ReadLauncher;

enum class ShellIntent { HiddenIdle, Present };
enum class ShellState { Pending, HiddenReady, Shown, Failed, Cancelled };
enum class ShellStage { Admission, Reading, Theme, Setup, Window, Display };

struct ShellOutcome {
    AppearanceRead appearance;
    Theme effectiveTheme = Theme::QtDefault;
    ShellStage stage = ShellStage::Admission;
    ShellState state = ShellState::Pending;
};

class WindowSetup : public QObject {
public:
    virtual bool acceptPresentation(const AppearanceRead& appearance, const ThemeResult& theme) = 0;
};

struct PresentReading;

// GUI-thread assembly. The host owns admission, WindowSetup and the optional read receiver.
class ShellStartup final : public QObject {
    Q_OBJECT

public:
    ShellStartup(QApplication& application, std::unique_ptr<StyleSource> styleSource,
        WindowSetup& setup, resources::ResourceObserver* observer = nullptr);
    ~ShellStartup() override;

    std::optional<ShellOutcome> start(ShellIntent intent, PresentReading* reading = nullptr);
    void stop() noexcept;
    ShellOutcome outcome() const noexcept { return outcome_; }
    MainWindow* window() const noexcept;

signals:
    void completed();

private:
    bool startReading(PresentReading* reading);
    void appearanceReclaimed();
    void appearanceReclaimFailed();
    void continueWithoutRead();
    void finishPresent(AppearanceRead appearance);
    void assemble(AppearanceRead appearance);
    ShellState assembleWindow();
    bool active() const noexcept;
    void releaseConsumers() noexcept;

    QApplication& application_;
    std::unique_ptr<StyleSource> styleSource_;
    QPointer<WindowSetup> setup_;
    resources::ResourceObserver* const observer_;
    QPointer<AppearanceReadTask> reader_;
    std::unique_ptr<ThemeController> theme_;
    std::unique_ptr<MainWindow> window_;
    ShellOutcome outcome_;
    ShellIntent intent_ = ShellIntent::HiddenIdle;
    bool started_ = false;
    bool stopped_ = false;
    bool assembling_ = false;
};

struct PresentReading {
    AppearanceReadTask& receiver;
    std::unique_ptr<ReadLauncher> launcher;
    std::unique_ptr<AppearanceSource> source;
};

} // namespace motedeck::ui
