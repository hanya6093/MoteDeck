#include "fixture.h"

#include <QJsonArray>

namespace motedeck::config::test {
namespace {

class RemoteRecords : public DiskFixture {
protected:
    Snapshot change(DocumentSet& source, const ChangeSet& changes)
    {
        const auto result = prepare(loaded(source), changes);
        if (const auto* prepared = std::get_if<Prepared>(&result)) {
            roundTrip(source, *prepared);
        } else {
            ADD_FAILURE() << "Expected a selection candidate";
        }
        return loaded(source);
    }
};

QJsonObject records(const QJsonObject& rows, const QJsonObject& unassigned = {})
{
    return {{"schema", 1}, {"records", rows}, {"unassigned", unassigned}};
}

QJsonObject bindingNote(const char* note)
{
    return {{"display_notes", QJsonObject{{"ok", QJsonObject{{"single_click", note}}}}}};
}

QJsonObject recordFor(const DocumentSet& source, FileKind file, const char* key)
{
    return document(source, file).value("remote_settings").toObject().value("records").toObject().value(key).toObject();
}

void expectUniqueSelection(const DocumentSet& source, const char* key, bool selected = true)
{
    const auto settings = document(source, FileKind::Settings);
    EXPECT_TRUE(settings.value("remote_selection").isObject());
    EXPECT_TRUE(settings.value("remote_selection").toObject().value("active").toString() == (selected ? key : ""));
    EXPECT_FALSE(settings.contains("_remote_settings_owner"));
    EXPECT_FALSE(settings.contains("selected_device_profile"));
    EXPECT_FALSE(settings.contains("output_endpoint_name"));
    if (std::holds_alternative<Present>(source[FileKind::Bindings])) {
        const auto bindings = document(source, FileKind::Bindings);
        EXPECT_FALSE(bindings.contains("_remote_settings_owner"));
        EXPECT_FALSE(bindings.contains("remote_selection"));
        EXPECT_FALSE(bindings.contains("display_notes"));
    }
}

TEST_F(RemoteRecords, SelectSwitchReadd)
{
    for (const int migration : {0, 1, 2}) {
        SCOPED_TRACE(migration);
        const bool settingsMigrated = migration == 1;
        const bool bindingsMigrated = migration == 2;
        DocumentSet base;
        const QJsonObject endpoint{{"output_endpoint_name", "Endpoint A"}, {"output_endpoint_host_api", "Synthetic"}};
        QJsonObject settings = settingsMigrated ? QJsonObject{{"remote_settings", records({{kA, endpoint}})}} : endpoint;
        settings.insert("remote_selection", selection(kA, false, true));
        settings.insert("selected_device_profile", kProfile);
        set(base, FileKind::Settings, settings);
        const auto note = bindingNote("A note");
        set(base, FileKind::Bindings, !bindingsMigrated ? note
            : QJsonObject{{"remote_settings", records({{kA, note}, {kRetired, bindingNote("Retired note")}})}});
        auto input = seed(base);
        auto snapshot = loaded(input);
        EXPECT_TRUE(std::holds_alternative<NoChange>(prepare(snapshot, choose(snapshot, kA))));
        EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "A note");
        snapshot = change(input, choose(snapshot, kB));
        ASSERT_TRUE(snapshot.view().active.has_value());
        EXPECT_TRUE(snapshot.view().active->text == kB);
        expectUniqueSelection(input, kB);
        EXPECT_TRUE(recordFor(input, FileKind::Settings, kA) == endpoint);
        EXPECT_TRUE(recordFor(input, FileKind::Settings, kB).isEmpty());
        for (const auto file : {FileKind::Settings, FileKind::Bindings}) {
            const auto rows = document(input, file).value("remote_settings").toObject().value("records").toObject();
            EXPECT_TRUE(rows.value(kB).isObject() && rows.value(kB).toObject().isEmpty());
        }
        EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").noteState, NoteState::Missing);
        snapshot = change(input, choose(snapshot, kA));
        EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "A note");
        snapshot = change(input, remove(snapshot, kA));
        EXPECT_FALSE(snapshot.view().active);
        EXPECT_FALSE(snapshot.view().entityMapping);
        expectUniqueSelection(input, kA, false);
        snapshot = change(input, choose(snapshot, kA));
        EXPECT_TRUE(recordFor(input, FileKind::Settings, kA) == endpoint);
        EXPECT_TRUE(recordFor(input, FileKind::Bindings, kA) == note);
        const auto rows = document(input, FileKind::Settings).value("remote_selection").toObject().value("devices").toArray();
        ASSERT_EQ(rows.size(), 3);
        EXPECT_TRUE(rows.at(0).toObject().value("key").toString() == kOther);
        EXPECT_TRUE(rows.at(1).toObject().value("key").toString() == kB);
        EXPECT_TRUE(rows.at(2).toObject().value("key").toString() == kA);
        if (bindingsMigrated) {
            EXPECT_TRUE(recordFor(input, FileKind::Bindings, kRetired) == bindingNote("Retired note"));
        }
    }
}

TEST_F(RemoteRecords, UnassignedAndOtherModels)
{
    for (const auto owner : {"", kOther}) {
        DocumentSet base;
        const auto endpoint = QJsonObject{{"output_endpoint_name", "Old endpoint"}, {"remote_recording_limit_seconds", 120}};
        auto settings = endpoint;
        settings.insert("remote_selection", selection(owner, true, true));
        set(base, FileKind::Settings, settings);
        const auto note = bindingNote("Legacy note");
        set(base, FileKind::Bindings, note);
        auto input = seed(base);
        auto snapshot = loaded(input);
        EXPECT_FALSE(snapshot.view().active);
        snapshot = change(input, choose(snapshot, kA));
        EXPECT_EQ(cell(*snapshot.view().entityMapping, "ok").noteState, NoteState::Missing);
        EXPECT_TRUE(recordFor(input, FileKind::Settings, kA).isEmpty());
        snapshot = change(input, choose(snapshot, kB));
        EXPECT_TRUE(recordFor(input, FileKind::Settings, kB).isEmpty());
        snapshot = change(input, choose(snapshot, kA));
        snapshot = change(input, remove(snapshot, kA));
        EXPECT_FALSE(snapshot.view().active);
        snapshot = change(input, choose(snapshot, kA));
        expectUniqueSelection(input, kA);
        if (*owner) {
            EXPECT_TRUE(recordFor(input, FileKind::Settings, kOther) == endpoint);
            EXPECT_TRUE(recordFor(input, FileKind::Bindings, kOther) == note);
        } else {
            EXPECT_TRUE(document(input, FileKind::Settings).value("remote_settings").toObject().value("unassigned") == endpoint);
            EXPECT_TRUE(document(input, FileKind::Bindings).value("remote_settings").toObject().value("unassigned") == note);
        }
    }
    DocumentSet base;
    set(base, FileKind::Settings, {{"remote_selection", selection(kA, false)}});
    auto input = seed(base);
    const auto initial = loaded(input);
    const auto snapshot = change(input, remove(initial, kA));
    EXPECT_FALSE(snapshot.view().active);
    EXPECT_TRUE(std::holds_alternative<Missing>(input[FileKind::Bindings]));
}

TEST_F(RemoteRecords, ExistingEndpoints)
{
    DocumentSet base;
    const QJsonObject endpointA{{"output_endpoint_name", "Endpoint A"}};
    const QJsonObject endpointB{{"output_endpoint_name", "Endpoint B"}};
    set(base, FileKind::Settings, {{"remote_selection", selection(kA)},
                                  {"remote_settings", records({{kA, endpointA}, {kB, endpointB}})}});
    set(base, FileKind::Bindings,
        {{"remote_settings", records({{kA, bindingNote("Note A")}, {kB, bindingNote("Note B")}})}});
    auto input = seed(base);
    auto snapshot = loaded(input);
    snapshot = change(input, choose(snapshot, kB));
    const auto result = prepare(snapshot, fields(snapshot, {SetNote{entity(Gesture::SingleClick), "Edited B"}}));
    ASSERT_TRUE(std::holds_alternative<Prepared>(result));
    roundTrip(input, std::get<Prepared>(result));
    snapshot = loaded(input);
    snapshot = change(input, remove(snapshot, kB));
    snapshot = change(input, choose(snapshot, kA));
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "Note A");
    snapshot = change(input, choose(snapshot, kB));
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "Edited B");
    expectUniqueSelection(input, kB);
    EXPECT_TRUE(recordFor(input, FileKind::Settings, kA) == endpointA);
    EXPECT_TRUE(recordFor(input, FileKind::Settings, kB) == endpointB);
    EXPECT_TRUE(recordFor(input, FileKind::Bindings, kA) == bindingNote("Note A"));
    EXPECT_TRUE(recordFor(input, FileKind::Bindings, kB) == bindingNote("Edited B"));
}


TEST_F(RemoteRecords, RemoveInactive)
{
    for (const auto active : {kA, kOther, ""}) {
        DocumentSet base;
        auto settings = QJsonObject{{"remote_selection", selection(active, true, true)},
                                    {"selected_device_profile", "Saved hint"},
                                    {"output_endpoint_name", "Flat endpoint"}};
        set(base, FileKind::Settings, settings);
        set(base, FileKind::Bindings, bindingNote("Saved note"));
        auto input = seed(base);
        const auto original = loaded(input);
        const auto result = prepare(original, remove(original, kB));
        ASSERT_TRUE(std::holds_alternative<Prepared>(result));
        const auto& candidate = std::get<Prepared>(result);
        ASSERT_EQ(candidate.candidates.size(), 1u);
        EXPECT_EQ(candidate.candidates.front().file, FileKind::Settings);
        roundTrip(input, candidate);
        auto expectedSelection = selection(active, false, true);
        settings.insert("remote_selection", expectedSelection);
        settings.insert("schema_version", 18);
        EXPECT_TRUE(document(input, FileKind::Settings) == settings);
        EXPECT_TRUE(unchanged(base[FileKind::Bindings], input[FileKind::Bindings]));
    }
    DocumentSet base;
    const QJsonObject endpoints{{kA, QJsonObject{}}, {kB, QJsonObject{{"output_endpoint_name", "Endpoint B"}}}};
    set(base, FileKind::Settings, {{"remote_selection", selection(kA)},
                                 {"remote_settings", records(endpoints)}});
    set(base, FileKind::Bindings, {{"remote_settings", records({{kB, bindingNote("Stored B")}})}});
    auto input = seed(base);
    auto snapshot = loaded(input);
    snapshot = change(input, remove(snapshot, kB));
    EXPECT_TRUE(recordFor(input, FileKind::Settings, kB) == endpoints.value(kB).toObject());
    EXPECT_TRUE(unchanged(base[FileKind::Bindings], input[FileKind::Bindings]));
    snapshot = change(input, choose(snapshot, kB));
    EXPECT_TRUE(cell(*snapshot.view().entityMapping, "ok").note == "Stored B");
    EXPECT_TRUE(recordFor(input, FileKind::Settings, kB) == endpoints.value(kB).toObject());
}

} // namespace
} // namespace motedeck::config::test
