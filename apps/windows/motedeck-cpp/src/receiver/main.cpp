#include <cstdlib>
#include <string_view>

#include <QCoreApplication>
#include <QString>
#include <QTimer>

#include "core/process_role.h"
#include "platform/windows/process_identity.h"

int main(int argc, char** argv)
{
    const std::string_view roleName = motedeck::processRoleName(motedeck::ProcessRole::Receiver);
    if (roleName.empty() || motedeck::windows::currentProcessId() == 0) {
        return EXIT_FAILURE;
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QString::fromLatin1(roleName.data(), static_cast<int>(roleName.size())));

    QTimer::singleShot(0, &app, &QCoreApplication::quit);
    return app.exec();
}
