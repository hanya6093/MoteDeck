#include "fixture.h"

#include <QJsonArray>

namespace motedeck::config::test {
namespace {

class VoiceDeferred : public DiskFixture {
protected:
    Snapshot apply(DocumentSet& source, const Snapshot& snapshot, std::vector<FieldChange> edits)
    {
        const auto result = prepare(snapshot, fields(snapshot, std::move(edits)));
        if (const auto* candidate = std::get_if<Prepared>(&result)) {
            roundTrip(source, *candidate);
        } else {
            ADD_FAILURE() << "Expected a synthetic voice-preserving candidate";
        }
        return loaded(source);
    }
};

QJsonObject voiceKey(int id, bool enabled)
{
    return {{"id", id}, {"name", "Synthetic slot"}, {"hotkey", ""}, {"source", "remote"},
            {"device", "Synthetic endpoint"}, {"enabled", enabled}, {"plugin", "sample.plugin"}};
}

QJsonObject libraryMapping(const QJsonObject& main = {}, const QJsonObject& secondary = {},
                           const QJsonObject& notes = {})
{
    return {{"bindings", main}, {"secondary_bindings", secondary}, {"display_notes", notes}};
}

DocumentSet voiceDocuments(bool storedAppAction)
{
    DocumentSet source;
    const QJsonObject perDevice{{"output_endpoint_name", "Endpoint A"}, {"voice_hotkey", "synthetic A"},
                                {"voice_hotkeys", QJsonObject{{"1", "Synthetic shortcut"}}}};
    const QJsonObject unassigned{{"voice_trigger_mode", "old"}, {"voice_hotkeys", QJsonObject{{"2", "synthetic"}}}};
    const QJsonObject retired{{"gain_db", 2.5}, {"voice_hotkey", "Retired"}, {"remote_recording_limit_seconds", 180}};
    const QJsonObject wrapper{{"schema", 1}, {"records", QJsonObject{{kA, perDevice}, {kRetired, retired}}},
                              {"unassigned", unassigned}};
    auto adjustable = voiceKey(2, true);
    adjustable.insert("badge_text", "S");
    adjustable.insert("gain_steps", 2);
    adjustable.insert("plugin_mode", "alternative");
    const QJsonArray voiceKeys{voiceKey(99, false), adjustable};
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}, {"remote_settings", wrapper},
                                   {"voice_keys", voiceKeys}, {"voice_mode_switch", true}});
    const QJsonObject mainA{
        {"ok", QJsonObject{{"kind", "voice_hold_2"}, {"keys", QJsonArray{"error"}}}},
        {"up", QJsonObject{{"kind", "voice"}}}, {"down", QJsonObject{{"kind", "voice_toggle"}}},
        {"left", QJsonObject{{"kind", "voice_hold"}}}, {"right", QJsonObject{{"kind", "voice_hold_99"}}},
        {"back", QJsonObject{{"kind", "voice_mode_cycle"}}}, {"mic", QJsonObject{{"kind", "return"}}}};
    const QJsonObject notesA{{"ok", QJsonObject{{"single_click", "Voice note"}}}};
    const QJsonObject longPress{{"long_press", QJsonObject{{"kind", "return"}}}};
    const QJsonObject rowA{{"bindings", mainA}, {"display_notes", notesA},
                           {"secondary_bindings", QJsonObject{{"ok", longPress}}}};
    const QJsonObject mainB{{"ok", QJsonObject{{"kind", "arrow_left"}}}};
    const QJsonObject rowB{{"bindings", mainB}};
    const QJsonObject retiredMain{{"ok", QJsonObject{{"kind", "voice_hold_99"}}}};
    const QJsonObject retiredRow{{"bindings", retiredMain}};
    const QJsonObject unassignedMain{{"mic", QJsonObject{{"kind", "voice_hold"}}}};
    const QJsonObject unassignedRow{{"bindings", unassignedMain}};
    const QJsonObject bindingRows{{kA, rowA}, {kB, rowB}, {kRetired, retiredRow}};
    const QJsonObject bindings{{"schema", 1}, {"records", bindingRows}, {"unassigned", unassignedRow}};
    set(source, FileKind::Bindings, {{"remote_settings", bindings}});
    auto application = profileRow(kApp, false, 6);
    application.insert("voice_keys", voiceKeys);
    auto main = QJsonObject{};
    auto secondary = QJsonObject{};
    if (storedAppAction) {
        main.insert("ok", QJsonObject{{"kind", "voice_hold"}});
        secondary.insert("ok", QJsonObject{{"long_press", QJsonObject{{"kind", "arrow_right"}}},
                                           {"double_click", QJsonObject{{"kind", "voice_mode_cycle"}}}});
    }
    application.insert("mapping", libraryMapping(main, secondary));
    set(source, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{application}}, {"applied", kApp}});
    return source;
}

const ProfileView& application(const Snapshot& view)
{
    return view.view().library.profiles.front();
}

TEST_F(VoiceDeferred, ProtectedRoundTrip)
{
    const auto original = voiceDocuments(true);
    auto input = seed(original);
    auto snapshot = loaded(input);
    for (const auto key : {"ok", "up", "down", "left", "right", "back"}) {
        const auto& locked = cell(*snapshot.view().entityMapping, key);
        EXPECT_EQ(locked.actionState, ActionState::VoiceReserved);
        EXPECT_EQ(locked.actionSource, Source::Stored);
        EXPECT_FALSE(locked.action);
    }
    EXPECT_EQ(cell(application(snapshot).mapping, "ok").actionState, ActionState::VoiceReserved);
    EXPECT_EQ(cell(application(snapshot).mapping, "ok", Gesture::DoubleClick).actionState, ActionState::VoiceReserved);
    snapshot = apply(input, snapshot, {SetDesktop{DesktopField::CloseBehavior, CloseBehavior::Quit},
        SetAction{entity(Gesture::LongPress), action("mouse_right_hold"), {}},
        SetNote{app(Gesture::LongPress), "Ordinary note"}});
    const auto selected = prepare(snapshot, choose(snapshot, kB));
    ASSERT_TRUE(std::holds_alternative<Prepared>(selected));
    roundTrip(input, std::get<Prepared>(selected));
    const auto oldSettings = document(original, FileKind::Settings);
    const auto newSettings = document(input, FileKind::Settings);
    EXPECT_TRUE(oldSettings.value("voice_keys") == newSettings.value("voice_keys"));
    EXPECT_TRUE(oldSettings.value("voice_mode_switch") == newSettings.value("voice_mode_switch"));
    const auto newWrapper = newSettings.value("remote_settings").toObject();
    const auto oldWrapper = oldSettings.value("remote_settings").toObject();
    EXPECT_TRUE(newWrapper.value("unassigned") == oldWrapper.value("unassigned"));
    for (const auto key : {kA, kRetired}) {
        EXPECT_TRUE(newWrapper.value("records").toObject().value(key) == oldWrapper.value("records").toObject().value(key));
    }
    const auto oldBindings = document(original, FileKind::Bindings).value("remote_settings").toObject();
    const auto newBindings = document(input, FileKind::Bindings).value("remote_settings").toObject();
    EXPECT_TRUE(newBindings.value("unassigned") == oldBindings.value("unassigned"));
    const auto oldRows = oldBindings.value("records").toObject();
    const auto newRows = newBindings.value("records").toObject();
    EXPECT_TRUE(newRows.value(kRetired) == oldRows.value(kRetired));
    EXPECT_TRUE(newRows.value(kA).toObject().value("bindings") == oldRows.value(kA).toObject().value("bindings"));
    EXPECT_TRUE(newRows.value(kA).toObject().value("display_notes") == oldRows.value(kA).toObject().value("display_notes"));
    const auto oldProfile = document(original, FileKind::Profiles).value("profiles").toArray().at(0).toObject();
    const auto newProfile = document(input, FileKind::Profiles).value("profiles").toArray().at(0).toObject();
    EXPECT_TRUE(newProfile.value("voice_keys") == oldProfile.value("voice_keys"));
    EXPECT_TRUE(newProfile.value("voice_local_input_device") == oldProfile.value("voice_local_input_device"));
    EXPECT_TRUE(newProfile.value("mapping").toObject().value("bindings")
                == oldProfile.value("mapping").toObject().value("bindings"));

    const auto before = loaded(original);
    for (const auto& target : {entity(Gesture::SingleClick), entity(Gesture::DoubleClick, "mic"),
                               app(Gesture::SingleClick), app(Gesture::DoubleClick)}) {
        const auto file = std::holds_alternative<ProfileUuid>(target.owner) ? FileKind::Profiles : FileKind::Bindings;
        for (const FieldChange change : {FieldChange{SetAction{target, action("return"), {}}},
            FieldChange{ClearAction{target}}, FieldChange{SetNote{target, "rewrite"}}, FieldChange{ClearNote{target}}}) {
            EXPECT_TRUE(isIssue(prepare(before, fields(before, {change})), file, Stage::Merge, Reason::ProtectedField));
        }
    }
    auto composite = action("composite");
    composite.steps = std::vector<ActionData>{action("return"), action("voice_hold_2")};
    EXPECT_TRUE(isIssue(prepare(before, fields(before, {SetAction{entity(Gesture::LongPress), composite, {}}})),
                        FileKind::Bindings, Stage::Merge, Reason::InvalidChange));
    EXPECT_TRUE(isIssue(prepare(before, fields(before, {SetAction{entity(Gesture::LongPress), action("voice"), {}}})),
                        FileKind::Bindings, Stage::Merge, Reason::ProtectedField));
}

TEST_F(VoiceDeferred, MixedGestures)
{
    auto input = seed(voiceDocuments(true));
    auto snapshot = loaded(input);
    const auto before = input;
    const std::vector<FieldChange> valid{SetDesktop{DesktopField::CloseBehavior, CloseBehavior::Quit},
                                        SetNote{entity(Gesture::LongPress), "Independent note"}};
    for (const FieldChange forbidden : {FieldChange{ClearNote{entity(Gesture::SingleClick)}},
        FieldChange{SetAction{app(Gesture::SingleClick), action("return"), {}}}}) {
        auto batch = valid;
        batch.push_back(forbidden);
        const auto file = std::holds_alternative<ClearNote>(forbidden) ? FileKind::Bindings : FileKind::Profiles;
        EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, batch)), file, Stage::Merge, Reason::ProtectedField));
        for (const auto slot : kFiles) {
            EXPECT_TRUE(unchanged(before[slot], input[slot]));
        }
        EXPECT_EQ(snapshot.view().desktop.closeBehavior.value, CloseBehavior::HideToTray);
    }
    snapshot = apply(input, snapshot, valid);
    EXPECT_EQ(snapshot.view().desktop.closeBehavior.value, CloseBehavior::Quit);
    EXPECT_TRUE(unchanged(before[FileKind::Profiles], input[FileKind::Profiles]));
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "Voice note");
    EXPECT_EQ(cell(application(snapshot).mapping, "ok", Gesture::DoubleClick).actionState,
              ActionState::VoiceReserved);
    EXPECT_EQ(cell(application(snapshot).mapping, "ok").actionState, ActionState::VoiceReserved);
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok", Gesture::LongPress).note == "Independent note");
    EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").actionState, ActionState::VoiceReserved);
}

TEST_F(VoiceDeferred, InheritedAndStored)
{
    auto input = seed(voiceDocuments(false));
    const auto originalBindings = input[FileKind::Bindings];
    auto snapshot = loaded(input);
    EXPECT_EQ(cell(application(snapshot).mapping, "ok").actionState, ActionState::Missing);
    EXPECT_EQ(cell(application(snapshot).mapping, "ok").actionSource, Source::Absent);
    auto effective = application(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::SingleClick);
    EXPECT_EQ(effective.actionState, ActionState::VoiceReserved);
    snapshot = apply(input, snapshot, {SetNote{app(Gesture::SingleClick), "Application note"}});
    effective = application(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::SingleClick);
    EXPECT_EQ(effective.actionState, ActionState::VoiceReserved);
    EXPECT_TRUE(effective.note == "Application note");
    snapshot = apply(input, snapshot, {SetAction{app(Gesture::SingleClick), action("arrow_up"), {}}});
    expectOrdinary(application(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::SingleClick),
                   "arrow_up", Source::Stored);
    snapshot = apply(input, snapshot, {SetAction{app(Gesture::SingleClick), action("disabled"), {}}});
    EXPECT_EQ(application(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::SingleClick).actionState,
              ActionState::Disabled);
    snapshot = apply(input, snapshot, {ClearAction{app(Gesture::SingleClick)}});
    effective = application(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::SingleClick);
    EXPECT_EQ(effective.actionState, ActionState::VoiceReserved);
    EXPECT_TRUE(effective.note == "Application note");
    EXPECT_TRUE(unchanged(originalBindings, input[FileKind::Bindings]));
    const auto selected = prepare(snapshot, choose(snapshot, kB));
    ASSERT_TRUE(std::holds_alternative<Prepared>(selected));
    roundTrip(input, std::get<Prepared>(selected));
    snapshot = loaded(input);
    expectOrdinary(application(snapshot).effectiveCell(*snapshot.view().entityMapping, {"ok"}, Gesture::SingleClick),
                   "arrow_left", Source::Stored);
}


TEST_F(VoiceDeferred, DecimalSlots)
{
    for (const char* kind : {"voice_hold_２", "voice_hold_０２", "voice_hold_𝟚"}) {
        auto input = voiceDocuments(false);
        auto binding = QJsonObject{{"kind", kind}};
        auto withCase = input;
        const auto note = QJsonObject{{"ok", QJsonObject{{"single_click", "Protected"}}}};
        for (const bool damaged : {false, true}) {
            if (damaged) {
                binding.insert("keys", QJsonArray{"bad"});
            }
            set(withCase, FileKind::Bindings, {{"bindings", QJsonObject{{"ok", binding}}}, {"display_notes", note}});
            const auto snapshot = loaded(withCase);
            EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").actionState, ActionState::VoiceReserved);
            const auto target = entity(Gesture::SingleClick);
            for (const FieldChange edit : {FieldChange{ClearNote{target}}, FieldChange{SetNote{target, "Edit"}},
                 FieldChange{ClearAction{target}}, FieldChange{SetAction{target, action("return"), {}}}}) {
                EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {edit})), FileKind::Bindings,
                                    Stage::Merge, Reason::ProtectedField));
            }
        }
        auto row = profileRow(kApp, false, 6);
        row.insert("mapping", libraryMapping({{"ok", QJsonObject{{"kind", kind}}}}, {}, note));
        set(input, FileKind::Profiles, {{"schema_version", 6}, {"applied", kApp}, {"profiles", QJsonArray{row}}});
        auto active = seed(input);
        auto snapshot = loaded(active);
        EXPECT_EQ(cell(application(snapshot).mapping, "ok").actionState, ActionState::VoiceReserved);
        const auto target = app(Gesture::SingleClick);
        for (const FieldChange edit : {FieldChange{ClearNote{target}}, FieldChange{SetNote{target, "Edit"}},
             FieldChange{ClearAction{target}}, FieldChange{SetAction{target, action("return"), {}}}}) {
            EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {edit})), FileKind::Profiles,
                                Stage::Merge, Reason::ProtectedField));
        }
        snapshot = apply(active, snapshot, {SetNote{app(Gesture::LongPress), "Ordinary"}});
        EXPECT_TRUE(document(active, FileKind::Profiles)["profiles"].toArray().first().toObject()
                    .value("mapping").toObject().value("bindings").toObject().value("ok").toObject().value("kind")
                    == QString::fromUtf8(kind));
        row.insert("mapping", libraryMapping({}, {{"ok", QJsonObject{{"long_press", QJsonObject{{"kind", kind}}}}}}));
        set(input, FileKind::Profiles, {{"schema_version", 6}, {"applied", kApp}, {"profiles", QJsonArray{row}}});
        EXPECT_TRUE(isIssue(decode(input, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
    for (const char* kind : {"voice_hold_1", "voice_hold_100", "voice_hold_+2", "voice_hold_x"}) {
        auto input = voiceDocuments(false);
        const QJsonObject primary{{"ok", QJsonObject{{"kind", kind}}}};
        set(input, FileKind::Bindings, {{"bindings", primary}});
        const auto snapshot = loaded(input);
        EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").actionState, ActionState::Invalid);
        set(input, FileKind::Profiles, library(6, libraryMapping(primary), false));
        EXPECT_TRUE(isIssue(decode(input, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
}

TEST_F(VoiceDeferred, LegacySlotValues)
{
    auto input = voiceDocuments(false);
    auto row = profileRow(kApp, false, 6);
    auto first = voiceKey(2, false);
    first.insert("id", "2");
    first.insert("gain_steps", "1");
    first.insert("gain_auto", QJsonValue::Null);
    first.insert("tsf_switch", 0);
    first.insert("tsf_profile", QJsonObject{});
    first.insert("badge_text", true);
    auto second = voiceKey(3, true);
    second.insert("id", 3.75);
    second.insert("gain_steps", " +1_000 ");
    auto third = voiceKey(4, false);
    third.insert("id", QStringLiteral("+４"));
    const QJsonArray keys{first, second, third};
    row.insert("voice_keys", keys);
    auto sample = input;
    set(sample, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{row}}, {"applied", kApp}});
    input = seed(sample);
    auto snapshot = loaded(input);
    snapshot = apply(input, snapshot, {SetNote{app(Gesture::SingleClick), "Ordinary"}});
    EXPECT_TRUE(document(input, FileKind::Profiles)["profiles"].toArray().first().toObject().value("voice_keys") == keys);

    const std::vector<std::pair<const char*, QJsonValue>> malformed{
        {"id", "2.0"}, {"id", 0}, {"id", 100}, {"gain_steps", QJsonValue::Null},
        {"enabled", 1}, {"plugin_mode", 0}, {"name", QJsonValue::Undefined}, {"unknown", false}
    };
    for (const auto& item : malformed) {
        auto invalid = first;
        if (item.second.isUndefined()) {
            invalid.remove(item.first);
        } else {
            invalid.insert(item.first, item.second);
        }
        row.insert("voice_keys", QJsonArray{invalid, second});
        set(sample, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{row}}, {"applied", kApp}});
        EXPECT_TRUE(isIssue(decode(sample, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
    first.insert("id", "02");
    second.insert("id", 2);
    row.insert("voice_keys", QJsonArray{first, second});
    set(sample, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{row}}, {"applied", kApp}});
    EXPECT_TRUE(isIssue(decode(sample, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
}


TEST_F(VoiceDeferred, SupplementaryDigits)
{
    for (const std::string suffix : {"𞅂", R"(\uD838\uDD42)"}) {
        const auto kind = std::string("\"voice_hold_") + suffix + "\"";
        auto source = voiceDocuments(false);
        for (const bool broken : {false, true}) {
            source[FileKind::Bindings] = Present{std::string(R"({"bindings":{"ok":{"kind":)") + kind
                + (broken ? R"(,"keys":["error"])": "") + "}}}"};
            const auto snapshot = loaded(source);
            EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").actionState, ActionState::VoiceReserved);
            EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {SetNote{entity(Gesture::SingleClick), "Reserved"}})),
                                FileKind::Bindings, Stage::Merge, Reason::ProtectedField));
            const auto adjacent = prepare(snapshot, fields(snapshot, {SetNote{entity(Gesture::LongPress), "Adjacent"}}));
            ASSERT_TRUE(std::holds_alternative<Prepared>(adjacent));
            EXPECT_TRUE(std::get<Prepared>(adjacent).candidates.front().bytes.find(kind) != std::string::npos);
        }
        source[FileKind::Profiles] = Present{std::string(R"({"schema_version":6,"profiles":[{"id":")") + kApp
            + R"(","name":"Sample","scope":"app","process":"sample.exe","hotkey":"","mapping":{"bindings":{"ok":{"kind":)"
            + kind + R"(},"up":{"kind":"focus_input","focus_mode":"point","focus_point":["0.)" + suffix
            + R"(","1"]}},"secondary_bindings":{},"display_notes":{}},"voice_input_source":"remote",)"
            + R"("voice_local_input_device":"","voice_keys":[{"id":")" + suffix + R"(","name":"A","hotkey":"","source":"remote",)"
            + R"("device":"","enabled":false,"plugin":"","gain_steps":")" + suffix + R"("}]}],"applied":"automatic"})"};
        auto input = seed(source);
        const auto snapshot = loaded(input);
        const auto& map = application(snapshot).mapping;
        EXPECT_EQ(cell(map, "ok").actionState, ActionState::VoiceReserved);
        const std::array<std::string, 2> point{"0.2", "1"};
        EXPECT_TRUE(cell(map, "up").action.value().focusPoint == point);
        EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {ClearAction{app(Gesture::SingleClick)}})),
                            FileKind::Profiles, Stage::Merge, Reason::ProtectedField));
        const auto adjacent = prepare(snapshot, fields(snapshot, {SetNote{app(Gesture::LongPress), "Adjacent"}}));
        ASSERT_TRUE(std::holds_alternative<Prepared>(adjacent));
        roundTrip(input, std::get<Prepared>(adjacent));
        EXPECT_TRUE(bytes(input, FileKind::Profiles).find(kind) != std::string::npos);
        auto corrupt = document(input, FileKind::Profiles);
        auto rows = corrupt.value("profiles").toArray();
        auto appRow = rows.first().toObject();
        auto voices = appRow.value("voice_keys").toArray();
        EXPECT_TRUE(voices == document(source, FileKind::Profiles)["profiles"].toArray().first().toObject()
                              .value("voice_keys").toArray());
        voices.append(voiceKey(2, false));
        appRow.insert("voice_keys", voices);
        rows[0] = appRow;
        corrupt.insert("profiles", rows);
        set(input, FileKind::Profiles, corrupt);
        EXPECT_TRUE(isIssue(decode(input, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
    }
    auto noVoice = voiceDocuments(false);
    noVoice[FileKind::Bindings] = Present{R"({"bindings":{"ok":{"kind":"voice_hold_²"}}})"};
    EXPECT_EQ(cell(*loaded(noVoice).view().entityMapping, "ok").actionState, ActionState::Invalid);
}

} // namespace
} // namespace motedeck::config::test
