#include <cstdlib>
#include <optional>
#include <string_view>

#include <QApplication>
#include <QString>
#include <QTimer>

#include "app/resources/translation_session.h"
#include "core/process_role.h"
#include "platform/windows/process_identity.h"
#include "ui/main_window.h"
#include "ui/theme_controller.h"
#include "ui/widget_arguments.h"

namespace {

class WidgetStartup final : public QObject
{
public:
    explicit WidgetStartup(QApplication& app)
        : app_(app)
    {
    }

    void initialize()
    {
        theme_.emplace(app_, motedeck::ui::makeStyleSource());
        theme_->applyMode(std::nullopt);
        window_.emplace();
        QTimer::singleShot(0, &app_, &QCoreApplication::quit);
    }

private:
    QApplication& app_;
    std::optional<motedeck::ui::ThemeController> theme_;
    std::optional<motedeck::ui::MainWindow> window_;
};

} // namespace

int main(int argc, char** argv)
{
    const std::string_view roleName = motedeck::processRoleName(motedeck::ProcessRole::Widget);
    if (roleName.empty() || motedeck::windows::currentProcessId() == 0) {
        return EXIT_FAILURE;
    }

    motedeck::ui::WidgetArguments arguments(argc, argv);
    QApplication app(arguments.argc(), arguments.argv());
    QCoreApplication::setApplicationName(QString::fromLatin1(roleName.data(), static_cast<int>(roleName.size())));

    using namespace motedeck::resources;
    TranslationSession translations(Audience::Widget, makeCatalogSource(), makeCatalogLoader(), makeTranslatorRegistry());
    int result;
    {
        WidgetStartup startup(app);
        QObject::connect(&translations, &TranslationSession::ready, &startup, &WidgetStartup::initialize);
        if (!translations.start()) {
            return EXIT_FAILURE;
        }
        result = app.exec();
    }
    translations.stop();
    return result;
}
