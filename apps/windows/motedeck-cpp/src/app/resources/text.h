#pragma once

#include <QCoreApplication>
#include <QString>

namespace motedeck::resources::text {

inline QString device()
{
    return QCoreApplication::translate("MoteDeckNavigation", "Device");
}

inline QString buttons()
{
    return QCoreApplication::translate("MoteDeckNavigation", "Buttons");
}

inline QString voice()
{
    return QCoreApplication::translate("MoteDeckNavigation", "Voice");
}

inline QString selectDevice()
{
    return QCoreApplication::translate("MoteDeckDevice", "Select device");
}

inline QString appearance()
{
    return QCoreApplication::translate("MoteDeckDevice", "Appearance");
}

inline QString interfaceTheme()
{
    return QCoreApplication::translate("MoteDeckDevice", "Interface theme");
}

inline QString followSystem()
{
    return QCoreApplication::translate("MoteDeckAppearance", "Follow system");
}

inline QString light()
{
    return QCoreApplication::translate("MoteDeckAppearance", "Light");
}

inline QString dark()
{
    return QCoreApplication::translate("MoteDeckAppearance", "Dark");
}

inline QString openApplication(const QString& displayName)
{
    return QCoreApplication::translate("MoteDeckTray", "Open %1").arg(displayName);
}

inline QString startService()
{
    return QCoreApplication::translate("MoteDeckTray", "Start service");
}

inline QString startingService()
{
    return QCoreApplication::translate("MoteDeckTray", "Starting service…");
}

inline QString stopService()
{
    return QCoreApplication::translate("MoteDeckTray", "Stop service");
}

inline QString stoppingService()
{
    return QCoreApplication::translate("MoteDeckTray", "Stopping service…");
}

inline QString reconnect()
{
    return QCoreApplication::translate("MoteDeckTray", "Reconnect");
}

inline QString reconnecting()
{
    return QCoreApplication::translate("MoteDeckTray", "Reconnecting…");
}

inline QString quitCompletely()
{
    return QCoreApplication::translate("MoteDeckTray", "Quit completely");
}

} // namespace motedeck::resources::text
