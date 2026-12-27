#include "session_test_support.h"

#include "app/resources/catalog_path.h"
#include "app/resources/text.h"

#include <QProcess>

#include <iostream>

namespace motedeck::resources {
namespace {

using namespace test;

class MenuText
{
public:
    const QStringList words {
        text::openApplication(QStringLiteral("MoteDeck")),
        text::startService(),
        text::startingService(),
        text::stopService(),
        text::stoppingService(),
        text::reconnect(),
        text::reconnecting(),
        text::quitCompletely(),
    };
};

class MenuStartup final : public QObject
{
public:
    void initialize()
    {
        {
            const MenuText firstMenu;
            firstWords = firstMenu.words;
        }
        const MenuText reopenedMenu;
        reopenedWords = reopenedMenu.words;
    }

    QStringList firstWords;
    QStringList reopenedWords;
};

QByteArray offeredChineseBytes()
{
    // A single uncompressed MoteDeckNavigation / Device message.
    return QByteArray::fromHex(
        "3cb86418caef9c95cd211cbf60a1bddd420000000804accf950000000069000000310300"
        "0000048bbe59070800000000060000000644657669636507000000124d6f74654465636b4e617669676174696f6e01");
}

class OfferedChineseCatalog final : public CatalogSource
{
public:
    CatalogRead read(CatalogId) override
    {
        return {CatalogReadStatus::Ok, offeredChineseBytes()};
    }
};

TEST(TranslationSession, ServiceBeforeMenu)
{
    ScopedEnvironment environment;
    ASSERT_TRUE(environment.use(QLocale::English, QLocale::UnitedStates));

    SourceTrace source;
    TranslationSession session(Audience::Service, std::make_unique<RecordingSource>(source, makeCatalogSource()),
        makeCatalogLoader(), makeTranslatorRegistry());
    ReadyLoop ready(session);
    {
        MenuStartup startup;
        QObject::connect(&session, &TranslationSession::ready, &startup, &MenuStartup::initialize);
        ASSERT_TRUE(session.start());
        EXPECT_TRUE(startup.firstWords.isEmpty());
        ASSERT_TRUE(ready.run());
        ASSERT_EQ(startup.firstWords.size(), 8);
        ASSERT_EQ(startup.reopenedWords.size(), 8);
        expectText(startup.firstWords, 9, chineseBuild);
        expectText(startup.reopenedWords, 9, chineseBuild);
    }
    const std::vector<CatalogId> expectedReads = chineseBuild
        ? std::vector<CatalogId>{CatalogId::ApplicationZh} : std::vector<CatalogId>{};
    EXPECT_EQ(source.ids, expectedReads);
    EXPECT_TRUE(source.onWorkerThread);

    session.stop();
    const MenuText afterStop;
    expectText(afterStop.words, 9, false);
}

TEST(TranslationSession, Lifecycle)
{
    ScopedEnvironment environment;
    ASSERT_TRUE(environment.use(QLocale::Chinese, QLocale::China));

    SourceTrace source;
    RegistryTrace registry;
    RecordingObserver observer;
    std::unique_ptr<CatalogSource> reader;
    if (chineseBuild) {
        reader = makeCatalogSource();
    } else {
        ASSERT_EQ(inspectCatalog(CatalogId::ApplicationZh, offeredChineseBytes()).status, CatalogStatus::Ok);
        reader = std::make_unique<OfferedChineseCatalog>();
    }
    TranslationSession session(Audience::Service, std::make_unique<RecordingSource>(source, std::move(reader)),
        makeCatalogLoader(), std::make_unique<RecordingRegistry>(registry), &observer);
    ReadyLoop ready(session, &observer);
    TranslationSession competing(Audience::Service, makeCatalogSource(), makeCatalogLoader(), makeTranslatorRegistry());

    EXPECT_EQ(session.outcome().state, TranslationState::Idle);
    ASSERT_TRUE(session.start());
    EXPECT_EQ(session.outcome().state, TranslationState::Reading);
    EXPECT_EQ(ready.readyCount, 0);
    EXPECT_FALSE(session.start());
    EXPECT_FALSE(competing.start());
    ASSERT_TRUE(ready.run());
    EXPECT_TRUE(ready.onApplicationThread);
    EXPECT_TRUE(source.onWorkerThread);
    EXPECT_TRUE(registry.onApplicationThread);
    EXPECT_TRUE(observer.onApplicationThread);

    const auto outcome = session.outcome();
    EXPECT_EQ(outcome.state, TranslationState::Ready);
    expectCatalog(outcome.qt, CatalogDisposition::NotRequested);
    std::vector<RegistryCall> expectedCalls;
    if (chineseBuild) {
        EXPECT_EQ(outcome.language, TranslationLanguage::Chinese);
        expectCatalog(outcome.application, CatalogDisposition::Installed);
        EXPECT_EQ(source.ids, std::vector<CatalogId>{CatalogId::ApplicationZh});
        ASSERT_EQ(ready.noticesAtReady, 2u);
        observer.expect(0, ResourceKind::ApplicationZh, ResourceResult::Begin);
        observer.expect(1, ResourceKind::ApplicationZh, ResourceResult::Ok);
        expectedCalls = {
            {RegistryOperation::Load, CatalogId::ApplicationZh},
            {RegistryOperation::Install, CatalogId::ApplicationZh},
        };
    } else {
        EXPECT_EQ(outcome.language, TranslationLanguage::EnglishBuild);
        expectCatalog(outcome.application, CatalogDisposition::NotRequested);
        EXPECT_TRUE(source.ids.empty());
        ASSERT_EQ(ready.noticesAtReady, 1u);
        observer.expect(0, ResourceKind::EnglishSource, ResourceResult::Ok);
    }
    EXPECT_EQ(registry.calls, expectedCalls);
    EXPECT_FALSE(competing.start());

    session.stop();
    session.stop();
    EXPECT_EQ(session.outcome().state, TranslationState::Stopped);
    EXPECT_FALSE(session.start());
    if (chineseBuild) {
        expectedCalls.emplace_back(RegistryOperation::Remove, CatalogId::ApplicationZh);
    }
    EXPECT_EQ(registry.calls, expectedCalls);
    EXPECT_EQ(observer.count, ready.noticesAtReady);
    EXPECT_EQ(ready.readyCount, 1);

    // A new session can use the process slot after the previous translator has been removed.
    ReadyLoop newReady(competing);
    ASSERT_TRUE(competing.start());
    ASSERT_TRUE(newReady.run());
    const auto withoutObserver = competing.outcome();
    EXPECT_EQ(withoutObserver.language, outcome.language);
    expectCatalog(withoutObserver.qt, outcome.qt.status);
    expectCatalog(withoutObserver.application, outcome.application.status);
    competing.stop();
}

} // namespace
} // namespace motedeck::resources

namespace motedeck::resources {
namespace {

TEST(TranslationSession, DeployedPath)
{
    struct Example {
        const char* directory;
        const char* resolved;
    };
    for (const auto& example : {
             Example{"C:/", "\\\\?\\C:\\"},
             Example{"c:\\A Folder", "\\\\?\\c:\\A Folder"},
             Example{"C:/A\\B", "\\\\?\\C:\\A\\B"},
             Example{"//server/share", "\\\\?\\UNC\\server\\share"},
             Example{"\\\\server/share\\folder\\", "\\\\?\\UNC\\server\\share\\folder\\"},
             Example{"\\\\?\\D:\\", "\\\\?\\D:\\"},
             Example{"//?/UNC/server/share/folder", "\\\\?\\UNC\\server\\share\\folder"},
             Example{"E:/\u6d4b", "\\\\?\\E:\\\u6d4b"},
         }) {
        SCOPED_TRACE(example.directory);
        const auto input = QString::fromUtf8(example.directory);
        auto base = QString::fromUtf8(example.resolved);
        if (!base.endsWith(QLatin1Char('\\'))) {
            base += QLatin1Char('\\');
        }
        EXPECT_EQ(detail::deployedCatalogPath(input, CatalogId::QtWidgetsZh), base + QStringLiteral("translations\\qt_zh_CN.qm"));
        EXPECT_EQ(detail::deployedCatalogPath(input, CatalogId::ApplicationZh), base + QStringLiteral("translations\\motedeck_zh_CN.qm"));
    }

    for (const auto* invalid : {"", ".", "folder", "C:folder", "/root-relative", "\\\\server", "\\\\server\\",
             "\\\\server\\\\folder", "\\\\.\\C:\\", "\\\\?\\GLOBALROOT\\Device", "\\\\?\\UNC\\server",
             "\\\\?\\UNC\\server\\", "1:\\folder", "\u017f:\\folder"}) {
        SCOPED_TRACE(invalid);
        EXPECT_TRUE(detail::deployedCatalogPath(QString::fromUtf8(invalid), CatalogId::ApplicationZh).isEmpty());
    }
    const auto withNul = QStringLiteral("C:\\foo") + QChar::Null + QStringLiteral("bar");
    EXPECT_TRUE(detail::deployedCatalogPath(withNul, CatalogId::ApplicationZh).isEmpty());

    const auto nearLimit = QStringLiteral("C:\\") + QString(230, QLatin1Char('a'));
    EXPECT_LT(detail::deployedCatalogPath(nearLimit, CatalogId::QtWidgetsZh).size() - 4, 260);
    EXPECT_GE(detail::deployedCatalogPath(nearLimit, CatalogId::ApplicationZh).size() - 4, 260);
}

const auto deployedPairExpectations = QStringLiteral("/catalog_expectations.tsv");

QString deployedExpectation(const QList<QByteArray>& rows, const QByteArray& context, const QByteArray& source)
{
    for (const auto& row : rows) {
        const auto fields = row.trimmed().split('\t');
        if (fields.size() == 5 && fields[0] == context && fields[1] == source) {
            return QString::fromUtf8(fields[chineseBuild ? 4 : 2]);
        }
    }
    return {};
}

TEST(TranslationSession, DeployedPair)
{
    QFile expectations(QCoreApplication::applicationDirPath() + deployedPairExpectations);
    ASSERT_TRUE(expectations.open(QIODevice::ReadOnly)) << expectations.errorString().toStdString();
    const auto rows = expectations.readAll().split('\n');
    ASSERT_EQ(expectations.error(), QFile::NoError);
    const auto cancel = deployedExpectation(rows, "QDialogButtonBox", "Cancel");
    const auto device = deployedExpectation(rows, "MoteDeckNavigation", "Device");
    ASSERT_FALSE(cancel.isEmpty());
    ASSERT_FALSE(device.isEmpty());
    const auto standardText = QCoreApplication::translate("QPlatformTheme", "Cancel");
    EXPECT_EQ(standardText, QStringLiteral("Cancel"));

    for (const auto audience : {Audience::Widget, Audience::Service}) {
        SourceTrace source;
        TranslationSession session(audience, std::make_unique<RecordingSource>(source, makeCatalogSource()),
            makeCatalogLoader(), makeTranslatorRegistry());
        ReadyLoop ready(session);
        ASSERT_TRUE(session.start());
        ASSERT_TRUE(ready.run());
        const auto outcome = session.outcome();
        const bool widgetQt = chineseBuild && audience == Audience::Widget;
        expectCatalog(outcome.qt, widgetQt ? CatalogDisposition::Installed : CatalogDisposition::NotRequested);
        expectCatalog(outcome.application, chineseBuild ? CatalogDisposition::Installed : CatalogDisposition::NotRequested);
        EXPECT_EQ(outcome.language, chineseBuild ? TranslationLanguage::Chinese : TranslationLanguage::EnglishBuild);
        EXPECT_EQ(text::device(), device);
        EXPECT_EQ(QCoreApplication::translate("QPlatformTheme", "Cancel"), widgetQt ? cancel : QStringLiteral("Cancel"));

        std::vector<CatalogId> requested;
        if (widgetQt) {
            requested.push_back(CatalogId::QtWidgetsZh);
        }
        if (chineseBuild) {
            requested.push_back(CatalogId::ApplicationZh);
        }
        EXPECT_EQ(source.ids, requested);
        session.stop();
        EXPECT_EQ(text::device(), QStringLiteral("Device"));
        EXPECT_EQ(QCoreApplication::translate("QPlatformTheme", "Cancel"), QStringLiteral("Cancel"));
    }
}

TEST(TranslationSession, LongDirectory)
{
    const QTemporaryDir temporary;
    ASSERT_TRUE(temporary.isValid());
    const auto root = temporary.path() + QStringLiteral("/Long installation \u6d4b/")
        + QString(70, QLatin1Char('a')) + QLatin1Char('/');
    constexpr int directoryLength = 238;
    ASSERT_LT(root.size(), directoryLength);
    const auto installation = root + QString(directoryLength - root.size(), QLatin1Char('b'));
    const auto program = installation + QStringLiteral("/b.exe");
    const auto translations = installation + QStringLiteral("/translations/");
    const auto decoy = temporary.path() + QStringLiteral("/other");
    ASSERT_TRUE(QDir().mkpath(translations));
    ASSERT_TRUE(QDir().mkpath(decoy + QStringLiteral("/translations")));
    ASSERT_LT(program.size(), 260);
    ASSERT_TRUE(QFile::copy(QCoreApplication::applicationFilePath(), program));
    const auto programDirectory = QCoreApplication::applicationDirPath();
    ASSERT_TRUE(QFile::copy(programDirectory + deployedPairExpectations, installation + deployedPairExpectations));

    std::cout << "Installation and executable UTF-16 units: " << installation.size() << ", " << program.size() << '\n';
    const auto deployed = programDirectory + QStringLiteral("/translations/");
    for (const auto* name : {"qt_zh_CN.qm", "motedeck_zh_CN.qm"}) {
        const auto fileName = QString::fromLatin1(name);
        const auto path = translations + fileName;
        ASSERT_GE(path.size(), 260);
        if (chineseBuild) {
            ASSERT_TRUE(QFile::copy(deployed + fileName, path));
            ASSERT_TRUE(QFile::exists(path));
        } else {
            ASSERT_FALSE(QFile::exists(path));
        }
        QFile wrong(decoy + QStringLiteral("/translations/") + fileName);
        ASSERT_TRUE(wrong.open(QIODevice::WriteOnly));
        ASSERT_EQ(wrong.write("Invalid catalog"), 15);
        std::cout << name << " UTF-16 units: " << path.size() << '\n';
    }

    QProcess child;
    child.setWorkingDirectory(decoy);
    child.start(program, {QStringLiteral("--gtest_filter=TranslationSession.DeployedPair"),
        QStringLiteral("--gtest_color=no")});
    ASSERT_TRUE(child.waitForStarted(5000)) << child.errorString().toStdString();
    if (!child.waitForFinished(10000)) {
        child.kill();
        child.waitForFinished(5000);
        FAIL() << "Long-directory test process timed out";
    }
    const auto output = child.readAllStandardOutput();
    EXPECT_EQ(child.exitStatus(), QProcess::NormalExit);
    EXPECT_EQ(child.exitCode(), 0) << output.constData() << child.readAllStandardError().constData();
    EXPECT_TRUE(output.contains("[ RUN      ] TranslationSession.DeployedPair")) << output.constData();
    EXPECT_TRUE(output.contains("[  PASSED  ] 1 test.")) << output.constData();
}

} // namespace
} // namespace motedeck::resources
