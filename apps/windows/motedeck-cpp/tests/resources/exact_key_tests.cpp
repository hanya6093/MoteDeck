#include "session_test_support.h"
#include "fixture_catalog_keys.h"

#include "app/resources/text.h"

#include <QMap>
#include <QTranslator>

namespace motedeck::resources {
namespace {

using namespace test;

constexpr char tray[] = "MoteDeckTray";
constexpr char openSource[] = "Open %1";
constexpr char pairSource[] = "Pair";
constexpr char sameSource[] = "Same";
constexpr char onlySource[] = "Only";
constexpr char action[] = "tray-action";
constexpr char first[] = "z-first";
constexpr char second[] = "a-second";

std::optional<CheckedCatalog> fixture(const char* name)
{
    QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/key-fixtures/")
        + QString::fromLatin1(name) + QStringLiteral(".qm"));
    if (!file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    auto checked = inspectCatalog(CatalogId::ApplicationZh, file.readAll());
    EXPECT_EQ(checked.status, CatalogStatus::Ok);
    return std::move(checked.catalog);
}

QMap<QByteArray, QString> expectations()
{
    QFile file(QCoreApplication::applicationDirPath() + QStringLiteral("/../key_expectations.tsv"));
    if (!file.open(QIODevice::ReadOnly)) {
        ADD_FAILURE() << "Cannot read fixture expectations";
        return {};
    }
    QMap<QByteArray, QString> result;
    for (const auto& line : file.readAll().trimmed().split('\n')) {
        const auto values = line.trimmed().split('\t');
        if (values.size() == 2) {
            result.insert(values[0], QString::fromUtf8(values[1]));
        }
    }
    EXPECT_EQ(result.size(), 7);
    return result;
}

CatalogLoadResults loadFixture(QByteArray name)
{
    CatalogLoadResults results;
    auto catalog = fixture(name.constData());
    if (!catalog) {
        results.application.error = ResourceError::Format;
        return results;
    }
    auto index = ApplicationKeyIndex::build(*catalog, applicationLogicalKeys.data(), applicationLogicalKeys.size());
    if (!index) {
        results.application.error = ResourceError::Format;
        return results;
    }
    const std::optional<ResourceError> error = index->hasAmbiguities()
        ? std::optional<ResourceError>(ResourceError::BadEntry) : std::nullopt;
    results.application = {std::move(catalog), error, std::move(index)};
    return results;
}

class FixtureLoader final : public CatalogLoader
{
public:
    FixtureLoader(const char* name, int& launches) : name_(name), launches_(launches) {}

    std::future<CatalogLoadResults> launch(std::vector<CatalogId> requested, std::unique_ptr<CatalogSource>) override
    {
        ++launches_;
        EXPECT_EQ(requested, std::vector<CatalogId>{CatalogId::ApplicationZh});
        return std::async(std::launch::async, loadFixture, name_);
    }

private:
    const QByteArray name_;
    int& launches_;
};

class FixtureSession
{
public:
    explicit FixtureSession(const char* name)
        : session(Audience::Service, makeCatalogSource(), std::make_unique<FixtureLoader>(name, launches),
            makeTranslatorRegistry(), &observer)
    {
    }

    bool start()
    {
        ReadyLoop ready(session);
        return session.start() && ready.run();
    }

    void expectOutcome(bool gaps) const
    {
        EXPECT_EQ(launches, chineseBuild ? 1 : 0);
        const auto outcome = session.outcome();
        EXPECT_EQ(outcome.language, chineseBuild ? TranslationLanguage::Chinese : TranslationLanguage::EnglishBuild);
        if (!chineseBuild) {
            EXPECT_EQ(observer.count, 1u);
            observer.expect(0, ResourceKind::EnglishSource, ResourceResult::Ok);
            expectCatalog(outcome.application, CatalogDisposition::NotRequested);
        } else if (gaps) {
            EXPECT_EQ(observer.count, 2u);
            observer.expect(1, ResourceKind::ApplicationZh, ResourceResult::Degraded, ResourceError::BadEntry);
            EXPECT_EQ(outcome.application.status, CatalogDisposition::InstalledWithGaps);
            EXPECT_EQ(outcome.application.error, ResourceError::BadEntry);
        } else {
            EXPECT_EQ(observer.count, 2u);
            observer.expect(1, ResourceKind::ApplicationZh, ResourceResult::Ok);
            expectCatalog(outcome.application, CatalogDisposition::Installed);
        }
    }

    int launches = 0;
    RecordingObserver observer;
    TranslationSession session;
};

QString lookup(const char* source, const char* comment)
{
    return QCoreApplication::translate(tray, source, comment);
}

QString menu(const char* comment)
{
    return lookup(openSource, comment).arg(QStringLiteral("MoteDeck"));
}

TEST(TranslationSession, ExactKeys)
{
    const QString english = QStringLiteral("Open MoteDeck");
    const auto expected = expectations();
    const auto missingAction = fixture("no-action");
    ASSERT_TRUE(missingAction);
    QTranslator unguarded;
    const auto& bytes = missingAction->bytes();
    ASSERT_TRUE(unguarded.load(reinterpret_cast<const uchar*>(bytes.constData()), bytes.size()));
    EXPECT_EQ(unguarded.translate(tray, openSource, action).arg(QStringLiteral("MoteDeck")), expected["default"]);
    const auto missingDefault = fixture("no-default");
    ASSERT_TRUE(missingDefault);
    const auto physical = ApplicationKeyIndex::build(*missingDefault, nullptr, 0);
    ASSERT_TRUE(physical);
    ASSERT_NE(physical->physicalComment(tray, openSource, nullptr), nullptr);
    EXPECT_EQ(physical->physicalComment(tray, openSource, action), nullptr);

    struct Variant {
        const char* name;
        bool hasDefault;
        bool hasAction;
    };
    for (const auto& entry : {Variant{"full", true, true}, Variant{"no-action", true, false},
             Variant{"no-default", false, true}}) {
        SCOPED_TRACE(entry.name);
        ASSERT_TRUE(fixture(entry.name));
        FixtureSession run(entry.name);
        ASSERT_TRUE(run.start());
        run.expectOutcome(false);
        EXPECT_EQ(menu(nullptr), chineseBuild && entry.hasDefault ? expected["default"] : english);
        EXPECT_EQ(menu(""), menu(nullptr));
        EXPECT_EQ(menu(action), chineseBuild && entry.hasAction ? expected["action"] : english);
        EXPECT_EQ(menu("unknown"), english);
        EXPECT_EQ(text::quitCompletely(), chineseBuild ? expected["quit"] : QStringLiteral("Quit completely"));
        run.session.stop();
        EXPECT_EQ(menu(nullptr), english);
        EXPECT_EQ(menu(action), english);
    }
}

TEST(TranslationSession, StrippedComment)
{
    const auto expected = expectations();
    struct Variant {
        const char* name;
        bool firstPresent;
        bool secondPresent;
        bool sameFirstPresent;
        bool sameSecondPresent;
        bool gaps;
    };
    for (const auto& entry : {Variant{"full", true, true, true, true, false},
             Variant{"no-first", false, true, false, false, true},
             Variant{"no-second", true, false, false, false, true},
             Variant{"explicit-sibling", true, true, false, true, false}}) {
        SCOPED_TRACE(entry.name);
        const auto catalog = fixture(entry.name);
        ASSERT_TRUE(catalog);
        const auto physical = ApplicationKeyIndex::build(*catalog, nullptr, 0);
        ASSERT_TRUE(physical);
        ASSERT_NE(physical->physicalComment(tray, pairSource, nullptr), nullptr);
        EXPECT_EQ(physical->physicalComment(tray, pairSource, first), nullptr);
        EXPECT_EQ(physical->physicalComment(tray, pairSource, second) != nullptr,
            entry.firstPresent && entry.secondPresent);
        EXPECT_EQ(physical->physicalComment(tray, sameSource, nullptr) != nullptr,
            entry.sameFirstPresent || entry.gaps);

        FixtureSession run(entry.name);
        ASSERT_TRUE(run.start());
        run.expectOutcome(entry.gaps);
        EXPECT_EQ(lookup(pairSource, first), chineseBuild && entry.firstPresent ? expected["first"] : QStringLiteral("Pair"));
        EXPECT_EQ(lookup(pairSource, second), chineseBuild && entry.secondPresent ? expected["second"] : QStringLiteral("Pair"));
        EXPECT_EQ(lookup(sameSource, first), chineseBuild && entry.sameFirstPresent ? expected["same"] : QStringLiteral("Same"));
        EXPECT_EQ(lookup(sameSource, second), chineseBuild && entry.sameSecondPresent ? expected["same"] : QStringLiteral("Same"));
        EXPECT_EQ(lookup(onlySource, "only-action"), chineseBuild ? expected["only"] : QStringLiteral("Only"));
        EXPECT_EQ(lookup(onlySource, nullptr), QStringLiteral("Only"));
        EXPECT_EQ(lookup(sameSource, nullptr), QStringLiteral("Same"));
        run.session.stop();
        EXPECT_EQ(lookup(sameSource, second), QStringLiteral("Same"));
    }
}

} // namespace
} // namespace motedeck::resources
