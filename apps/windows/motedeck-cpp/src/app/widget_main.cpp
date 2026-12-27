#include <memory>
#include <optional>

#include <QApplication>

#include "app/process/translation_preparation.h"
#include "app/widget_query.h"
#include "ui/main_window.h"
#include "ui/theme_controller.h"
#include "ui/widget_arguments.h"

namespace {

class WidgetResources final : public motedeck::app::TranslationRoleResources {
public:
    explicit WidgetResources(QApplication& application)
        : TranslationRoleResources(motedeck::resources::Audience::Widget), application_(application) {}

    motedeck::app::RoleInitialization initialize() override
    {
        theme_.emplace(application_, motedeck::ui::makeStyleSource());
        theme_->applyMode(std::nullopt);
        window_ = std::make_unique<motedeck::ui::MainWindow>();
        const motedeck::app::WindowState state{
            window_->width(), window_->height(), window_->isHidden(),
            window_->windowFlags().testFlag(Qt::FramelessWindowHint)
        };
        return {true, window_.get(), state, motedeck::app::makeWidgetQuery};
    }

private:
    void releaseConsumers() noexcept override
    {
        window_.reset();
        theme_.reset();
    }

    QApplication& application_;
    std::optional<motedeck::ui::ThemeController> theme_;
    std::unique_ptr<motedeck::ui::MainWindow> window_;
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
