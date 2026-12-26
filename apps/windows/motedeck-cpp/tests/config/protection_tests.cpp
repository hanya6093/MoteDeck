#include "fixture.h"

#include "config/snapshot_internal.h"

#include <QJsonArray>
#include <QtGlobal>

#include <algorithm>

namespace motedeck::config::test {
namespace {

DocumentSet withFile(FileKind file, FileImage image)
{
    DocumentSet input;
    input[file] = std::move(image);
    return input;
}

DocumentSet applicationDocument(QJsonObject row)
{
    DocumentSet source;
    set(source, FileKind::Profiles,
        {{"schema_version", 6}, {"profiles", QJsonArray{std::move(row)}}, {"applied", "automatic"}});
    return source;
}

void expectFailure(const DocumentSet& source, FileKind file, Stage stage, Reason reason)
{
    const auto result = decode(source, kProfile);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(result));
    EXPECT_EQ(std::get<LoadFailure>(result).issues.size(), 1u);
    EXPECT_TRUE(isIssue(result, file, stage, reason));
}

TEST(ConfigProtection, InvalidDocuments)
{
    for (const auto file : kFiles) {
        SCOPED_TRACE(static_cast<int>(file));
        expectFailure(withFile(file, ReadError{}), file, Stage::Read, Reason::ReadFailed);
        expectFailure(withFile(file, TooLarge{}), file, Stage::Read, Reason::Capacity);
        for (const auto input : {"", "\xef\xbb\xbf", "{\"value\":\"\xc0\xaf\"}", "{\"value\":\"\xed\xa0\x80\"}",
                                 R"({"value":"\ud800"})", R"({"value":"\udc00"})",
                                 R"({"value":)", R"({"x":1,"\u0078":2})", R"({"x":1,})",
                                 R"({"x":[0,]})", R"({} {})", R"({"x":00})", R"({"x":1e+})"}) {
            expectFailure(withFile(file, Present{input}), file, Stage::Decode, Reason::InvalidJson);
        }
        expectFailure(withFile(file, Present{"[]"}), file, Stage::Validate, Reason::InvalidDocument);
        expectFailure(withFile(file, Present{R"({"schema_version":true})"}), file, Stage::Validate, Reason::InvalidDocument);
        expectFailure(withFile(file, Present{R"({"schema_version":1.0})"}), file, Stage::Validate, Reason::InvalidDocument);
        expectFailure(withFile(file, Present{R"({"schema_version":700000000000})"}), file, Stage::Validate,
                      Reason::UnsupportedVersion);
        expectFailure(withFile(file, Present{R"({"extension":[{"BLUETOOTH_ADDRESS":"Synthetic identity"}]})"}),
                      file, Stage::Validate, Reason::ForbiddenIdentity);
    }
    expectFailure(withFile(FileKind::Profiles, Present{"{}"}), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
    expectFailure(withFile(FileKind::Settings, Present{R"({"_remote_settings_owner":"Synthetic internal"})"}),
                  FileKind::Settings, Stage::Validate, Reason::InvalidDocument);
    expectFailure(withFile(FileKind::Settings, Present{R"({"remote_recording_limit_seconds":61})"}),
                  FileKind::Settings, Stage::Validate, Reason::InvalidDocument);
    expectFailure(withFile(FileKind::Bindings, Present{R"({"selected_device_profile":"other"})"}),
                  FileKind::Bindings, Stage::Validate, Reason::InvalidDocument);
    expectFailure(withFile(FileKind::Bindings, Present{R"({"remote_settings":{"schema":1,"records":{},"unassigned":{"unknown":2}}})"}),
                  FileKind::Bindings, Stage::Validate, Reason::InvalidDocument);
    DocumentSet badSelection;
    set(badSelection, FileKind::Settings, {{"remote_selection", selection(kB, false)}});
    expectFailure(badSelection, FileKind::Settings, Stage::Project, Reason::InvalidSelection);
    auto duplicate = selection(kA, false);
    auto members = duplicate.value("devices").toArray();
    members.append(members.at(0));
    duplicate.insert("devices", members);
    set(badSelection, FileKind::Settings, {{"remote_selection", duplicate}});
    expectFailure(badSelection, FileKind::Settings, Stage::Validate, Reason::InvalidSelection);
    QJsonArray large;
    for (int index = 0; index < 129; ++index) {
        const auto id = QString(60, 'e') + QString::number(index, 16).rightJustified(4, '0');
        large.append(QJsonObject{{"key", id}, {"profile", kProfile}});
    }
    duplicate.insert("devices", large);
    duplicate.insert("active", "");
    set(badSelection, FileKind::Settings, {{"remote_selection", duplicate}});
    expectFailure(badSelection, FileKind::Settings, Stage::Validate, Reason::Capacity);

    auto profile = profileRow(kApp, false, 6);
    auto second = profile;
    second.insert("id", kGlobal);
    second.insert("name", "Distinct name");
    second.insert("process", "SAMPLE.exe");
    DocumentSet source;
    set(source, FileKind::Profiles, {{"schema_version", 6}, {"applied", "automatic"},
                                     {"profiles", QJsonArray{profile, second}}});
    expectFailure(source, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
    set(source, FileKind::Profiles, {{"schema_version", 6}, {"applied", kGlobal},
                                     {"profiles", QJsonArray{profile}}});
    expectFailure(source, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
    profile = profileRow(kGlobal, true, 6);
    auto incomplete = profile.value("mapping").toObject();
    auto primary = incomplete.value("bindings").toObject();
    primary.remove("mic");
    incomplete.insert("bindings", primary);
    profile.insert("mapping", incomplete);
    expectFailure(applicationDocument(profile), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);

    DocumentSet badSlots;
    badSlots[FileKind::Settings] = ReadError{};
    badSlots[FileKind::Bindings] = Present{""};
    badSlots[FileKind::Profiles] = TooLarge{};
    const auto result = decode(badSlots, kProfile);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(result));
    const auto& issues = std::get<LoadFailure>(result).issues;
    ASSERT_EQ(issues.size(), 3u);
    const std::array<Stage, 3> stages{Stage::Read, Stage::Decode, Stage::Read};
    const std::array<Reason, 3> reasons{Reason::ReadFailed, Reason::InvalidJson, Reason::Capacity};
    for (std::size_t index = 0; index < kFiles.size(); ++index) {
        EXPECT_EQ(issues[index].file, kFiles[index]);
        EXPECT_EQ(issues[index].stage, stages[index]);
        EXPECT_EQ(issues[index].reason, reasons[index]);
    }
}

TEST(ConfigProtection, ReadOnlyPreview)
{
    DocumentSet source;
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}, {"diagnostic_trace_enabled", true}});
    source[FileKind::Bindings] = Present{std::string(R"({"remote_settings":{"schema":1,"records":{")")
        + kA + R"(":{"bindings":{"ok":{"kind":"arrow_left"},"up":{"kind":"voice_hold_2"}}},")"
        + kB + R"(":{"bindings":[]}},"unassigned":{}}})"};
    source[FileKind::Profiles] = Present{"{}"};
    auto result = decode(source, kProfile);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(result));
    const auto& failure = std::get<LoadFailure>(result);
    ASSERT_TRUE(failure.preview.desktop);
    EXPECT_TRUE(failure.preview.desktop->diagnosticTraceEnabled.value);
    ASSERT_TRUE(failure.preview.active);
    ASSERT_TRUE(failure.preview.entityMapping);
    expectOrdinary(cell(*failure.preview.entityMapping, "ok"), "arrow_left", Source::Stored);
    EXPECT_EQ(cell(*failure.preview.entityMapping, "left").actionState, ActionState::Missing);
    EXPECT_EQ(cell(*failure.preview.entityMapping, "up").actionState, ActionState::Missing);
    EXPECT_FALSE(failure.preview.library);

    auto broken = source;
    set(broken, FileKind::Settings, {{"remote_selection", selection(kB, false)}});
    result = decode(broken, kProfile);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(result));
    EXPECT_FALSE(std::get<LoadFailure>(result).preview.active);
    EXPECT_FALSE(std::get<LoadFailure>(result).preview.entityMapping);
    broken[FileKind::Settings] = source[FileKind::Settings];
    broken[FileKind::Bindings] = Present{R"({"extension":[{"HID_DeViCe_PaTh":"Synthetic path"}],
                                           "bindings":{"ok":{"kind":"arrow_left"}}})"};
    result = decode(broken, kProfile);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(result));
    EXPECT_FALSE(std::get<LoadFailure>(result).preview.entityMapping);
    broken[FileKind::Bindings] = Present{R"({"bindings":{"ok":{"kind":"arrow_left"}}})"};
    broken[FileKind::Profiles] = Missing{};
    const auto repaired = loaded(broken);
    EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(repaired, fields(repaired))));
}

TEST(ConfigProtection, StrictVsLocal)
{
    expectFailure(withFile(FileKind::Bindings, Present{R"({"secondary_bindings":[]})"}),
                  FileKind::Bindings, Stage::Validate, Reason::InvalidDocument);
    const auto isolatedSource = withFile(FileKind::Bindings, Present{R"({"secondary_bindings":{"ok":null,
        "left":{"unknown_trigger":{"kind":"unknown"}}}})"});
    auto input = isolatedSource;
    set(input, FileKind::Settings, {{"remote_selection", selection(kA)}});
    const auto snapshot = loaded(input);
    EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok", Gesture::DoubleClick).actionState, ActionState::Invalid);
    EXPECT_EQ(cell(*snapshot.view().entityMapping, "left", Gesture::DoubleClick).actionState, ActionState::Missing);

    for (const auto secondary : {
        QJsonObject{{"ok", QJsonValue::Null}},
        QJsonObject{{"ok", QJsonObject{{"unknown", QJsonObject{{"kind", "return"}}}}}},
        QJsonObject{{"ok", QJsonObject{{"long_press", QJsonObject{{"kind", "voice_hold"}}}}}},
    }) {
        const QJsonObject mapping{{"bindings", QJsonObject{}}, {"secondary_bindings", secondary}, {"display_notes", QJsonObject{}}};
        set(input, FileKind::Profiles, library(6, mapping, false));
        expectFailure(input, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
    }
    for (const auto primary : {
        QJsonObject{{"ok", QJsonObject{{"kind", "voice"}}}},
        QJsonObject{{"ok", QJsonObject{{"kind", "voice_toggle"}}}},
        QJsonObject{{"ok", QJsonObject{{"kind", "voice_hold"}, {"keys", QJsonArray{"bad"}}}}},
        QJsonObject{{"ok", QJsonObject{{"kind", "key_combo"}, {"keys", QJsonArray{"a", "b"}}}}},
    }) {
        const QJsonObject mapping{{"bindings", primary}, {"secondary_bindings", QJsonObject{}}, {"display_notes", QJsonObject{}}};
        set(input, FileKind::Profiles, library(6, mapping, false));
        expectFailure(input, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
    }
    const QJsonObject mapping{{"bindings", QJsonObject{}}, {"secondary_bindings", QJsonObject{}},
        {"display_notes", QJsonObject{{"ok", QJsonObject{{"single_click", QJsonArray{}}}}}}};
    set(input, FileKind::Profiles, library(6, mapping, false));
    expectFailure(input, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
    auto row = profileRow(kApp, false, 6);
    row.insert("hotkey", "ctrl+vk_00");
    expectFailure(applicationDocument(row), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
}

std::string* qtOutput = nullptr;

void captureQt(QtMsgType, const QMessageLogContext&, const QString& message)
{
    if (qtOutput) {
        qtOutput->append(message.toUtf8().toStdString());
    }
}

class Capture {
public:
    Capture()
    {
        ::testing::internal::CaptureStdout();
        ::testing::internal::CaptureStderr();
        qtOutput = &messages_;
        previous_ = qInstallMessageHandler(captureQt);
    }

    ~Capture()
    {
        if (active_) {
            finish();
        }
    }

    std::string finish()
    {
        qInstallMessageHandler(previous_);
        qtOutput = nullptr;
        active_ = false;
        return ::testing::internal::GetCapturedStdout() + ::testing::internal::GetCapturedStderr() + messages_;
    }

private:
    QtMessageHandler previous_ = nullptr;
    std::string messages_;
    bool active_ = true;
};

TEST(ConfigProtection, NoSensitiveDiagnostics)
{
    DocumentSet source;
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)},
        {"caption", "SYNTHETIC-RECOGNITION"}, {"notes", "SYNTHETIC-CREDENTIAL"}});
    source[FileKind::Bindings] = Present{R"({"display_notes":{"ok":{"single_click":"SYNTHETIC-NOTE"}},
        "extension":[{"HID_Device_Path":"SYNTHETIC-PATH"},{"BlUeToOtH_AdDrEsS":"SYNTHETIC-ADDRESS"},
        {"Device_Token":"SYNTHETIC-TOKEN"}]})"};
    const auto original = source;
    Capture capture;
    const auto failed = decode(source, kProfile);
    const auto checkedBeforeRepair = source;
    auto repairedInput = source;
    repairedInput[FileKind::Bindings] = Present{R"({"display_notes":{"ok":{"single_click":"SYNTHETIC-NOTE"}}})"};
    const auto repairedBaseline = repairedInput;
    const auto repaired = decode(repairedInput, kProfile);
    std::optional<PrepareResult> edit;
    if (const auto* snapshot = std::get_if<Snapshot>(&repaired)) {
        edit = prepare(*snapshot, fields(*snapshot, {SetNote{entity(Gesture::SingleClick),
            std::string("\xff") + "SYNTHETIC-NEW-NOTE"}}));
    }
    const auto output = capture.finish();
    for (const auto marker : {"SYNTHETIC-RECOGNITION", "SYNTHETIC-CREDENTIAL", "SYNTHETIC-NOTE",
                              "SYNTHETIC-PATH", "SYNTHETIC-ADDRESS", "SYNTHETIC-TOKEN", "SYNTHETIC-NEW-NOTE", kA}) {
        EXPECT_TRUE(output.find(marker) == std::string::npos);
    }
    EXPECT_TRUE(isIssue(failed, FileKind::Bindings, Stage::Validate, Reason::ForbiddenIdentity));
    ASSERT_TRUE(edit);
    EXPECT_TRUE(isIssue(*edit, FileKind::Bindings, Stage::Merge, Reason::InvalidChange));
    for (const auto file : kFiles) {
        EXPECT_TRUE(unchanged(original[file], checkedBeforeRepair[file]));
        EXPECT_TRUE(unchanged(original[file], source[file]));
        EXPECT_TRUE(unchanged(repairedBaseline[file], repairedInput[file]));
    }
}


TEST(ConfigProtection, NestedVersions)
{
    const std::array<QJsonValue, 4> versions{QJsonValue::Undefined, true, "1", 2};
    for (const auto& version : versions) {
        for (const auto file : {FileKind::Settings, FileKind::Bindings}) {
            auto wrapper = QJsonObject{{"records", QJsonObject{}}, {"unassigned", QJsonObject{}}};
            if (!version.isUndefined()) {
                wrapper.insert("schema", version);
            }
            const auto reason = version.isDouble() ? Reason::UnsupportedVersion : Reason::InvalidDocument;
            expectFailure(withFile(file, Present{jsonBytes({{"remote_settings", wrapper}})}),
                          file, Stage::Validate, reason);
        }
        auto selected = selection(kA);
        if (version.isUndefined()) {
            selected.remove("schema");
        } else {
            selected.insert("schema", version);
        }
        const auto reason = version.isDouble() ? Reason::UnsupportedVersion : Reason::InvalidDocument;
        expectFailure(withFile(FileKind::Settings, Present{jsonBytes({{"remote_selection", selected}})}),
                      FileKind::Settings, Stage::Validate, reason);
    }
    auto missingDevices = selection(kA);
    missingDevices.remove("devices");
    expectFailure(withFile(FileKind::Settings, Present{jsonBytes({{"remote_selection", missingDevices}})}),
                  FileKind::Settings, Stage::Validate, Reason::InvalidSelection);
}

TEST(ConfigProtection, PreviewLayers)
{
    const auto main = QJsonObject{{"ok", QJsonObject{{"kind", "voice_hold_2"}}},
                                  {"up", QJsonObject{{"kind", "return"}}}};
    const auto notes = QJsonObject{{"ok", QJsonObject{{"single_click", "Reserved note"},
                                                       {"double_click", "Mode note"}}}};
    const auto second = QJsonObject{{"ok", QJsonObject{{"double_click", QJsonObject{{"kind", "voice_mode_cycle"}}}}}};
    auto appRow = profileRow(kApp, false, 6);
    appRow.insert("mapping", QJsonObject{{"bindings", main}, {"secondary_bindings", second}, {"display_notes", notes}});
    auto global = profileRow(kGlobal, true, 6);
    auto globalMap = global["mapping"].toObject();
    auto globalMain = globalMap["bindings"].toObject();
    globalMain.insert("ok", main.value("ok"));
    globalMain.insert("up", main.value("up"));
    globalMap.insert("bindings", globalMain);
    globalMap.insert("secondary_bindings", second);
    globalMap.insert("display_notes", notes);
    global.insert("mapping", globalMap);

    auto entityMain = main;
    entityMain.insert("left", QJsonObject{{"kind", "key_combo"}, {"keys", QJsonArray{"a", "b"}}});
    auto entityNotes = notes;
    entityNotes.insert("up", QJsonObject{{"single_click", QJsonArray{}}});
    const QJsonObject entityRow{{"bindings", entityMain}, {"secondary_bindings", second}, {"display_notes", entityNotes}};
    const QJsonObject goodRows{{kA, entityRow}, {kB, QJsonObject{}}};
    auto badRows = goodRows;
    badRows.insert(kB, QJsonObject{{"bindings", QJsonArray{}}});
    auto wrapper = QJsonObject{{"schema", 1}, {"records", badRows}, {"unassigned", QJsonObject{}}};
    DocumentSet input;
    set(input, FileKind::Settings, {{"remote_selection", selection(kA)}});
    set(input, FileKind::Bindings, {{"remote_settings", wrapper}});
    set(input, FileKind::Profiles, {{"schema_version", 6}, {"profiles", QJsonArray{global, appRow}},
                                    {"applied", "automatic"}});
    const auto result = decode(input, kProfile);
    ASSERT_TRUE(isIssue(result, FileKind::Bindings, Stage::Validate, Reason::InvalidDocument));
    const auto& preview = std::get<LoadFailure>(result).preview;
    ASSERT_TRUE(preview.entityMapping && preview.library);
    ASSERT_EQ(preview.library->profiles.size(), 2u);
    for (const auto* mapping : {&*preview.entityMapping, &preview.library->profiles[0].mapping,
                                &preview.library->profiles[1].mapping}) {
        for (const auto trigger : {Gesture::SingleClick, Gesture::DoubleClick}) {
            const auto& hidden = cell(*mapping, "ok", trigger);
            EXPECT_EQ(hidden.actionState, ActionState::Missing);
            EXPECT_EQ(hidden.actionSource, Source::Absent);
            EXPECT_EQ(hidden.noteState, NoteState::Missing);
            EXPECT_FALSE(hidden.legacyOnly || hidden.action || hidden.note);
        }
        expectOrdinary(cell(*mapping, "up"), "return", Source::Stored);
    }
    EXPECT_FALSE(cell(*preview.entityMapping, "left").legacyOnly);
    EXPECT_EQ(cell(*preview.entityMapping, "left").actionState, ActionState::Missing);
    EXPECT_EQ(cell(*preview.entityMapping, "right").actionState, ActionState::Missing);
    EXPECT_EQ(cell(*preview.entityMapping, "up").noteState, NoteState::Missing);
    const auto defaults = loaded({});
    EXPECT_EQ(preview.library->profiles[1].effectiveCell(defaults.view().profileTemplate, {"left"},
                  Gesture::SingleClick).actionState, ActionState::Missing);
    wrapper.insert("unassigned", QJsonArray{});
    set(input, FileKind::Bindings, {{"remote_settings", wrapper}});
    EXPECT_FALSE(std::get<LoadFailure>(decode(input, kProfile)).preview.entityMapping);
    wrapper.insert("unassigned", QJsonObject{});
    wrapper.insert("records", goodRows);
    set(input, FileKind::Bindings, {{"remote_settings", wrapper}});
    const auto fixed = loaded(input);
    for (const auto* mapping : {&*fixed.view().entityMapping, &fixed.view().library.profiles[0].mapping,
                                &fixed.view().library.profiles[1].mapping}) {
        EXPECT_EQ(cell(*mapping, "ok").actionState, ActionState::VoiceReserved);
        EXPECT_FALSE(cell(*mapping, "ok").action);
    }
}


TEST(ConfigProtection, UnicodeContexts)
{
    auto source = withFile(FileKind::Settings, Present{R"({"extension":[{"addreß":"Synthetic"}]})"});
    expectFailure(source, FileKind::Settings, Stage::Validate, Reason::ForbiddenIdentity);
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}});
    for (const bool kelvin : {false, true}) {
        const std::string token = kelvin ? "K" : "ſ";
        source[FileKind::Bindings] = Present{R"({"bindings":{"ok":{"kind":"key_combo","keys":[")"
            + token + R"("]}}})"};
        const auto snapshot = loaded(source);
        const auto& stored = cell(*snapshot.view().entityMapping, "ok");
        EXPECT_EQ(stored.legacyOnly, !kelvin);
        ASSERT_TRUE(stored.action && stored.action->keys);
        EXPECT_TRUE(stored.action->keys->at(0) == token);
        const auto action = QJsonObject{{"kind", "key_combo"}, {"keys", QJsonArray{QString::fromUtf8(token.c_str())}}};
        auto app = profileRow(kApp, false, 6);
        auto mapping = app["mapping"].toObject();
        mapping.insert("bindings", QJsonObject{{"ok", action}});
        app.insert("mapping", mapping);
        const auto input = applicationDocument(app);
        if (kelvin) {
            EXPECT_TRUE(std::holds_alternative<Snapshot>(decode(input, kProfile)));
        } else {
            expectFailure(input, FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
        }
    }
    auto app = profileRow(kApp, false, 6);
    const auto padding = QString(QChar(0x00a0));
    const auto scalar = QString::fromUtf8("𞅂");
    app.insert("name", padding + scalar.repeated(64) + padding);
    app.insert("process", padding + QChar(0xfeff) + padding);
    const auto snapshot = loaded(applicationDocument(app));
    const auto& row = snapshot.view().library.profiles.front();
    EXPECT_TRUE(row.process == "\xef\xbb\xbf");
    EXPECT_EQ(row.name.size(), 64u * 4u);
    app.insert("name", scalar.repeated(65));
    expectFailure(applicationDocument(app), FileKind::Profiles, Stage::Validate, Reason::InvalidDocument);
}


void failPreviewProjection(const detail::SnapshotState&, Preview&)
{
    throw std::bad_alloc();
}

void limitPreviewProjection(const detail::SnapshotState&, Preview&)
{
    throw Reason::Capacity;
}

void checkPreviewCapacity(const DocumentSet& source, FileKind project, FileKind previous,
                          Stage previousStage, Reason previousReason)
{
    auto projection = detail::defaultPreviewProjection();
    projection.stages[static_cast<std::size_t>(project)] =
        project == FileKind::Profiles ? limitPreviewProjection : failPreviewProjection;
    const auto result = detail::decodeWithPreviewProjection(source, kProfile, projection);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(result));
    const auto& failure = std::get<LoadFailure>(result);
    const auto& preview = failure.preview;
    EXPECT_FALSE(preview.desktop || preview.active || preview.entityMapping || preview.library);
    EXPECT_TRUE(preview.available.empty());
    const Issue original{previous, previousStage, previousReason};
    const Issue capacity{project, Stage::Project, Reason::Capacity};
    ASSERT_EQ(failure.issues.size(), project == previous ? 1u : 2u);
    const bool firstIsCapacity = project < previous;
    const auto& first = firstIsCapacity ? capacity : original;
    EXPECT_EQ(failure.issues[0].file, first.file);
    EXPECT_EQ(failure.issues[0].stage, first.stage);
    EXPECT_EQ(failure.issues[0].reason, first.reason);
    if (project != previous) {
        const auto& second = firstIsCapacity ? original : capacity;
        EXPECT_EQ(failure.issues[1].file, second.file);
        EXPECT_EQ(failure.issues[1].stage, second.stage);
        EXPECT_EQ(failure.issues[1].reason, second.reason);
    }
    const auto normal = decode(source, kProfile);
    ASSERT_TRUE(std::holds_alternative<LoadFailure>(normal));
    EXPECT_TRUE(std::get<LoadFailure>(normal).preview.active);
}

TEST(ConfigProtection, PreviewCapacity)
{
    DocumentSet source;
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}});
    set(source, FileKind::Bindings, {{"bindings", QJsonObject{{"ok", QJsonObject{{"kind", "return"}}}}}});
    source[FileKind::Profiles] = ReadError{};
    checkPreviewCapacity(source, FileKind::Settings, FileKind::Profiles, Stage::Read, Reason::ReadFailed);
    checkPreviewCapacity(source, FileKind::Bindings, FileKind::Profiles, Stage::Read, Reason::ReadFailed);
    const auto healthy = source[FileKind::Bindings];
    source[FileKind::Bindings] = ReadError{};
    set(source, FileKind::Profiles, library(6));
    checkPreviewCapacity(source, FileKind::Profiles, FileKind::Bindings, Stage::Read, Reason::ReadFailed);
    source[FileKind::Bindings] = healthy;
    auto selected = selection(kA);
    selected.remove("devices");
    set(source, FileKind::Settings, {{"remote_selection", selected}});
    auto projection = detail::defaultPreviewProjection();
    projection.stages[0] = failPreviewProjection;
    const auto result = detail::decodeWithPreviewProjection(source, kProfile, projection);
    EXPECT_TRUE(isIssue(result, FileKind::Settings, Stage::Validate, Reason::InvalidSelection));
    EXPECT_FALSE(std::get<LoadFailure>(result).preview.desktop);
    set(source, FileKind::Settings, {{"remote_selection", selection(kA)}});
    EXPECT_TRUE(std::holds_alternative<Snapshot>(decode(source, kProfile)));
}

} // namespace
} // namespace motedeck::config::test
