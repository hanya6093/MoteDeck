#include <cstdlib>
#include <cstring>

#include <QApplication>
#include <QByteArray>
#include <QDialogButtonBox>
#include <QDir>
#include <QPushButton>
#include <QSize>
#include <gtest/gtest.h>

#include "app/resources/text.h"
#include "resources/session_test_support.h"
#include "ui/main_window.h"
#include "ui/widget_arguments.h"

namespace motedeck::ui::test {
int runThemeArgumentsChild(int argc, char** argv);
}

namespace {

using namespace motedeck::resources;
using namespace motedeck::resources::test;

class WordWindow final : public QWidget
{
public:
    WordWindow()
    {
        setAttribute(Qt::WA_QuitOnClose, false);
    }

    const QStringList words {
        text::device(), text::buttons(), text::voice(), text::selectDevice(),
        text::appearance(), text::interfaceTheme(), text::followSystem(), text::light(), text::dark(),
    };
};

class WindowStartup final : public QObject
{
public:
    void initialize()
    {
        window = std::make_unique<WordWindow>();
        window->show();
    }

    std::unique_ptr<WordWindow> window;
};

void expectCancelButton(bool chinese)
{
    const QDialogButtonBox box(QDialogButtonBox::Cancel);
    const auto* cancel = box.button(QDialogButtonBox::Cancel);
    ASSERT_NE(cancel, nullptr);
    expectText({cancel->text()}, 17, chinese);
}

TEST(TranslationSession, WidgetBeforeWindow)
{
    ScopedEnvironment environment;
    ASSERT_TRUE(environment.use(QLocale::English, QLocale::UnitedStates));
    SourceTrace source;
    TranslationSession session(Audience::Widget, std::make_unique<RecordingSource>(source, makeCatalogSource()),
        makeCatalogLoader(), makeTranslatorRegistry());
    ReadyLoop ready(session);
    {
        WindowStartup startup;
        QObject::connect(&session, &TranslationSession::ready, &startup, &WindowStartup::initialize);
        ASSERT_TRUE(session.start());
        EXPECT_FALSE(startup.window);
        EXPECT_FALSE(session.start());
        ASSERT_TRUE(ready.run());
        ASSERT_TRUE(startup.window);
        EXPECT_TRUE(startup.window->isVisible());
        expectText(startup.window->words, 0, chineseBuild);
        expectCancelButton(chineseBuild);

        startup.window.reset();
        startup.initialize();
        EXPECT_TRUE(startup.window->isVisible());
        expectText(startup.window->words, 0, chineseBuild);
    }
    const std::vector<CatalogId> expectedReads = chineseBuild
        ? std::vector<CatalogId>{CatalogId::QtWidgetsZh, CatalogId::ApplicationZh} : std::vector<CatalogId>{};
    EXPECT_EQ(source.ids, expectedReads);
    EXPECT_TRUE(source.onWorkerThread);

    session.stop();
    const WordWindow afterStop;
    expectText(afterStop.words, 0, false);
    expectCancelButton(false);
    EXPECT_EQ(ready.readyCount, 1);
}

TEST(TranslationSession, Diagnostics)
{
    ScopedEnvironment environment;
    ASSERT_TRUE(environment.use(QLocale::Chinese, QLocale::China));
    ASSERT_TRUE(QDir().mkdir(QStringLiteral("translations")));
    for (const auto* name : {"translations/qt_zh_CN.qm", "translations/motedeck_zh_CN.qm"}) {
        QFile decoy(QString::fromLatin1(name));
        ASSERT_TRUE(decoy.open(QIODevice::WriteOnly));
        ASSERT_EQ(decoy.write("Wrong directory"), 15);
    }

    SourceTrace source;
    RegistryTrace registry;
    RecordingObserver observer;
    TranslationSession session(Audience::Widget, std::make_unique<RecordingSource>(source, makeCatalogSource()),
        makeCatalogLoader(), std::make_unique<RecordingRegistry>(registry), &observer);
    ReadyLoop ready(session, &observer);
    ASSERT_TRUE(session.start());
    EXPECT_EQ(ready.readyCount, 0);
    ASSERT_TRUE(ready.run());

    const auto outcome = session.outcome();
    EXPECT_EQ(outcome.state, TranslationState::Ready);
    EXPECT_TRUE(ready.onApplicationThread);
    EXPECT_TRUE(source.onWorkerThread);
    EXPECT_TRUE(registry.onApplicationThread);
    EXPECT_TRUE(observer.onApplicationThread);
    std::vector<RegistryCall> expectedCalls;
    if (chineseBuild) {
        EXPECT_EQ(outcome.language, TranslationLanguage::Chinese);
        expectCatalog(outcome.qt, CatalogDisposition::Installed);
        expectCatalog(outcome.application, CatalogDisposition::Installed);
        const std::vector<CatalogId> requested{CatalogId::QtWidgetsZh, CatalogId::ApplicationZh};
        EXPECT_EQ(source.ids, requested);
        ASSERT_EQ(ready.noticesAtReady, 4u);
        observer.expect(0, ResourceKind::QtWidgetsZh, ResourceResult::Begin);
        observer.expect(1, ResourceKind::ApplicationZh, ResourceResult::Begin);
        observer.expect(2, ResourceKind::QtWidgetsZh, ResourceResult::Ok);
        observer.expect(3, ResourceKind::ApplicationZh, ResourceResult::Ok);
        expectedCalls = {
            {RegistryOperation::Load, CatalogId::QtWidgetsZh},
            {RegistryOperation::Install, CatalogId::QtWidgetsZh},
            {RegistryOperation::Load, CatalogId::ApplicationZh},
            {RegistryOperation::Install, CatalogId::ApplicationZh},
        };
    } else {
        EXPECT_EQ(outcome.language, TranslationLanguage::EnglishBuild);
        expectCatalog(outcome.qt, CatalogDisposition::NotRequested);
        expectCatalog(outcome.application, CatalogDisposition::NotRequested);
        EXPECT_TRUE(source.ids.empty());
        ASSERT_EQ(ready.noticesAtReady, 1u);
        observer.expect(0, ResourceKind::EnglishSource, ResourceResult::Ok);
    }
    EXPECT_EQ(registry.calls, expectedCalls);
    EXPECT_TRUE(registry.onApplicationThread);

    session.stop();
    session.stop();
    if (chineseBuild) {
        expectedCalls.emplace_back(RegistryOperation::Remove, CatalogId::ApplicationZh);
        expectedCalls.emplace_back(RegistryOperation::Remove, CatalogId::QtWidgetsZh);
    }
    EXPECT_EQ(registry.calls, expectedCalls);
    EXPECT_TRUE(registry.onApplicationThread);
    EXPECT_EQ(observer.count, ready.noticesAtReady);
    EXPECT_EQ(ready.readyCount, 1);
}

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
    if (!qputenv("QT_QPA_PLATFORM", QByteArray("offscreen"))) {
        return EXIT_FAILURE;
    }
    if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR")) {
        // The Windows offscreen plugin reads font files through FreeType.
        const QDir windows(qEnvironmentVariable("SystemRoot"));
        if (!qputenv("QT_QPA_FONTDIR", windows.filePath(QStringLiteral("Fonts")).toLocal8Bit())) {
            return EXIT_FAILURE;
        }
    }
    if (argc > 1 && std::strcmp(argv[1], "--theme-arguments-child") == 0) {
        return motedeck::ui::test::runThemeArgumentsChild(argc, argv);
    }

    testing::InitGoogleTest(&argc, argv);
    motedeck::ui::WidgetArguments arguments(argc, argv);
    QApplication app(arguments.argc(), arguments.argv());
    return RUN_ALL_TESTS();
}
