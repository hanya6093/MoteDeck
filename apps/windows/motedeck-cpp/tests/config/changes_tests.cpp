#include "fixture.h"

#include "config/candidate_verification.h"

#include <QJsonArray>

namespace motedeck::config::test {
namespace {

class ConfigChanges : public DiskFixture {};

DocumentSet sample(const char* bindings = R"({"bindings":{"ok":{"kind":"return"}},"display_notes":{"ok":{"single_click":"Before"}}})")
{
    DocumentSet source;
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}});
    source[FileKind::Bindings] = Present{bindings};
    set(source, FileKind::Profiles, library(6));
    return source;
}

TEST_F(ConfigChanges, ExactFileSet)
{
    const FieldChange desktop = SetDesktop{DesktopField::LaunchBridgeOnAppStart, false};
    const FieldChange mapping = SetAction{entity(Gesture::DoubleClick), action("arrow_down"), {}};
    const FieldChange profile = SetNote{app(Gesture::LongPress), "App note"};
    const std::array<std::vector<FieldChange>, 4> batches{{{desktop}, {mapping}, {profile}, {desktop, mapping, profile}}};
    const std::array<std::vector<FileKind>, 4> files{{{FileKind::Settings}, {FileKind::Bindings},
        {FileKind::Profiles}, {FileKind::Bindings, FileKind::Profiles, FileKind::Settings}}};
    for (std::size_t index = 0; index < batches.size(); ++index) {
        SCOPED_TRACE(index);
        auto input = seed(sample());
        auto snapshot = loaded(input);
        const auto result = prepare(snapshot, fields(snapshot, batches[index]));
        ASSERT_TRUE(std::holds_alternative<Prepared>(result));
        const auto& candidate = std::get<Prepared>(result);
        ASSERT_EQ(candidate.candidates.size(), files[index].size());
        for (std::size_t slot = 0; slot < files[index].size(); ++slot) {
            EXPECT_EQ(candidate.candidates[slot].file, files[index][slot]);
        }
        roundTrip(input, candidate);
        snapshot = loaded(input);
        EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot, fields(snapshot, batches[index]))));
        EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot,
            fields(snapshot, {ClearNote{entity(Gesture::LongPress)}, ClearAction{app(Gesture::DoubleClick)}}))));
        if (index == 0 || index == 3) {
            EXPECT_TRUE(document(input, FileKind::Settings)["launch_bridge_on_app_start"].isBool());
            EXPECT_FALSE(document(input, FileKind::Settings)["launch_bridge_on_app_start"].toBool());
            EXPECT_FALSE(snapshot.view().desktop.launchBridgeOnAppStart.value);
            EXPECT_EQ(snapshot.view().desktop.launchBridgeOnAppStart.source, Source::Stored);
        }
        if (index == 1 || index == 3) {
            EXPECT_TRUE(document(input, FileKind::Bindings)["secondary_bindings"].toObject().value("ok")
                           .toObject().value("double_click").toObject().value("kind").toString() == "arrow_down");
            expectOrdinary(cell(*snapshot.view().entityMapping, "ok", Gesture::DoubleClick),
                           "arrow_down", Source::Stored);
        }
        if (index == 2 || index == 3) {
            EXPECT_TRUE(document(input, FileKind::Profiles)["profiles"].toArray().last().toObject().value("mapping")
                .toObject().value("display_notes").toObject().value("ok").toObject().value("long_press").toString() == "App note");
            EXPECT_EQ(cell(snapshot.view().library.profiles.back().mapping, "ok", Gesture::LongPress).noteSource,
                      Source::Stored);
            EXPECT_TRUE(cell(snapshot.view().library.profiles.back().mapping, "ok", Gesture::LongPress).note == "App note");
        }
    }
}

TEST_F(ConfigChanges, RejectStaleOrInvalid)
{
    const auto base = sample();
    auto input = seed(base);
    auto snapshot = loaded(input);
    const auto stale = fields(snapshot, {SetNote{entity(Gesture::SingleClick), "Stale"}});
    const auto selection = prepare(snapshot, choose(snapshot, kB));
    ASSERT_TRUE(std::holds_alternative<Prepared>(selection));
    roundTrip(input, std::get<Prepared>(selection));
    auto current = loaded(input);
    EXPECT_TRUE(isIssue(prepare(current, stale), std::nullopt, Stage::Merge, Reason::OwnerMismatch));
    auto wrongProfile = fields(current);
    wrongProfile.profileId = "Google TV Remote";
    EXPECT_TRUE(isIssue(prepare(current, wrongProfile), std::nullopt, Stage::Merge, Reason::ProfileMismatch));
    const SetNote note{entity(Gesture::SingleClick), "Previous valid value"};
    const std::vector<std::vector<FieldChange>> invalidBatches{
        {note, note},
        {note, SetAction{entity(Gesture::SingleClick, ""), action("return"), {}}},
        {note, SetAction{entity(Gesture::LongPress), action("nonexistent"), {}}},
        {note, SetAction{entity(static_cast<Gesture>(8)), action("return"), {}}},
    };
    for (const auto& edits : invalidBatches) {
        EXPECT_TRUE(isIssue(prepare(current, fields(current, edits)), FileKind::Bindings,
                            Stage::Merge, Reason::InvalidChange));
    }
    const auto badLibrary = SetNote{app(Gesture::LongPress, "ok", "unknown-row"), "No target"};
    EXPECT_TRUE(isIssue(prepare(current, fields(current, {note, badLibrary})), FileKind::Profiles,
                        Stage::Merge, Reason::InvalidChange));
    const auto unselected = loaded({});
    EXPECT_TRUE(isIssue(prepare(unselected, fields(unselected, {note})), FileKind::Bindings,
                        Stage::Merge, Reason::InvalidChange));
    EXPECT_TRUE(snapshot.view().active->text == kA);
    EXPECT_TRUE(current.view().active->text == kB);
    EXPECT_EQ(cell(*current.view().entityMapping, "ok").noteState, NoteState::Missing);
    const auto valid = prepare(current, fields(current, {note}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(valid));
    roundTrip(input, std::get<Prepared>(valid));
    current = loaded(input);
    EXPECT_TRUE(cell(*current.view().entityMapping, "ok").note == note.note);
}

TEST_F(ConfigChanges, StoredEquality)
{
    auto input = seed(sample(R"({"bindings":{"ok":{"keys":["ct\u0072l","a"],"inject_mode":"unknown-backend","kind":"key_combo"},
        "up":{"kind":"focus_input","focus_point":[0.50,0.5e0],"focus_mode":"point"},
        "down":{"kind":"return","inject_mode":"interception"}}})"));
    auto snapshot = loaded(input);
    const auto same = SetAction{entity(Gesture::SingleClick), chord({"ctrl", "a"}), {}};
    EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot, fields(snapshot, {same}))));
    auto focus = action("focus_input");
    focus.focusMode = "point";
    focus.focusPoint = std::array<std::string, 2>{"0.5000", "5e-1"};
    EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot,
        fields(snapshot, {SetAction{entity(Gesture::SingleClick, "up"), focus, {}}}))));
    const auto explicitDefault = SetAction{entity(Gesture::SingleClick, "home"), action("show_desktop"), "sendinput"};
    const auto newAction = SetAction{entity(Gesture::SingleClick), action("escape"), {}};
    auto result = prepare(snapshot, fields(snapshot,
        {explicitDefault, newAction, SetNote{entity(Gesture::SingleClick), "Note same target"}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    snapshot = loaded(input);
    auto bindings = document(input, FileKind::Bindings).value("bindings").toObject();
    EXPECT_TRUE(bindings.value("ok").toObject().value("inject_mode").toString() == "unknown-backend");
    EXPECT_FALSE(bindings.value("home").toObject().contains("inject_mode"));
    expectOrdinary(cell(*snapshot.view().entityMapping, "home"), "show_desktop", Source::Stored);
    result = prepare(snapshot, fields(snapshot, {SetAction{entity(Gesture::SingleClick), action("escape"), "sendinput"},
        SetAction{entity(Gesture::SingleClick, "down"), action("return"), "interception"}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    bindings = document(input, FileKind::Bindings).value("bindings").toObject();
    EXPECT_FALSE(bindings.value("ok").toObject().contains("inject_mode"));
    EXPECT_TRUE(bindings.value("down").toObject().value("inject_mode").toString() == "interception");
}

TEST_F(ConfigChanges, ChordValidation)
{
    struct Sample {
        std::initializer_list<std::string> tokens;
        bool accepted;
    };
    const Sample cases[] = {
        {{"ctrl", "a"}, true}, {{"win"}, true}, {{"ralt"}, true}, {{"lctrl", "win"}, true},
        {{"ctrl", "ctrl", "a"}, true}, {{"vk_a2", "win"}, true},
        {{"a", "b"}, false}, {{"ctrl", "a", "a"}, false}, {{"ctrl"}, false},
        {{"ctrl", "alt", "delete"}, false}, {{"left_ctrl", "ralt", "vk_2e"}, false},
        {{"ctrl", "vk_00"}, false}, {{"ctrl", "numpad_left"}, false}, {{"unknown-key"}, false},
    };
    const auto snapshot = loaded(sample());
    std::size_t index = 0;
    for (const auto& item : cases) {
        SCOPED_TRACE(index++);
        for (const auto gesture : {Gesture::SingleClick, Gesture::DoubleClick, Gesture::LongPress}) {
            for (const auto& target : {entity(gesture), app(gesture)}) {
                const auto result = prepare(snapshot, fields(snapshot, {SetDesktop{DesktopField::BrandIconMode, 1},
                    SetAction{target, chord(item.tokens), {}}}));
                EXPECT_EQ(std::holds_alternative<Prepared>(result), item.accepted);
                if (!item.accepted) {
                    const auto file = std::holds_alternative<ProfileUuid>(target.owner) ? FileKind::Profiles
                                                                                       : FileKind::Bindings;
                    EXPECT_TRUE(isIssue(result, file, Stage::Merge, Reason::InvalidChange));
                }
            }
        }
    }
}

TEST_F(ConfigChanges, RecordCapacity)
{
    auto source = sample();
    set(source, FileKind::Settings, {{"remote_selection", selection(kA, false)}});
    QJsonObject rows{{kA, QJsonObject{{"display_notes", QJsonObject{{"ok", QJsonObject{{"single_click", "Existing"}}}}}}}};
    for (int index = 0; index < 127; ++index) {
        const auto key = QString(60, 'f') + QString::number(index, 16).rightJustified(4, '0');
        rows.insert(key, QJsonObject{});
    }
    set(source, FileKind::Bindings, {{"remote_settings", QJsonObject{
        {"schema", 1}, {"records", rows}, {"unassigned", QJsonObject{}}}}});
    auto input = seed(source);
    const auto snapshot = loaded(input);
    EXPECT_TRUE(isIssue(prepare(snapshot, choose(snapshot, kB)), FileKind::Bindings,
                        Stage::Merge, Reason::Capacity));
    EXPECT_TRUE(snapshot.view().active->text == kA);
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "Existing");
    EXPECT_TRUE(unchanged(input[FileKind::Bindings], source[FileKind::Bindings]));
    const auto legal = prepare(snapshot, fields(snapshot, {SetNote{entity(Gesture::SingleClick), "Edited"}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(legal));
    roundTrip(input, std::get<Prepared>(legal));
    const auto roundtrip = loaded(input);
    EXPECT_TRUE(cell(*roundtrip.view().entityMapping, "ok").note == "Edited");
    EXPECT_EQ(document(input, FileKind::Bindings).value("remote_settings").toObject().value("records").toObject().size(), 128);
}


TEST_F(ConfigChanges, StrictNewAction)
{
    const auto snapshot = loaded(sample());
    auto uri = action("return");
    uri.uri = " ";
    auto open = action("open_application");
    open.target = "sample.exe";
    open.closeMode = "current";
    auto point = action("focus_input");
    point.focusMode = "point";
    point.focusPoint = std::array<std::string, 2>{"+0", "1"};
    auto outside = point;
    outside.focusPoint = std::array<std::string, 2>{"0", "1.01"};
    auto oldMode = action("return");
    oldMode.injectMode = "winuhid";
    for (const auto& target : {entity(Gesture::LongPress), app(Gesture::LongPress)}) {
        const auto file = std::holds_alternative<ProfileUuid>(target.owner) ? FileKind::Profiles : FileKind::Bindings;
        const FieldChange valid = SetDesktop{DesktopField::DiagnosticTraceEnabled, true};
        for (const auto& invalid : {uri, open, point, outside, action("mouse_wheel_up"), oldMode}) {
            EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {valid, SetAction{target, invalid, {}}})),
                                file, Stage::Merge, Reason::InvalidChange));
        }
        EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {valid, SetAction{target, action("return"), "unsupported"}})),
                            file, Stage::Merge, Reason::InvalidChange));
        point.focusPoint = std::array<std::string, 2>{"0", "1e-1"};
        auto shortcut = chord({"pagedown"});
        shortcut.injectMode = "interception";
        auto composite = action("composite");
        composite.steps = std::vector<ActionData>{shortcut};
        auto close = action("close_application");
        close.closeMode = "current";
        for (const auto& value : {point, composite, close}) {
            EXPECT_TRUE(std::holds_alternative<Prepared>(prepare(snapshot, fields(snapshot,
                {valid, SetAction{target, value, "winuhid"}}))));
        }
        point.focusPoint = std::array<std::string, 2>{"+0", "1"};
    }
}


TEST_F(ConfigChanges, VerifyAgainstOriginal)
{
    using detail::SnapshotAccess;
    DocumentSet input;
    set(input, FileKind::Settings, {{"remote_selection", selection(kA)}});
    const auto current = QJsonObject{{"bindings", QJsonObject{{"ok", QJsonObject{{"kind", "return"}}}}},
        {"display_notes", QJsonObject{{"ok", QJsonObject{{"single_click", "Entity note"}}}}}};
    const auto inactive = QJsonObject{{"bindings", QJsonObject{{"ok", QJsonObject{{"kind", "voice_hold_2"}}}}}};
    auto rows = QJsonObject{{kA, current}, {kB, inactive}};
    auto wrapper = QJsonObject{{"schema", 1}, {"records", rows}, {"unassigned", QJsonObject{}}};
    const auto makeBindings = [&wrapper](std::string_view number, int version) {
        return Present{std::string("{\"extension_number\":") + std::string(number)
            + ",\"remote_settings\":" + jsonBytes(wrapper) + ",\"schema_version\":" + std::to_string(version) + "}"};
    };
    input[FileKind::Bindings] = makeBindings("1.00", 17);
    set(input, FileKind::Profiles, library(6));
    const auto before = input;
    const auto original = loaded(input);
    const auto request = fields(original, {SetAction{entity(Gesture::SingleClick), action("arrow_left"), {}},
        SetNote{app(Gesture::LongPress), "New note"}});
    const auto expectation = detail::planExpectation(original, request);
    ASSERT_TRUE(std::holds_alternative<detail::ExpectedChange>(expectation));
    const auto& plan = std::get<detail::ExpectedChange>(expectation);
    auto edited = current;
    edited.insert("bindings", QJsonObject{{"ok", QJsonObject{{"kind", "arrow_left"}}}});
    rows.insert(kA, edited);
    wrapper.insert("records", rows);
    auto correct = input;
    correct[FileKind::Bindings] = makeBindings("1.00", 18);
    auto profiles = document(input, FileKind::Profiles);
    auto profileRows = profiles["profiles"].toArray();
    auto editedProfile = profileRows.at(1).toObject();
    auto map = editedProfile.value("mapping").toObject();
    map.insert("display_notes", QJsonObject{{"ok", QJsonObject{{"long_press", "New note"}}}});
    editedProfile.insert("mapping", map);
    profileRows[1] = editedProfile;
    profiles.insert("profiles", profileRows);
    set(correct, FileKind::Profiles, profiles);
    const auto verify = [&original, &plan](const DocumentSet& readback) {
        const auto confirmed = loaded(readback);
        std::vector<Candidate> candidates{{FileKind::Bindings, bytes(readback, FileKind::Bindings)},
                                          {FileKind::Profiles, bytes(readback, FileKind::Profiles)}};
        return detail::verifyAgainstOriginal(SnapshotAccess::get(original), plan, SnapshotAccess::get(confirmed), candidates);
    };
    EXPECT_FALSE(verify(correct).has_value());
    const auto expectRejected = [&verify](const DocumentSet& corrupt, FileKind file) {
        const auto issue = verify(corrupt);
        ASSERT_TRUE(issue);
        EXPECT_EQ(issue->file, file);
        EXPECT_EQ(issue->stage, Stage::Verify);
        EXPECT_EQ(issue->reason, Reason::VerificationFailed);
    };
    auto fault = correct;
    rows.insert(kA, current);
    wrapper.insert("records", rows);
    fault[FileKind::Bindings] = makeBindings("1.00", 18);
    expectRejected(fault, FileKind::Bindings);

    auto wrongNote = edited;
    wrongNote.insert("display_notes", QJsonObject{{"ok", QJsonObject{{"single_click", "Misapplied"}}}});
    rows.insert(kA, wrongNote);
    wrapper.insert("records", rows);
    fault[FileKind::Bindings] = makeBindings("1.00", 18);
    expectRejected(fault, FileKind::Bindings);

    rows.insert(kA, edited);
    rows.insert(kB, QJsonObject{});
    wrapper.insert("records", rows);
    fault[FileKind::Bindings] = makeBindings("1.00", 18);
    expectRejected(fault, FileKind::Bindings);

    rows.insert(kA, inactive);
    rows.insert(kB, edited);
    wrapper.insert("records", rows);
    fault[FileKind::Bindings] = makeBindings("1.00", 18);
    expectRejected(fault, FileKind::Bindings);

    rows.insert(kA, edited);
    rows.insert(kB, inactive);
    wrapper.insert("records", rows);
    fault[FileKind::Bindings] = makeBindings("1.0", 18);
    expectRejected(fault, FileKind::Bindings);

    fault = correct;
    QJsonArray reversed{profileRows.at(1), profileRows.at(0)};
    profiles.insert("profiles", reversed);
    set(fault, FileKind::Profiles, profiles);
    expectRejected(fault, FileKind::Profiles);
    ASSERT_TRUE(std::holds_alternative<Prepared>(prepare(original, request)));
    for (const auto file : kFiles) {
        EXPECT_TRUE(unchanged(input[file], before[file]));
    }
}


TEST_F(ConfigChanges, StoredModeSpelling)
{
    for (const auto& sampleMode : {std::pair<const char*, const char*>{R"(" WINUHID ")", "winuhid"},
                                  {R"(" SENDINPUT ")", "sendinput"}, {R"("W\u0069nUhId")", "winuhid"}}) {
        auto input = sample();
        const auto stored = std::string(R"({"kind":"return","inject_mode":)") + sampleMode.first + "}";
        input[FileKind::Bindings] = Present{std::string(R"({"bindings":{"ok":)") + stored + "}}"};
        input[FileKind::Profiles] = Present{std::string(R"({"schema_version":4,"profiles":[{"id":")") + kApp
            + R"(","name":"Sample","scope":"app","process":"sample.exe","hotkey":"","mapping":{"bindings":{"ok":)"
            + stored + R"(},"secondary_bindings":{},"display_notes":{}}}],"applied":"automatic"})"};
        const auto snapshot = loaded(input);
        for (const auto& target : {entity(Gesture::SingleClick), app(Gesture::SingleClick)}) {
            EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot, fields(snapshot,
                {SetAction{target, action("return"), sampleMode.second}}))));
            const auto changed = prepare(snapshot, fields(snapshot, {SetAction{target, action("escape"), sampleMode.second}}));
            ASSERT_TRUE(std::holds_alternative<Prepared>(changed));
            const auto& files = std::get<Prepared>(changed).candidates;
            ASSERT_EQ(files.size(), 1u);
            const auto expected = std::string(R"({"kind":"escape","inject_mode":)") + sampleMode.first + "}";
            EXPECT_TRUE(files.front().bytes.find(expected) != std::string::npos);
        }
    }
}


void checkMemberOrder(const DocumentSet& input, const ChangeSet& request, FileKind file,
                      std::string_view ordered, std::string_view swapped)
{
    using detail::SnapshotAccess;
    const auto original = loaded(input);
    const auto planned = detail::planExpectation(original, request);
    ASSERT_TRUE(std::holds_alternative<detail::ExpectedChange>(planned));
    const auto result = prepare(original, request);
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    auto candidates = std::get<Prepared>(result).candidates;
    auto correct = input;
    std::size_t edited = 0;
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        const auto& candidate = candidates[index];
        correct[candidate.file] = Present{candidate.bytes};
        if (candidate.file == file) {
            edited = index;
        }
    }
    ASSERT_EQ(candidates[edited].file, file);
    const auto at = candidates[edited].bytes.find(ordered);
    ASSERT_NE(at, std::string::npos);
    const auto& plan = std::get<detail::ExpectedChange>(planned);
    const auto correctView = loaded(correct);
    EXPECT_FALSE(detail::verifyAgainstOriginal(SnapshotAccess::get(original), plan,
                                                SnapshotAccess::get(correctView), candidates));
    candidates[edited].bytes.replace(at, ordered.size(), swapped);
    auto corrupted = correct;
    corrupted[file] = Present{candidates[edited].bytes};
    const auto corruptedView = loaded(corrupted);
    const auto error = detail::verifyAgainstOriginal(SnapshotAccess::get(original), plan,
                                                     SnapshotAccess::get(corruptedView), candidates);
    ASSERT_TRUE(error);
    EXPECT_EQ(error->file, file);
    EXPECT_EQ(error->stage, Stage::Verify);
    EXPECT_EQ(error->reason, Reason::VerificationFailed);
}

TEST_F(ConfigChanges, VerifyMemberOrder)
{
    auto input = sample(R"({"bindings":{"ok":{"keys":["ctrl","a"],"kind":"key_combo","inject_mode":"winuhid"}}})");
    auto snapshot = loaded(input);
    EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot,
        fields(snapshot, {SetAction{entity(Gesture::SingleClick), chord({"ctrl", "a"}), {}}}))));
    checkMemberOrder(input, fields(snapshot, {SetAction{entity(Gesture::SingleClick), chord({"ctrl", "b"}), {}}}),
                     FileKind::Bindings, R"("keys":["ctrl","b"],"kind":"key_combo","inject_mode":"winuhid")",
                     R"("kind":"key_combo","keys":["ctrl","b"],"inject_mode":"winuhid")");
    input[FileKind::Bindings] = Present{R"({"bindings":{"ok":{"k\u0065ys":["ctrl","a"],"kind":"key_combo"}}})"};
    snapshot = loaded(input);
    checkMemberOrder(input, fields(snapshot, {SetAction{entity(Gesture::SingleClick), chord({"ctrl", "b"}), {}}}),
                     FileKind::Bindings, R"("k\u0065ys":["ctrl","b"])", R"("keys":["ctrl","b"])");
    input[FileKind::Bindings] = Present{R"({"bindings":{"ok":{"kind":"composite","steps":[{"keys":["ctrl","a"],"kind":"key_combo"}]}}})"};
    snapshot = loaded(input);
    auto composite = action("composite");
    composite.steps = std::vector<ActionData>{chord({"ctrl", "b"})};
    checkMemberOrder(input, fields(snapshot, {SetAction{entity(Gesture::SingleClick), composite, {}}}),
                     FileKind::Bindings, R"("keys":["ctrl","b"],"kind":"key_combo")",
                     R"("kind":"key_combo","keys":["ctrl","b"])");
    checkMemberOrder(input, fields(snapshot, {SetDesktop{DesktopField::DiagnosticTraceEnabled, true},
                                             SetDesktop{DesktopField::LaunchBridgeOnAppStart, false}}),
                     FileKind::Settings, R"("launch_bridge_on_app_start":false,"diagnostic_trace_enabled":true)",
                     R"("diagnostic_trace_enabled":true,"launch_bridge_on_app_start":false)");
    checkMemberOrder(input, fields(snapshot, {SetNote{entity(Gesture::LongPress, "up"), "One"},
                                             SetNote{entity(Gesture::DoubleClick, "left"), "Two"}}),
                     FileKind::Bindings, R"("left":{"double_click":"Two"},"up":{"long_press":"One"})",
                     R"("up":{"long_press":"One"},"left":{"double_click":"Two"})");
    checkMemberOrder(input, fields(snapshot, {SetNote{entity(Gesture::LongPress), "One"},
                                             SetNote{entity(Gesture::DoubleClick), "Two"}}),
                     FileKind::Bindings, R"("double_click":"Two","long_press":"One")",
                     R"("long_press":"One","double_click":"Two")");
    auto legacy = sample(R"({"display_notes":{},"bindings":{"ok":{"kind":"return"}}})");
    snapshot = loaded(legacy);
    checkMemberOrder(legacy, choose(snapshot, kB), FileKind::Bindings,
                     R"("display_notes":{},"bindings":{"ok":{"kind":"return"}})",
                     R"("bindings":{"ok":{"kind":"return"}},"display_notes":{})");
    const auto unselected = loaded({});
    const std::string keyMember = std::string(R"("key":")") + kA + '"';
    const std::string profileMember = R"("profile":"chromecast-remote")";
    checkMemberOrder({}, choose(unselected, kA), FileKind::Settings,
                     keyMember + "," + profileMember, profileMember + "," + keyMember);
}


DocumentSet quickerDocuments(std::string_view encodedUri)
{
    auto result = sample();
    const auto binding = std::string(R"({"ok":{"kind":"quicker_uri","uri":")") + std::string(encodedUri) + R"("}})";
    result[FileKind::Bindings] = Present{std::string(R"({"bindings":)") + binding + "}"};
    result[FileKind::Profiles] = Present{std::string(R"({"schema_version":4,"profiles":[{"id":")") + kApp
        + R"(","name":"Sample","scope":"app","process":"sample.exe","hotkey":"","mapping":{"bindings":)"
        + binding + R"(,"secondary_bindings":{},"display_notes":{}}}],"applied":"automatic"})"};
    return result;
}

void expectQuickerUri(const SnapshotView& view, std::string_view normalized)
{
    ASSERT_TRUE(view.entityMapping);
    ASSERT_FALSE(view.library.profiles.empty());
    for (const auto* mapping : {&*view.entityMapping, &view.library.profiles.front().mapping}) {
        const auto& value = cell(*mapping, "ok");
        expectOrdinary(value, "quicker_uri", Source::Stored);
        ASSERT_TRUE(value.action && value.action->uri);
        EXPECT_TRUE(*value.action->uri == normalized);
    }
}

TEST_F(ConfigChanges, QuickerUnicodePrefix)
{
    constexpr std::string_view expected = "quicker:runaction:sample?x=1&hint=MiXeD-K";
    for (const auto uri : {"quicKer:runaction:sample?x=1&hint=MiXeD-K",
                           R"(quic\u212Aer:runaction:sample?x=1&hint=MiXeD-\u212A)"}) {
        auto input = seed(quickerDocuments(uri));
        const auto snapshot = loaded(input);
        expectQuickerUri(snapshot.view(), expected);
        const auto changes = fields(snapshot, {SetNote{entity(Gesture::LongPress), "Adjacent"},
                                               SetNote{app(Gesture::LongPress), "Adjacent"}});
        const auto result = prepare(snapshot, changes);
        ASSERT_TRUE(std::holds_alternative<Prepared>(result));
        const auto& candidate = std::get<Prepared>(result);
        ASSERT_EQ(candidate.candidates.size(), 2u);
        const auto unchangedAction = std::string(R"("ok":{"kind":"quicker_uri","uri":")") + uri + R"("})";
        for (const auto& file : candidate.candidates) {
            EXPECT_TRUE(file.bytes.find(unchangedAction) != std::string::npos);
        }
        expectQuickerUri(candidate.expectedView, expected);
        roundTrip(input, candidate);
        expectQuickerUri(loaded(input).view(), expected);
    }

    for (const auto invalid : {"quicKer:runaction:?x=1", R"(quic\u212Aer:runaction: \t?x=1)"}) {
        auto input = quickerDocuments(invalid);
        EXPECT_TRUE(isIssue(decode(input, kProfile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument));
        input[FileKind::Profiles] = Missing{};
        const auto snapshot = loaded(input);
        EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").actionState, ActionState::Invalid);
        EXPECT_TRUE(isIssue(prepare(snapshot, fields(snapshot, {ClearAction{entity(Gesture::SingleClick)}})),
                            FileKind::Bindings, Stage::Merge, Reason::ProtectedField));
    }

    const auto baseline = loaded(sample());
    auto incoming = action("quicker_uri");
    incoming.uri = "quicKer:runaction:sample?x=1&hint=MiXeD-K";
    const auto result = prepare(baseline, fields(baseline, {SetAction{entity(Gesture::SingleClick), incoming, {}},
                                                            SetAction{app(Gesture::SingleClick), incoming, {}}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    // The sample has a saved global row followed by the application row.
    const auto& expectedView = std::get<Prepared>(result).expectedView;
    expectOrdinary(cell(*expectedView.entityMapping, "ok"), "quicker_uri", Source::Stored);
    EXPECT_TRUE(cell(*expectedView.entityMapping, "ok").action.value().uri == expected);
    EXPECT_TRUE(cell(expectedView.library.profiles.back().mapping, "ok").action.value().uri == expected);

    incoming.uri = "quicKer:runaction:?x=1";
    for (const auto& target : {entity(Gesture::SingleClick), app(Gesture::SingleClick)}) {
        const auto file = std::holds_alternative<ProfileUuid>(target.owner) ? FileKind::Profiles : FileKind::Bindings;
        EXPECT_TRUE(isIssue(prepare(baseline, fields(baseline, {SetAction{target, incoming, {}}})),
                            file, Stage::Merge, Reason::InvalidChange));
    }
}

} // namespace
} // namespace motedeck::config::test
