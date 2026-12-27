#include "fixture.h"

namespace motedeck::config::test {
namespace {

class MappingView : public DiskFixture {
protected:
    Snapshot edit(DocumentSet& source, const Snapshot& snapshot, std::vector<FieldChange> operations)
    {
        const auto result = prepare(snapshot, fields(snapshot, std::move(operations)));
        if (const auto* prepared = std::get_if<Prepared>(&result)) {
            roundTrip(source, *prepared);
        } else {
            ADD_FAILURE() << "Expected a mapping candidate";
        }
        return loaded(source);
    }
};

DocumentSet entitySource(std::string binding)
{
    DocumentSet source;
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}, {"launch_bridge_on_app_start", 1},
                                   {"diagnostic_trace_enabled", QJsonValue::Null}, {"close_behavior", "unsupported"},
                                   {"brand_icon_mode", 9}, {"openmexia_auto_connect", "true"}});
    source[FileKind::Bindings] = Present{std::move(binding)};
    return source;
}

TEST_F(MappingView, ChromecastDefaults)
{
    const auto source = entitySource(R"({"bindings":{"home":{"kind":"disabled"}}})");
    const auto snapshot = loaded(source);
    ASSERT_TRUE(snapshot.view().entityMapping);
    ASSERT_EQ(snapshot.view().entityMapping->buttons.size(), 14u);
    const std::array<std::pair<const char*, const char*>, 14> expected{{
        {"up", "arrow_up"}, {"left", "arrow_left"}, {"ok", "return"}, {"right", "arrow_right"},
        {"down", "arrow_down"}, {"back", "delete_backward"}, {"home", "show_desktop"},
        {"volume_mute", "system_volume_mute"}, {"youtube", "disabled"}, {"netflix", "disabled"},
        {"power", "escape"}, {"input_source", "disabled"}, {"volume_up", "system_volume_up"},
        {"volume_down", "system_volume_down"}
    }};
    for (const auto& entry : expected) {
        const auto& actual = cell(snapshot.view().profileTemplate, entry.first);
        const auto& entityValue = cell(*snapshot.view().entityMapping, entry.first);
        if (std::string_view(entry.second) == "disabled") {
            EXPECT_EQ(actual.actionState, ActionState::Disabled);
            EXPECT_EQ(entityValue.actionState, ActionState::Disabled);
        } else {
            expectOrdinary(actual, entry.second, Source::Default);
            if (std::string_view(entry.first) != "home") {
                expectOrdinary(entityValue, entry.second, Source::Default);
            }
        }
        EXPECT_EQ(cell(*snapshot.view().entityMapping, entry.first, Gesture::DoubleClick).actionState,
                  ActionState::Missing);
    }
    EXPECT_EQ(cell(*snapshot.view().entityMapping, "home").actionState, ActionState::Disabled);
    EXPECT_EQ(cell(*snapshot.view().entityMapping, "home").actionSource, Source::Stored);
    EXPECT_TRUE(snapshot.view().desktop.launchBridgeOnAppStart.value);
    EXPECT_EQ(snapshot.view().desktop.launchBridgeOnAppStart.source, Source::Stored);
    EXPECT_FALSE(snapshot.view().desktop.diagnosticTraceEnabled.value);
    EXPECT_FALSE(snapshot.view().desktop.openMexiaAutoConnect.value);
    EXPECT_EQ(snapshot.view().desktop.brandIconMode.value, 0);
    EXPECT_EQ(snapshot.view().desktop.closeBehavior.value, CloseBehavior::HideToTray);
    auto settings = document(source, FileKind::Settings);
    settings.insert("close_behavior", " quit ");
    auto updated = source;
    set(updated, FileKind::Settings, settings);
    EXPECT_EQ(loaded(updated).view().desktop.closeBehavior.value, CloseBehavior::Quit);
}

TEST_F(MappingView, EditOneGesture)
{
    auto input = seed(entitySource(R"({
        "bindings":{"ok":{"kind":"key_combo","keys":["ctrl","b"],"inject_mode":"winuhid"},
            "back":{"kind":"composite","steps":[{"kind":"key_combo","keys":["a","b"]},
                {"kind":"focus_input","focus_mode":"point","focus_point":[0.4,0.6]}]},
            "home":{"kind":"open_remote_mic"},
            "down":{"kind":"openmexia_device","device":"Synthetic device","op":"op","label":"Label"}},
        "secondary_bindings":{"ok":{"double_click":{"kind":"arrow_up"},"long_press":{"kind":"mouse_left_hold"}}},
        "display_notes":{"ok":{"single_click":"primary","double_click":"double","long_press":"long"},
            "youtube":{"single_click":"YT"},"netflix":{"single_click":"NF"},"input_source":{"single_click":"Input"}},
        "combo_bindings":{"retired":{"kind":"disabled"}},"physical_bindings":{"signature":123}})"));
    const auto original = document(input, FileKind::Bindings);
    auto snapshot = loaded(input);
    snapshot = edit(input, snapshot, {ClearAction{entity(Gesture::DoubleClick)}});
    const auto& mapping = *snapshot.view().entityMapping;
    expectOrdinary(cell(mapping, "ok"), "key_combo", Source::Stored);
    expectOrdinary(cell(mapping, "ok", Gesture::LongPress), "mouse_left_hold", Source::Stored);
    EXPECT_EQ(cell(mapping, "ok", Gesture::DoubleClick).actionState, ActionState::Missing);
    EXPECT_TRUE(cell(mapping, "ok", Gesture::DoubleClick).note == "double");
    snapshot = edit(input, snapshot, {SetNote{entity(Gesture::SingleClick), "changed"}});
    snapshot = edit(input, snapshot, {SetAction{entity(Gesture::SingleClick), action("arrow_right"), {}}});
    snapshot = edit(input, snapshot, {SetAction{entity(Gesture::LongPress), action("mouse_right_hold"), {}}});
    snapshot = edit(input, snapshot, {ClearNote{entity(Gesture::LongPress)}});
    const auto updated = document(input, FileKind::Bindings);
    for (const auto field : {"combo_bindings", "physical_bindings"}) {
        EXPECT_TRUE(updated.value(field) == original.value(field));
    }
    const auto oldBindings = original.value("bindings").toObject();
    const auto newBindings = updated.value("bindings").toObject();
    for (const auto key : {"back", "home", "down"}) {
        EXPECT_TRUE(newBindings.value(key) == oldBindings.value(key));
    }
    EXPECT_TRUE(newBindings.value("ok").toObject().value("inject_mode").toString() == "winuhid");
    const auto oldNotes = original.value("display_notes").toObject();
    const auto newNotes = updated.value("display_notes").toObject();
    for (const auto key : {"youtube", "netflix", "input_source"}) {
        EXPECT_TRUE(newNotes.value(key) == oldNotes.value(key));
    }
    EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok", Gesture::LongPress).noteState, NoteState::Missing);
}

TEST_F(MappingView, DamagedCells)
{
    auto input = seed(entitySource(R"({
        "bindings":{"ok":{"kind":"unsupported"}},
        "secondary_bindings":{"ok":null,"up":{"long_press":{"kind":"return","keys":3},
            "double_click":{"kind":"return"},"future_trigger":{"kind":"future"}}},
        "display_notes":{"ok":3,"up":{"single_click":[],"double_click":"Synthetic note"}}
    })"));
    auto snapshot = loaded(input);
    const auto& mapping = *snapshot.view().entityMapping;
    for (const auto gesture : {Gesture::SingleClick, Gesture::DoubleClick, Gesture::LongPress}) {
        const auto& damaged = cell(mapping, "ok", gesture);
        EXPECT_EQ(damaged.actionState, ActionState::Invalid);
        EXPECT_EQ(damaged.actionSource, Source::Stored);
        EXPECT_EQ(damaged.noteState, NoteState::Invalid);
        EXPECT_EQ(damaged.noteSource, Source::Stored);
        for (const FieldChange change : {FieldChange{SetAction{entity(gesture), action("return"), {}}},
            FieldChange{ClearAction{entity(gesture)}}, FieldChange{SetNote{entity(gesture), "replace"}},
            FieldChange{ClearNote{entity(gesture)}}}) {
            EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {change})), FileKind::Bindings,
                                Stage::Merge, Reason::ProtectedField));
        }
    }
    EXPECT_EQ(cell(mapping, "up", Gesture::SingleClick).noteState, NoteState::Invalid);
    EXPECT_EQ(cell(mapping, "up", Gesture::LongPress).actionState, ActionState::Invalid);
    expectOrdinary(cell(mapping, "up", Gesture::DoubleClick), "return", Source::Stored);
    snapshot = edit(input, snapshot, {ClearAction{entity(Gesture::DoubleClick, "up")}});
    const auto updated = document(input, FileKind::Bindings);
    const auto secondary = updated.value("secondary_bindings").toObject();
    EXPECT_TRUE(secondary.value("ok").isNull());
    EXPECT_TRUE(secondary.value("up").toObject().contains("future_trigger"));
    EXPECT_TRUE(secondary.value("up").toObject().contains("long_press"));
    EXPECT_FALSE(secondary.value("up").toObject().contains("double_click"));
    EXPECT_TRUE(updated.value("display_notes").toObject().value("up").toObject().value("single_click").isArray());

    auto futureOnly = seed(entitySource(R"({"secondary_bindings":{"up":{"double_click":{"kind":"return"},"future":17}}})"));
    auto future = loaded(futureOnly);
    future = edit(futureOnly, future, {ClearAction{entity(Gesture::DoubleClick, "up")}});
    EXPECT_EQ(document(futureOnly, FileKind::Bindings).value("secondary_bindings").toObject()
                  .value("up").toObject().value("future").toInt(), 17);
}

TEST_F(MappingView, LegacyChord)
{
    auto input = seed(entitySource(R"({"bindings":{"ok":{"kind":"key_combo","keys":["a","b"]},
        "up":{"kind":"key_combo","keys":["ctrl"]}}})"));
    const auto baseline = document(input, FileKind::Bindings).value("bindings");
    auto snapshot = loaded(input);
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").legacyOnly);
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "up").legacyOnly);
    snapshot = edit(input, snapshot, {SetNote{entity(Gesture::SingleClick), "Adjacent note"}});
    EXPECT_TRUE(document(input, FileKind::Bindings).value("bindings") == baseline);
    const auto& stored = cell(*snapshot.view().entityMapping, "ok");
    ASSERT_TRUE(stored.action && stored.action->keys);
    EXPECT_TRUE(*stored.action->keys == std::vector<std::string>({"a", "b"}));
}


TEST_F(MappingView, LegacyActionValues)
{
    DocumentSet base;
    set(base, FileKind::Settings, {{"remote_selection", selection(kA)}});
    const auto legacy = legacyActions();
    set(base, FileKind::Bindings, {{"bindings", legacy}});
    auto input = seed(base);
    const auto snapshot = loaded(input);
    expectLegacyActions(*snapshot.view().entityMapping);
    const auto updated = edit(input, snapshot, {SetNote{entity(Gesture::LongPress), "Adjacent"}});
    expectLegacyActions(*updated.view().entityMapping);
    EXPECT_TRUE(document(input, FileKind::Bindings)["bindings"] == legacy);
    for (const auto sample : invalidLegacyActions()) {
        auto bad = base;
        set(bad, FileKind::Bindings, {{"bindings", QJsonObject{{"ok", objectFromJson(sample)}}}});
        const auto rejected = loaded(bad);
        EXPECT_EQ(cell(*rejected.view().entityMapping, "ok").actionState, ActionState::Invalid);
        EXPECT_TRUE(isIssue(prepare(rejected, fields(rejected, {SetAction{entity(Gesture::SingleClick),
                            action("return"), {}}})), FileKind::Bindings, Stage::Merge, Reason::ProtectedField));
    }
}


TEST_F(MappingView, LegacyFloatTruth)
{
    for (const std::string token : {"1e-999", "-1e-400", "0.5", "5e-324", R"("1e-999")", "1e400"}) {
        const bool fallback = token == "1e-999" || token == "-1e-400";
        DocumentSet source;
        source[FileKind::Settings] = Present{std::string(R"({"remote_selection":)") + jsonBytes(selection(kA))
            + R"(,"launch_bridge_on_app_start":)" + token + R"(,"diagnostic_trace_enabled":)" + token + "}"};
        source[FileKind::Bindings] = Present{std::string(R"({"bindings":{"ok":{"kind":"focus_input","focus_mode":)")
            + token + R"(},"up":{"kind":"close_application","close_mode":)" + token + R"(,"target":"sample.exe"}}})"};
        const std::string library = std::string(R"({"schema_version":4,"profiles":[{"id":")") + kApp
            + R"(","name":"Sample","scope":"app","process":"sample.exe","hotkey":"","mapping":{)"
            + bytes(source, FileKind::Bindings).substr(1, bytes(source, FileKind::Bindings).size() - 2)
            + R"(,"secondary_bindings":{},"display_notes":{}}}],"applied":"automatic"})";
        const auto entitySnapshot = loaded(source);
        EXPECT_EQ(entitySnapshot.view().desktop.launchBridgeOnAppStart.value, !fallback);
        EXPECT_EQ(entitySnapshot.view().desktop.diagnosticTraceEnabled.value, !fallback);
        source[FileKind::Profiles] = Present{library};
        if (!fallback) {
            EXPECT_EQ(cell(*entitySnapshot.view().entityMapping, "ok").actionState, ActionState::Invalid);
            EXPECT_EQ(cell(*entitySnapshot.view().entityMapping, "up").actionState, ActionState::Invalid);
            EXPECT_TRUE(isIssue(decode(source, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
            continue;
        }
        auto input = seed(source);
        const auto snapshot = loaded(input);
        for (const auto* map : {&*snapshot.view().entityMapping, &snapshot.view().library.profiles.front().mapping}) {
            EXPECT_TRUE(cell(*map, "ok").action.value().focusMode == "auto");
            EXPECT_TRUE(cell(*map, "up").action.value().closeMode == "specified");
        }
        const auto result = prepare(snapshot, fields(snapshot, {SetDesktop{DesktopField::BrandIconMode, 1},
            SetNote{entity(Gesture::LongPress), "Adjacent"}, SetNote{app(Gesture::LongPress), "Adjacent"}}));
        ASSERT_TRUE(std::holds_alternative<Prepared>(result));
        const auto& candidate = std::get<Prepared>(result);
        ASSERT_EQ(candidate.candidates.size(), 3u);
        // Check the numeric lexemes without an independent double conversion.
        for (const auto& replacement : candidate.candidates) {
            EXPECT_TRUE(replacement.bytes.find(token) != std::string::npos);
            input[replacement.file] = Present{replacement.bytes};
            EXPECT_TRUE(bytes(source, replacement.file).find(token) != std::string::npos);
        }
        const auto reloaded = loaded(input);
        expectSameView(candidate.expectedView, reloaded.view());
    }
}

} // namespace
} // namespace motedeck::config::test
