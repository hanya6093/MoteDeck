#include <memory>

#include <QApplication>

#include "app/process/entry.h"
#include "ui/main_window.h"

namespace {

class WidgetResources final : public motedeck::app::RoleResources {
public:
    motedeck::app::RoleInitialization initialize() override
    {
        window_ = std::make_unique<motedeck::ui::MainWindow>();
        const motedeck::app::WindowState state{
            window_->width(), window_->height(), window_->isHidden(),
            window_->windowFlags().testFlag(Qt::FramelessWindowHint)
        };
        return {true, window_.get(), state};
    }

    bool release() noexcept override
    {
        window_.reset();
        return true;
    }

private:
    std::unique_ptr<motedeck::ui::MainWindow> window_;
};

motedeck::app::EntryResult runWidget(int& argc, char** argv, motedeck::ProcessRole role, motedeck::app::RoleCheck)
{
    QApplication application(argc, argv);
    application.setQuitOnLastWindowClosed(false);
    WidgetResources resources;
    return motedeck::app::runApplication(application, role, resources, QApplication::exec);
}

} // namespace

int main(int argc, char** argv)
{
    return motedeck::app::runEntry(argc, argv, motedeck::ProcessRole::Widget, runWidget);
}
