#include <memory>

#include <QApplication>

#include "app/process/translation_preparation.h"
#include "app/widget_query.h"
#include "ui/main_window.h"
#include "ui/shell/shell_startup.h"
#include "ui/widget_arguments.h"

namespace {

class WidgetWindowSetup final : public motedeck::ui::WindowSetup {
public:
    bool acceptPresentation(const motedeck::ui::AppearanceRead&, const motedeck::ui::ThemeResult&) override
    {
        return true;
    }
};

class WidgetResources final : public motedeck::app::TranslationRoleResources {
public:
    explicit WidgetResources(QApplication& application)
        : TranslationRoleResources(motedeck::resources::Audience::Widget), application_(application) {}

    motedeck::app::RoleInitialization initialize() override
    {
        using namespace motedeck::ui;
        startup_ = std::make_unique<ShellStartup>(application_, makeStyleSource(), setup_);
        const auto outcome = startup_->start(ShellIntent::HiddenIdle);
        auto* window = startup_->window();
        if (!outcome || outcome->state != ShellState::HiddenReady || !window || !window->isHidden()) {
            releaseConsumers();
            return {false};
        }
        const motedeck::app::WindowState state{
            window->width(), window->height(), window->isHidden(),
            window->windowFlags().testFlag(Qt::FramelessWindowHint)
        };
        return {true, window, state, motedeck::app::makeWidgetQuery};
    }

private:
    void releaseConsumers() noexcept override
    {
        if (startup_) {
            startup_->stop();
            startup_.reset();
        }
    }

    QApplication& application_;
    WidgetWindowSetup setup_;
    std::unique_ptr<motedeck::ui::ShellStartup> startup_;
};

motedeck::app::EntryResult runWidget(int& argc, char** argv, motedeck::ProcessRole role, motedeck::app::RoleCheck)
{
    motedeck::ui::WidgetArguments arguments(argc, argv);
    QApplication application(arguments.argc(), arguments.argv());
    application.setQuitOnLastWindowClosed(false);
    WidgetResources resources(application);
    return motedeck::app::runApplication(application, role, resources, QApplication::exec);
}

} // namespace

int main(int argc, char** argv)
{
    return motedeck::app::runEntry(argc, argv, motedeck::ProcessRole::Widget, runWidget);
}
