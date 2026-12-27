#include <algorithm>
#include <cstdlib>
#include <string_view>

#include <QCoreApplication>
#include <QString>
#include <QTimer>

#include "app/resources/translation_session.h"
#include "buttons/ordinary_buttons.h"
#include "core/process_role.h"
#include "core/remote_profile.h"
#include "platform/windows/process_identity.h"
#include "services/profile_support.h"

namespace {

void initializeService()
{
    const auto& buttonIds = motedeck::buttons::ordinaryButtonIds();
    if (!motedeck::services::supportsProfile(motedeck::kRemoteProfileId)
        || std::find(buttonIds.begin(), buttonIds.end(), std::string_view{}) != buttonIds.end()) {
        QCoreApplication::exit(EXIT_FAILURE);
        return;
    }
    QTimer::singleShot(0, QCoreApplication::instance(), &QCoreApplication::quit);
}

} // namespace

int main(int argc, char** argv)
{
    const std::string_view roleName = motedeck::processRoleName(motedeck::ProcessRole::Service);
    if (roleName.empty() || motedeck::windows::currentProcessId() == 0) {
        return EXIT_FAILURE;
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QString::fromLatin1(roleName.data(), static_cast<int>(roleName.size())));

    using namespace motedeck::resources;
    TranslationSession translations(Audience::Service, makeCatalogSource(), makeCatalogLoader(), makeTranslatorRegistry());
    QObject::connect(&translations, &TranslationSession::ready, &app, initializeService);
    if (!translations.start()) {
        return EXIT_FAILURE;
    }
    const int result = app.exec();
    translations.stop();
    return result;
}
