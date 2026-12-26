#include <cstdlib>

#include <QApplication>
#include <QByteArray>
#include <QSize>
#include <gtest/gtest.h>

#include "ui/main_window.h"

namespace {

TEST(MainWindow, OffscreenLifecycle)
{
    EXPECT_EQ(QGuiApplication::platformName().toStdString(), "offscreen");

    motedeck::ui::MainWindow window;
    EXPECT_EQ(window.metaObject(), &motedeck::ui::MainWindow::staticMetaObject);
    EXPECT_NE(window.metaObject(), &QMainWindow::staticMetaObject);
    EXPECT_TRUE(window.isHidden());

    window.show();
    QCoreApplication::processEvents();
    EXPECT_TRUE(window.isVisible());
    EXPECT_EQ(window.windowType(), Qt::Window);
    EXPECT_TRUE(window.windowFlags().testFlag(Qt::FramelessWindowHint));
    const QSize expectedSize(880, 660);
    EXPECT_EQ(window.minimumSize(), expectedSize);
    EXPECT_EQ(window.maximumSize(), expectedSize);
    EXPECT_EQ(window.size(), expectedSize);

    EXPECT_TRUE(window.close());
    QCoreApplication::processEvents();
    EXPECT_FALSE(window.isVisible());
}

} // namespace

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    if (!qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"))) {
        return EXIT_FAILURE;
    }

    QApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
