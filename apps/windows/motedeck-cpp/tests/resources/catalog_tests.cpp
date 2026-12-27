#include "app/resources/catalog_guard.h"
#include "app/resources/text.h"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QFile>
#include <QStringList>
#include <QTranslator>

namespace motedeck::resources {
namespace {

QString openMoteDeck()
{
    return text::openApplication(QStringLiteral("MoteDeck"));
}

constexpr auto sourceFunctions = {
    text::device, text::buttons, text::voice,
    text::selectDevice, text::appearance, text::interfaceTheme,
    text::followSystem, text::light, text::dark,
    openMoteDeck, text::startService, text::startingService, text::stopService,
    text::stoppingService, text::reconnect, text::reconnecting, text::quitCompletely
};

QByteArray readFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        ADD_FAILURE() << "Cannot open " << path.toStdString();
        return {};
    }
    const auto bytes = file.readAll();
    EXPECT_EQ(file.error(), QFileDevice::NoError);
    EXPECT_EQ(bytes.size(), file.size());
    return bytes;
}

bool loadChecked(const CatalogInspection& inspected, QTranslator& translator)
{
    if (!inspected.catalog) {
        return false;
    }
    const auto& bytes = inspected.catalog->bytes();
    return translator.load(reinterpret_cast<const uchar*>(bytes.constData()), bytes.size());
}

QString translate(const QTranslator& translator, const QList<QByteArray>& row)
{
    return translator.translate(row.at(0).constData(), row.at(1).constData());
}

TEST(Catalog, PlaceholderSyntax)
{
    const auto source = QStringLiteral("Open %1");
    const QChar fullwidthZero(0xff10);
    const QChar fullwidthTwo(0xff12);
    const QString rejected[] = {
        QStringLiteral("%") + fullwidthZero,
        QStringLiteral("%") + fullwidthTwo,
        QStringLiteral("%L") + fullwidthTwo,
        QStringLiteral("%1") + fullwidthTwo,
        QStringLiteral("%") + fullwidthTwo + QLatin1Char('1'),
        QStringLiteral("%0"),
        QStringLiteral("%01"),
        QStringLiteral("%100"),
    };
    for (const auto& suffix : rejected) {
        SCOPED_TRACE(suffix.toStdString());
        const auto invalid = source + QLatin1Char(' ') + suffix;
        EXPECT_FALSE(matchingPlaceholders(source, invalid));
        EXPECT_FALSE(matchingPlaceholders(invalid, source));
        EXPECT_FALSE(matchingPlaceholders(invalid, invalid));
    }
    EXPECT_TRUE(matchingPlaceholders(QStringLiteral("100%"), QStringLiteral("100% used")));
    EXPECT_TRUE(matchingPlaceholders(QStringLiteral("%%1"), QStringLiteral("Result %%1")));
    EXPECT_FALSE(matchingPlaceholders(QStringLiteral("%%1"), QStringLiteral("100%")));
    EXPECT_TRUE(matchingPlaceholders(QStringLiteral("%1 %L99 %n %1 %Ln"),
        QStringLiteral("%Ln / %L99 / %1 / %n / %1")));
}

TEST(Catalog, SourceAndDeployment)
{
    const auto programDir = QCoreApplication::applicationDirPath();
    const auto table = readFile(programDir + QStringLiteral("/../catalog_expectations.tsv")).trimmed().split('\n');
    ASSERT_EQ(table.size(), static_cast<int>(sourceFunctions.size()) + 1);

    const auto appPath = programDir + QStringLiteral("/translations/motedeck_zh_CN.qm");
    const auto qtPath = programDir + QStringLiteral("/translations/qt_zh_CN.qm");
    auto sourceFunction = sourceFunctions.begin();
    for (int index = 0; index < table.size() - 1; ++index, ++sourceFunction) {
        const auto row = table.at(index).trimmed().split('\t');
        ASSERT_EQ(row.size(), 5);
        SCOPED_TRACE(row.at(1).toStdString());
        EXPECT_EQ((*sourceFunction)().toUtf8().toStdString(), row.at(2).toStdString());
    }

    const auto language = QStringLiteral(MOTEDECK_TEST_LANGUAGE);
    if (language == QLatin1String("en")) {
        EXPECT_FALSE(QFile::exists(appPath));
        EXPECT_FALSE(QFile::exists(qtPath));
        return;
    }
    ASSERT_EQ(language.toStdString(), "zh_CN");

    const auto application = inspectCatalog(CatalogId::ApplicationZh, readFile(appPath));
    const auto standard = inspectCatalog(CatalogId::QtWidgetsZh, readFile(qtPath));
    ASSERT_EQ(application.status, CatalogStatus::Ok);
    ASSERT_EQ(standard.status, CatalogStatus::Ok);
    QTranslator applicationTranslator;
    QTranslator qtTranslator;
    ASSERT_TRUE(loadChecked(application, applicationTranslator));
    ASSERT_TRUE(loadChecked(standard, qtTranslator));

    for (int index = 0; index < table.size() - 1; ++index) {
        const auto row = table.at(index).trimmed().split('\t');
        SCOPED_TRACE(row.at(1).toStdString());
        const auto translation = translate(applicationTranslator, row);
        EXPECT_EQ(translation.toUtf8().toStdString(), row.at(3).toStdString());
        if (row.at(1) == "Open %1") {
            EXPECT_EQ(translation.arg(QStringLiteral("MoteDeck")).toUtf8().toStdString(), row.at(4).toStdString());
        }
    }
    const auto cancel = table.back().trimmed().split('\t');
    ASSERT_EQ(cancel.size(), 5);
    EXPECT_EQ(translate(qtTranslator, cancel).toUtf8().toStdString(), cancel.at(3).toStdString());
}

} // namespace
} // namespace motedeck::resources

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    const QCoreApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
