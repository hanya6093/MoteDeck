#include "fixture.h"

#include <QJsonArray>

namespace motedeck::config::test {
namespace {

class LegacyDocuments : public DiskFixture {};

TEST_F(LegacyDocuments, MissingAndPresent)
{
    auto input = seed({});
    const auto defaults = loaded(input);
    EXPECT_FALSE(defaults.view().active);
    EXPECT_FALSE(defaults.view().entityMapping);
    EXPECT_TRUE(defaults.view().available.empty());
    EXPECT_FALSE(defaults.view().desktop.launchBridgeOnAppStart.value);
    EXPECT_FALSE(defaults.view().desktop.diagnosticTraceEnabled.value);
    EXPECT_FALSE(defaults.view().desktop.openMexiaAutoConnect.value);
    EXPECT_EQ(defaults.view().desktop.closeBehavior.value, CloseBehavior::HideToTray);
    EXPECT_EQ(defaults.view().desktop.brandIconMode.value, 0);
    EXPECT_TRUE(defaults.view().library.profiles.empty());
    EXPECT_TRUE(defaults.view().library.applied == "automatic");
    EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(defaults, fields(defaults))));
    const auto edit = SetDesktop{DesktopField::CloseBehavior, CloseBehavior::Quit};
    auto candidate = prepare(defaults, fields(defaults, {edit}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(candidate));
    roundTrip(input, std::get<Prepared>(candidate));
    EXPECT_TRUE(std::holds_alternative<Missing>(input[FileKind::Bindings]));
    EXPECT_TRUE(std::holds_alternative<Missing>(input[FileKind::Profiles]));

    for (const auto missing : kFiles) {
        for (const int version : {0, 1, 16, 18}) {
            SCOPED_TRACE(static_cast<int>(missing) * 100 + version);
            DocumentSet source;
            for (const auto file : {FileKind::Settings, FileKind::Bindings}) {
                if (file != missing) {
                    set(source, file, version ? QJsonObject{{"schema_version", version}} : QJsonObject{});
                }
            }
            if (missing != FileKind::Profiles) {
                set(source, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{}},
                                                  {"applied", "automatic"}});
            }
            const auto snapshot = loaded(source);
            EXPECT_FALSE(snapshot.view().active);
            EXPECT_TRUE(snapshot.view().library.profiles.empty());
            EXPECT_EQ(snapshot.view().desktop.closeBehavior.source, Source::Default);
            EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot, fields(snapshot))));
        }
    }
}

TEST_F(LegacyDocuments, LosslessRoundTrip)
{
    DocumentSet source;
    source[FileKind::Settings] = Present{"\xef\xbb\xbf"
        R"({"schema_version":16,"extension":{"label":"\u4ea7品","null":null,"empty":[],"big":9007199254740993,"float":1.00e-20},"close_behavior":"hide_to_tray"})"};
    source[FileKind::Bindings] = Present{"\xef\xbb\xbf{}"};
    auto input = seed(source);
    const auto original = document(input, FileKind::Settings);
    const auto snapshot = loaded(input);
    const auto noChange = prepare(snapshot, fields(snapshot, {SetDesktop{DesktopField::CloseBehavior,
                                                                        CloseBehavior::HideToTray}}));
    EXPECT_TRUE(std::holds_alternative<NoChange>(noChange));
    const auto candidate = prepare(snapshot, fields(snapshot, {SetDesktop{DesktopField::CloseBehavior,
                                                                          CloseBehavior::Quit}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(candidate));
    EXPECT_EQ(std::get<Prepared>(candidate).candidates.size(), 1u);
    roundTrip(input, std::get<Prepared>(candidate));
    const auto restored = document(input, FileKind::Settings);
    EXPECT_TRUE(restored.value("extension") == original.value("extension"));
    EXPECT_EQ(restored.value("schema_version").toInt(), 18);
    EXPECT_TRUE(restored.value("close_behavior").toString() == "quit");
    const auto& result = bytes(input, FileKind::Settings);
    EXPECT_TRUE(result.compare(0, 3, "\xef\xbb\xbf") == 0);
    EXPECT_TRUE(result.find(R"("big":9007199254740993)") != std::string::npos);
    EXPECT_TRUE(result.find(R"("float":1.00e-20)") != std::string::npos);
    EXPECT_TRUE(result.find(R"("label":"\u4ea7品")") != std::string::npos);
    EXPECT_TRUE(unchanged(input[FileKind::Bindings], source[FileKind::Bindings]));
}

TEST(EntityKey, LegacyVectors)
{
    struct Vector {
        const char* grouped;
        const char* compact;
        const char* expected;
    };
    const Vector samples[] = {
        {"{00112233-4455-6677-8899-AABBCCDDEEFF}", "00112233445566778899aabbccddeeff",
         "c45dd6a354d1df4361ddd7e54f457a18f0d00b5e71d56b281f3de7852496f0ce"},
        {kContainerA, "11111111111141118111111111111111", kA},
        {kContainerB, "22222222222242228222222222222222", kB},
    };
    for (const auto& sample : samples) {
        const auto grouped = entityKeyFromContainer(sample.grouped);
        const auto compact = entityKeyFromContainer(sample.compact);
        ASSERT_TRUE(std::holds_alternative<config::EntityKey>(grouped));
        ASSERT_TRUE(std::holds_alternative<config::EntityKey>(compact));
        EXPECT_TRUE(std::get<config::EntityKey>(grouped).text == sample.expected);
        EXPECT_TRUE(std::get<config::EntityKey>(grouped) == std::get<config::EntityKey>(compact));
        EXPECT_TRUE(std::holds_alternative<config::EntityKey>(parseEntityKey(sample.expected)));
    }
    EXPECT_FALSE(std::get<config::EntityKey>(entityKeyFromContainer(kContainerA))
                 == std::get<config::EntityKey>(entityKeyFromContainer(kContainerB)));
    for (const auto invalid : {"", "{00112233-4455-6677-8899-aabbccddeeff", "00112233:4455-6677-8899-aabbccddeeff",
                               "00112233-4455-6677-8899-aabbccddee",
                               "00000000-0000-0000-0000-000000000000", "00000000-0000-0000-0000-000000000001"}) {
        const auto value = entityKeyFromContainer(invalid);
        ASSERT_TRUE(std::holds_alternative<Issue>(value));
        const auto issue = std::get<Issue>(value);
        EXPECT_FALSE(issue.file);
        EXPECT_EQ(issue.stage, Stage::Validate);
        EXPECT_EQ(issue.reason, Reason::InvalidContainer);
    }
    for (const auto& invalid : {std::string(64, 'A'), std::string(63, 'a'), std::string(65, 'a')}) {
        const auto result = parseEntityKey(invalid);
        ASSERT_TRUE(std::holds_alternative<Issue>(result));
        EXPECT_EQ(std::get<Issue>(result).stage, Stage::Validate);
        EXPECT_EQ(std::get<Issue>(result).reason, Reason::InvalidSelection);
    }
}

TEST(EntityKey, ExplicitProfile)
{
    DocumentSet source;
    auto selected = selection(kSimulation, true, true);
    auto rows = selected["devices"].toArray();
    rows.append(QJsonObject{{"key", kSimulation}, {"profile", kProfile}});
    selected.insert("devices", rows);
    set(source, FileKind::Settings, {{"remote_selection", selected}, {"selected_device_profile", "other-model"}});
    for (const auto unsupported : {"", "Chromecast Remote", "Google TV Remote", "other-model"}) {
        EXPECT_TRUE(isIssue(decode(source, unsupported), std::nullopt, Stage::Validate, Reason::ProfileMismatch));
    }
    const auto snapshot = loaded(source);
    EXPECT_EQ(snapshot.view().available.size(), 2u);
    EXPECT_FALSE(snapshot.view().active);
    EXPECT_TRUE(isIssue(prepare(snapshot, choose(snapshot, kSimulation)), FileKind::Settings,
                        Stage::Merge, Reason::InvalidSelection));
    EXPECT_TRUE(isIssue(prepare(snapshot, choose(snapshot, kOther)), FileKind::Settings,
                        Stage::Merge, Reason::ProfileMismatch));
    const auto candidate = prepare(snapshot, choose(snapshot, kA));
    ASSERT_TRUE(std::holds_alternative<Prepared>(candidate));
    const auto& files = std::get<Prepared>(candidate).candidates;
    DocumentSet replaced = source;
    for (const auto& item : files) {
        replaced[item.file] = Present{item.bytes};
    }
    EXPECT_TRUE(document(replaced, FileKind::Settings).value("remote_selection").toObject().value("devices") == rows);
}


TEST_F(LegacyDocuments, SlotBomRoundTrip)
{
    for (const bool bom : {false, true}) {
        DocumentSet base;
        set(base, FileKind::Settings, {{"remote_selection", selection(kA)}});
        set(base, FileKind::Bindings, {{"bindings", QJsonObject{}}});
        set(base, FileKind::Profiles, library(6));
        if (bom) {
            for (const auto file : kFiles) {
                std::get<Present>(base[file]).bytes.insert(0, "\xef\xbb\xbf");
            }
        }
        const std::array<FieldChange, 3> edits{
            SetDesktop{DesktopField::BrandIconMode, 1}, SetNote{entity(Gesture::SingleClick), "Entity"},
            SetNote{app(Gesture::SingleClick), "Application"}};
        for (std::size_t index = 0; index < kFiles.size(); ++index) {
            auto input = seed(base);
            const auto snapshot = loaded(input);
            const auto result = prepare(snapshot, fields(snapshot, {edits[index]}));
            ASSERT_TRUE(std::holds_alternative<Prepared>(result));
            const auto& prepared = std::get<Prepared>(result);
            ASSERT_EQ(prepared.candidates.size(), 1u);
            EXPECT_EQ(prepared.candidates.front().file, kFiles[index]);
            roundTrip(input, prepared);
            const auto& candidate = bytes(input, kFiles[index]);
            EXPECT_EQ(candidate.compare(0, 3, "\xef\xbb\xbf") == 0, bom);
            EXPECT_TRUE(candidate.compare(bom ? 3 : 0, 3, "\xef\xbb\xbf") != 0);
        }
    }
    auto input = seed({});
    const auto snapshot = loaded(input);
    const auto result = prepare(snapshot, choose(snapshot, kA));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    for (const auto file : {FileKind::Settings, FileKind::Bindings}) {
        EXPECT_TRUE(bytes(input, file).compare(0, 3, "\xef\xbb\xbf") != 0);
    }
}

} // namespace
} // namespace motedeck::config::test
