#include "fixture.h"

#include <QJsonArray>

namespace motedeck::config::test {
namespace {

class ProfileLibrary : public DiskFixture {};

QJsonObject map(const QJsonObject& main = {}, const QJsonObject& secondary = {}, const QJsonObject& notes = {})
{
    return {{"bindings", main}, {"secondary_bindings", secondary}, {"display_notes", notes}};
}

DocumentSet twoEntities(int version)
{
    DocumentSet source;
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}});
    source[FileKind::Bindings] = Present{std::string(R"({"remote_settings":{"schema":1,"unassigned":{},"records":{")")
        + kA + R"(":{"bindings":{"ok":{"kind":"arrow_right"}},"secondary_bindings":{"ok":{"long_press":{"kind":"return"}}}},")"
        + kB + R"(":{"bindings":{"ok":{"kind":"arrow_left"}}}}}})"};
    const auto secondary = QJsonObject{{"ok", QJsonObject{{"long_press", QJsonObject{{"kind", "disabled"}}}}}};
    const auto notes = QJsonObject{{"ok", QJsonObject{{"double_click", "Application note"}}}};
    set(source, FileKind::Profiles, library(version, map({}, secondary, notes)));
    return source;
}

const ProfileView& appView(const Snapshot& snapshot)
{
    return snapshot.view().library.profiles.back();
}

void assertApplicationOverlay(const Snapshot& snapshot, const char* globalKind)
{
    const auto& overlay = appView(snapshot);
    EXPECT_EQ(overlay.scope, ProfileScope::Application);
    const auto& global = *snapshot.view().entityMapping;
    EXPECT_EQ(cell(overlay.mapping, "ok").actionSource, Source::Absent);
    expectOrdinary(overlay.effectiveCell(global, {"ok"}, Gesture::SingleClick), globalKind, Source::Stored);
    EXPECT_EQ(overlay.effectiveCell(global, {"ok"}, Gesture::LongPress).actionState, ActionState::Disabled);
    EXPECT_EQ(overlay.effectiveCell(global, {"ok"}, Gesture::LongPress).actionSource, Source::Stored);
    EXPECT_TRUE(overlay.effectiveCell(global, {"ok"}, Gesture::DoubleClick).note == "Application note");
}

TEST_F(ProfileLibrary, VersionsAndScope)
{
    for (const int version : {4, 5, 6}) {
        for (const auto marker : {"automatic", kApp}) {
            SCOPED_TRACE(version);
            auto sample = twoEntities(version);
            auto initial = document(sample, FileKind::Profiles);
            initial.insert("applied", marker);
            set(sample, FileKind::Profiles, initial);
            auto input = seed(sample);
            const auto oldLibrary = document(input, FileKind::Profiles);
            const auto snapshot = loaded(input);
            ASSERT_EQ(snapshot.view().library.profiles.size(), 2u);
            EXPECT_EQ(snapshot.view().library.profiles[0].scope, ProfileScope::Global);
            EXPECT_TRUE(snapshot.view().library.profiles[0].id.text == kGlobal);
            EXPECT_TRUE(snapshot.view().library.applied == marker);
            EXPECT_TRUE(appView(snapshot).process == "sample.exe");
            assertApplicationOverlay(snapshot, "arrow_right");
            EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot, fields(snapshot))));
            const auto result = prepare(snapshot, fields(snapshot, {SetNote{app(Gesture::DoubleClick), "Edited note"}}));
            ASSERT_TRUE(std::holds_alternative<Prepared>(result));
            roundTrip(input, std::get<Prepared>(result));
            const auto saved = document(input, FileKind::Profiles);
            const auto rows = saved.value("profiles").toArray();
            ASSERT_EQ(rows.size(), 2);
            EXPECT_EQ(saved.value("schema_version").toInt(), 6);
            EXPECT_TRUE(oldLibrary.value("applied") == saved.value("applied"));
            for (const auto& row : rows) {
                EXPECT_TRUE(row.toObject().value("voice_input_source").toString() == "remote");
                EXPECT_TRUE(row.toObject().value("voice_keys").isArray());
                EXPECT_TRUE(row.toObject().value("voice_local_input_device").toString()
                            == (version == 4 ? "" : "Synthetic device note"));
            }
            auto appMapping = rows.at(1).toObject().value("mapping").toObject();
            EXPECT_TRUE(appMapping.value("bindings").toObject().isEmpty());
            EXPECT_FALSE(appMapping.contains("combo_bindings"));
            EXPECT_FALSE(appMapping.contains("physical_bindings"));
            appMapping.insert("display_notes", oldLibrary.value("profiles").toArray().at(1).toObject()
                                                           .value("mapping").toObject().value("display_notes"));
            EXPECT_TRUE(appMapping == oldLibrary.value("profiles").toArray().at(1).toObject().value("mapping").toObject());
            const auto beforeRows = oldLibrary.value("profiles").toArray();
            for (int index = 0; index < rows.size(); ++index) {
                auto expected = beforeRows.at(index).toObject();
                if (version == 4) {
                    expected.insert("voice_input_source", "remote");
                    expected.insert("voice_local_input_device", "");
                }
                if (version < 6) {
                    expected.insert("voice_keys", QJsonArray{});
                }
                auto actual = rows.at(index).toObject();
                if (index == 1) {
                    actual.insert("mapping", appMapping);
                }
                EXPECT_TRUE(actual == expected);
            }
        }
    }
}

TEST_F(ProfileLibrary, SharedSparseMapping)
{
    auto input = seed(twoEntities(6));
    auto snapshot = loaded(input);
    assertApplicationOverlay(snapshot, "arrow_right");
    const auto switching = prepare(snapshot, choose(snapshot, kB));
    ASSERT_TRUE(std::holds_alternative<Prepared>(switching));
    for (const auto& candidate : std::get<Prepared>(switching).candidates) {
        EXPECT_NE(candidate.file, FileKind::Profiles);
    }
    roundTrip(input, std::get<Prepared>(switching));
    snapshot = loaded(input);
    assertApplicationOverlay(snapshot, "arrow_left");
}

TEST_F(ProfileLibrary, ChordContexts)
{
    struct ChordCase {
        std::initializer_list<const char*> keys;
        const char* switchText;
        bool mapping;
        bool hotkey;
    };
    const ChordCase cases[] = {
        {{"ctrl", "a"}, "ctrl+a", true, true},
        {{"win"}, "win", true, true},
        {{"ralt"}, "ralt", true, true},
        {{"lctrl", "win"}, "lctrl+win", true, true},
        {{"ctrl", "ctrl", "a"}, "ctrl+ctrl+a", true, true},
        {{"vk_a2", "win"}, "vk_a2+win", true, true},
        {{"a", "b"}, "a+b", false, true},
        {{"ctrl", "a", "a"}, "ctrl+a+a", false, true},
        {{"ctrl"}, "ctrl", false, true},
        {{"ctrl", "alt", "delete"}, "ctrl+alt+delete", false, true},
        {{"left_ctrl", "ralt", "vk_2e"}, "left_ctrl+ralt+vk_2e", false, true},
        {{"ctrl", "vk_00"}, "ctrl+vk_00", false, false},
        {{"ctrl", "numpad_left"}, "ctrl+numpad_left", false, false},
        {{"unknown-key"}, "unknown-key", false, false},
    };
    int index = 0;
    for (const auto& item : cases) {
        SCOPED_TRACE(index++);
        QJsonArray keys;
        for (const auto key : item.keys) {
            keys.append(key);
        }
        const QJsonObject binding{{"kind", "key_combo"}, {"keys", keys}};
        for (const auto gesture : {"single_click", "double_click", "long_press"}) {
            const auto mapping = std::string_view(gesture) == "single_click" ? map({{"ok", binding}})
                : map({}, {{"ok", QJsonObject{{gesture, binding}}}});
            DocumentSet source;
            set(source, FileKind::Profiles, library(6, mapping, false));
            const auto result = decode(source, kProfile);
            EXPECT_EQ(std::holds_alternative<Snapshot>(result), item.mapping);
            DocumentSet entityInput;
            set(entityInput, FileKind::Settings, {{"remote_selection", selection(kA)}});
            set(entityInput, FileKind::Bindings, mapping);
            const auto baseline = loaded(entityInput);
            const auto trigger = std::string_view(gesture) == "single_click" ? Gesture::SingleClick
                : (std::string_view(gesture) == "double_click" ? Gesture::DoubleClick : Gesture::LongPress);
            const auto& stored = cell(*baseline.view().entityMapping, "ok", trigger);
            EXPECT_EQ(stored.legacyOnly, !item.mapping);
            ASSERT_TRUE(stored.action && stored.action->keys);
            std::vector<std::string> tokens(item.keys.begin(), item.keys.end());
            EXPECT_TRUE(stored.action->keys == tokens);
            if (!item.mapping) {
                EXPECT_TRUE(isIssue(result, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
            }
        }
        auto row = profileRow(kApp, false, 6);
        row.insert("hotkey", item.switchText);
        DocumentSet source;
        set(source, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{row}}, {"applied", kApp}});
        EXPECT_EQ(std::holds_alternative<Snapshot>(decode(source, kProfile)), item.hotkey);
    }
    DocumentSet source;
    const QJsonArray steps{QJsonObject{{"kind", "key_combo"}, {"keys", QJsonArray{"a", "b"}}},
        QJsonObject{{"kind", "focus_input"}, {"focus_mode", "shortcut"}, {"focus_keys", QJsonArray{"a", "b"}}}};
    set(source, FileKind::Profiles, library(6, map({{"ok", QJsonObject{{"kind", "composite"}, {"steps", steps}}}})));
    const auto snapshot = loaded(source);
    const auto& value = cell(appView(snapshot).mapping, "ok");
    ASSERT_TRUE(value.action && value.action->steps);
    ASSERT_EQ(value.action->steps->size(), 2u);
    EXPECT_TRUE(value.action->steps->at(0).keys == std::vector<std::string>({"a", "b"}));
    EXPECT_TRUE(value.action->steps->at(1).focusKeys == std::vector<std::string>({"a", "b"}));
}

TEST_F(ProfileLibrary, DisableAndClear)
{
    auto source = twoEntities(6);
    set(source, FileKind::Profiles, library(6, map({{"ok", QJsonObject{{"kind", "arrow_right"}}}})));
    auto input = seed(source);
    auto snapshot = loaded(input);
    auto result = prepare(snapshot, fields(snapshot, {SetAction{app(Gesture::LongPress), action("disabled"), {}}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    snapshot = loaded(input);
    EXPECT_EQ(appView(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::LongPress).actionState,
              ActionState::Disabled);
    result = prepare(snapshot, fields(snapshot, {ClearAction{app(Gesture::LongPress)}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    snapshot = loaded(input);
    expectOrdinary(appView(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::LongPress),
                   "return", Source::Stored);
    expectOrdinary(cell(appView(snapshot).mapping, "ok"), "arrow_right", Source::Stored);
    EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {ClearAction{app(Gesture::SingleClick, "ok", kGlobal)}})),
                        FileKind::Profiles, Stage::Merge, Reason::InvalidChange));
}


TEST_F(ProfileLibrary, LegacyActionValues)
{
    auto base = twoEntities(6);
    const auto legacy = legacyActions();
    set(base, FileKind::Profiles, library(6, map(legacy), false));
    auto input = seed(base);
    const auto snapshot = loaded(input);
    expectLegacyActions(appView(snapshot).mapping);
    const auto result = prepare(snapshot, fields(snapshot, {SetNote{app(Gesture::LongPress), "Adjacent"}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    EXPECT_TRUE(document(input, FileKind::Profiles)["profiles"].toArray().first().toObject()
                .value("mapping").toObject().value("bindings") == legacy);
    for (const auto sample : invalidLegacyActions()) {
        set(base, FileKind::Profiles, library(6, map({{"ok", objectFromJson(sample)}}), false));
        EXPECT_TRUE(isIssue(decode(base, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
}

TEST_F(ProfileLibrary, ProfileText)
{
    auto base = twoEntities(6);
    auto row = profileRow(kApp, false, 6);
    row.insert("process", "\tsample.exe\n");
    set(base, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{row}}, {"applied", kApp}});
    auto input = seed(base);
    const auto snapshot = loaded(input);
    EXPECT_TRUE(appView(snapshot).process == "sample.exe");
    const auto edit = prepare(snapshot, fields(snapshot, {SetNote{app(Gesture::LongPress), "Adjacent"}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(edit));
    roundTrip(input, std::get<Prepared>(edit));
    EXPECT_TRUE(document(input, FileKind::Profiles)["profiles"].toArray().first().toObject().value("process")
                == row.value("process"));
    auto badProcess = row;
    badProcess.insert("process", "sample\n.exe");
    auto blank = row;
    blank.insert("process", " \t ");
    auto badName = row;
    badName.insert("name", "\tSample");
    auto duplicate = profileRow(kGlobal, false, 6);
    duplicate.insert("name", "Another");
    duplicate.insert("process", " SAMPLE.exe ");
    for (const auto& list : {QJsonArray{badProcess}, QJsonArray{blank}, QJsonArray{badName}, QJsonArray{row, duplicate}}) {
        set(base, FileKind::Profiles, {{"schema_version", 6}, {"profiles", list}, {"applied", "automatic"}});
        EXPECT_TRUE(isIssue(decode(base, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
}


TEST_F(ProfileLibrary, UnicodeIdentity)
{
    const auto raw = [](const char* nameA, const char* nameB, const char* processA, const char* processB) {
        const std::string map = R"({"bindings":{},"secondary_bindings":{},"display_notes":{}})";
        return std::string(R"({"schema_version":4,"profiles":[{"id":")") + kApp + R"(","name":")" + nameA
            + R"(","scope":"app","process":")" + processA + R"(","hotkey":"","mapping":)" + map
            + R"(},{"id":")" + kGlobal + R"(","name":")" + nameB + R"(","scope":"app","process":")"
            + processB + R"(","hotkey":"","mapping":)" + map + R"(}],"applied":"automatic"})";
    };
    for (const auto& text : {raw("Straße", "STRASSE", "a.exe", "b.exe"),
                             raw("A", "B", "straße.exe", "strasse.exe"),
                             raw("Ა", "ა", "a.exe", "b.exe")}) {
        auto input = twoEntities(6);
        input[FileKind::Profiles] = Present{text};
        EXPECT_TRUE(isIssue(decode(input, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
    for (const bool bom : {false, true}) {
        auto input = twoEntities(6);
        const auto text = raw("Sample", R"(\uFEFFSample)", "sample.exe", "\xef\xbb\xbf" "sample.exe");
        input[FileKind::Profiles] = Present{(bom ? std::string("\xef\xbb\xbf") : std::string{}) + text};
        input = seed(input);
        const auto snapshot = loaded(input);
        const auto& rows = snapshot.view().library.profiles;
        ASSERT_EQ(rows.size(), 2u);
        EXPECT_TRUE(rows[0].name == "Sample" && rows[1].name == "\xef\xbb\xbf" "Sample");
        EXPECT_TRUE(rows[0].process == "sample.exe" && rows[1].process == "\xef\xbb\xbf" "sample.exe");
        const auto result = prepare(snapshot, fields(snapshot, {SetNote{app(Gesture::LongPress), "Adjacent"}}));
        ASSERT_TRUE(std::holds_alternative<Prepared>(result));
        roundTrip(input, std::get<Prepared>(result));
        const auto& candidate = bytes(input, FileKind::Profiles);
        EXPECT_EQ(candidate.compare(0, 3, "\xef\xbb\xbf") == 0, bom);
        EXPECT_TRUE(candidate.find(R"("name":"\uFEFFSample")") != std::string::npos);
        EXPECT_TRUE(candidate.find("\"process\":\"\xef\xbb\xbf" "sample.exe\"") != std::string::npos);
    }
    auto input = twoEntities(6);
    input[FileKind::Profiles] = Present{raw("é", R"(e\u0301)", "é.exe", R"(e\u0301.exe)")};
    EXPECT_TRUE(std::holds_alternative<Snapshot>(decode(input, kProfile)));
}

} // namespace
} // namespace motedeck::config::test
