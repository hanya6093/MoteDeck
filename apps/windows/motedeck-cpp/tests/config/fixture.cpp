#include "fixture.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace motedeck::config::test {
namespace {

const char* name(FileKind file)
{
    switch (file) {
    case FileKind::Settings: return "config.json";
    case FileKind::Bindings: return "key_bindings.json";
    case FileKind::Profiles: return "app_profiles.chromecast-remote.json";
    }
    return "";
}

QJsonObject row(const char* key, const char* profile)
{
    return {{"key", key}, {"profile", profile}};
}

bool matches(const Issue& issue, std::optional<FileKind> file, Stage stage, Reason reason)
{
    return issue.file == file && issue.stage == stage && issue.reason == reason;
}

} // namespace

QJsonObject selection(const char* active, bool two, bool other)
{
    QJsonArray devices{row(kA, kProfile)};
    if (two) {
        devices.append(row(kB, kProfile));
    }
    if (other) {
        devices.append(row(kOther, "other-model"));
    }
    return {{"schema", 1}, {"devices", devices}, {"active", active}};
}

QJsonObject profileRow(const char* id, bool global, int version)
{
    QJsonObject primary;
    if (global) {
        for (const char* key : {"up", "left", "ok", "right", "down", "back", "home", "volume_mute",
                "youtube", "netflix", "power", "input_source", "volume_up", "volume_down", "mic"}) {
            primary.insert(key, QJsonObject{{"kind", "disabled"}});
        }
    }
    QJsonObject mapping{{"bindings", primary}, {"secondary_bindings", QJsonObject{}},
                        {"display_notes", QJsonObject{}}};
    QJsonObject result{{"id", id}, {"name", global ? "Global sample" : "App sample"},
                       {"scope", global ? "global" : "app"},
                       {"process", global ? "" : "sample.exe"}, {"hotkey", ""},
                       {"mapping", mapping}};
    if (version >= 5) {
        result.insert("voice_input_source", "remote");
        result.insert("voice_local_input_device", "Synthetic device note");
    }
    if (version >= 6) {
        result.insert("voice_keys", QJsonArray{});
    }
    return result;
}

QJsonObject library(int version, QJsonObject appMapping, bool global)
{
    auto application = profileRow(kApp, false, version);
    if (!appMapping.isEmpty()) {
        application.insert("mapping", appMapping);
    }
    QJsonArray rows;
    if (global) {
        rows.append(profileRow(kGlobal, true, version));
    }
    rows.append(application);
    return {{"schema_version", version}, {"profiles", rows}, {"applied", version == 4 ? "automatic" : kApp}};
}

DocumentSet DiskFixture::seed(const DocumentSet& input)
{
    if (!root_.isValid()) {
        throw std::runtime_error("Synthetic fixture directory failed");
    }
    sourceDir_ = root_.filePath(QStringLiteral("source-%1").arg(++seedIndex_));
    if (!QDir().mkpath(sourceDir_)) {
        throw std::runtime_error("Synthetic fixture setup failed");
    }
    write(sourceDir_, input);
    original_ = read(sourceDir_);
    for (const auto slot : kFiles) {
        EXPECT_TRUE(unchanged(original_[slot], input[slot]));
    }
    return original_;
}

void DiskFixture::roundTrip(DocumentSet& input, const Prepared& candidate)
{
    QTemporaryDir target(root_.filePath("candidate-XXXXXX"));
    ASSERT_TRUE(target.isValid());
    DocumentSet expected = input;
    std::array<bool, 3> changed{};
    int lastOrder = -1;
    for (const auto& replacement : candidate.candidates) {
        const int order = replacement.file == FileKind::Settings ? 2
            : (replacement.file == FileKind::Bindings ? 0 : 1);
        EXPECT_GT(order, lastOrder);
        lastOrder = order;
        changed[static_cast<std::size_t>(replacement.file)] = true;
        ASSERT_FALSE(replacement.bytes.empty());
        expected[replacement.file] = Present{replacement.bytes};
        const auto independent = document(expected, replacement.file);
        EXPECT_FALSE(independent.isEmpty());
    }
    write(target.path(), expected);
    auto reloaded = read(target.path());
    const auto source = read(sourceDir_);
    for (const auto slot : kFiles) {
        EXPECT_TRUE(unchanged(source[slot], original_[slot]));
        EXPECT_TRUE(unchanged(reloaded[slot], expected[slot]));
        if (!changed[static_cast<std::size_t>(slot)]) {
            EXPECT_TRUE(unchanged(reloaded[slot], input[slot]));
        }
    }
    const auto snapshot = loaded(reloaded);
    expectSameView(snapshot.view(), candidate.expectedView);
    input = std::move(reloaded);
}

void DiskFixture::write(const QString& directory, const DocumentSet& source)
{
    for (const auto slot : kFiles) {
        const auto* present = std::get_if<Present>(&source[slot]);
        if (!present) {
            EXPECT_TRUE(std::holds_alternative<Missing>(source[slot]));
            continue;
        }
        QFile file(QDir(directory).filePath(name(slot)));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        const auto size = static_cast<qint64>(present->bytes.size());
        ASSERT_EQ(file.write(present->bytes.data(), size), size);
    }
}

DocumentSet DiskFixture::read(const QString& directory)
{
    DocumentSet source;
    for (const auto slot : kFiles) {
        QFile file(QDir(directory).filePath(name(slot)));
        if (file.exists()) {
            if (!file.open(QIODevice::ReadOnly)) {
                throw std::runtime_error("Synthetic fixture open failed");
            }
            const auto data = file.readAll();
            if (file.error() != QFileDevice::NoError) {
                throw std::runtime_error("Synthetic fixture read failed");
            }
            source[slot] = Present{data.toStdString()};
        }
    }
    return source;
}

std::string jsonBytes(const QJsonObject& node)
{
    return QJsonDocument(node).toJson(QJsonDocument::Compact).toStdString();
}

QJsonObject document(const DocumentSet& source, FileKind file)
{
    const auto& image = bytes(source, file);
    const auto data = QByteArray::fromRawData(image.data(), static_cast<int>(image.size()));
    QJsonParseError error{};
    const auto parsed = QJsonDocument::fromJson(data, &error);
    EXPECT_EQ(error.error, QJsonParseError::NoError);
    EXPECT_TRUE(parsed.isObject());
    return parsed.object();
}

const std::string& bytes(const DocumentSet& source, FileKind file)
{
    const auto* image = std::get_if<Present>(&source[file]);
    if (!image) {
        throw std::runtime_error("Expected a synthetic file");
    }
    return image->bytes;
}

bool unchanged(const FileImage& left, const FileImage& right)
{
    if (left.index() != right.index()) {
        return false;
    }
    const auto* data = std::get_if<Present>(&left);
    return !data || data->bytes == std::get<Present>(right).bytes;
}

void set(DocumentSet& source, FileKind file, const QJsonObject& value)
{
    source[file] = Present{jsonBytes(value)};
}

Snapshot loaded(const DocumentSet& source)
{
    auto result = decode(source, kProfile);
    if (auto* snapshot = std::get_if<Snapshot>(&result)) {
        return *snapshot;
    }
    ADD_FAILURE() << "Synthetic document failed to load";
    for (const auto& issue : std::get<LoadFailure>(result).issues) {
        ADD_FAILURE() << "Slot " << (issue.file ? static_cast<int>(*issue.file) : -1)
                      << ", stage " << static_cast<int>(issue.stage) << ", reason " << static_cast<int>(issue.reason);
    }
    throw std::runtime_error("Synthetic load failed");
}

ChangeSet fields(const Snapshot& snapshot, std::vector<FieldChange> operations)
{
    return {kProfile, snapshot.view().active, std::move(operations)};
}

ChangeSet choose(const Snapshot& snapshot, const char* key)
{
    return {kProfile, snapshot.view().active, SelectionChange{Select{{key}, kProfile}}};
}

ChangeSet remove(const Snapshot& snapshot, const char* key)
{
    return {kProfile, snapshot.view().active, SelectionChange{Remove{{key}}}};
}

MappingTarget entity(Gesture gesture, const char* key)
{
    return {CurrentEntity{}, {key}, gesture};
}

MappingTarget app(Gesture gesture, const char* key, const char* id)
{
    return {ProfileUuid{id}, {key}, gesture};
}

ActionData action(const char* kind)
{
    ActionData result;
    result.kind = kind;
    return result;
}

ActionData chord(std::initializer_list<std::string> tokens)
{
    auto result = action("key_combo");
    result.keys = tokens;
    return result;
}

const MappingCell& cell(const MappingView& mapping, const char* key, Gesture gesture)
{
    const auto* result = mapping.find(ButtonId{key}, gesture);
    if (!result) {
        throw std::runtime_error("Synthetic fixture button lookup failed");
    }
    return *result;
}

bool isIssue(const PrepareResult& result, std::optional<FileKind> file, Stage stage, Reason reason)
{
    const auto* issue = std::get_if<Issue>(&result);
    return issue && matches(*issue, file, stage, reason);
}

bool isIssue(const DecodeResult& result, std::optional<FileKind> file, Stage stage, Reason reason)
{
    const auto* failure = std::get_if<LoadFailure>(&result);
    return failure && failure->issues.size() == 1 && matches(failure->issues.front(), file, stage, reason);
}

void expectOrdinary(const MappingCell& value, const char* kind, Source source)
{
    EXPECT_EQ(value.actionState, ActionState::Ordinary);
    EXPECT_EQ(value.actionSource, source);
    ASSERT_TRUE(value.action.has_value());
    EXPECT_TRUE(value.action->kind == kind);
}


QJsonObject objectFromJson(const char* json)
{
    QJsonParseError error{};
    const auto result = QJsonDocument::fromJson(json, &error);
    EXPECT_EQ(error.error, QJsonParseError::NoError);
    return result.object();
}

QJsonObject legacyActions()
{
    return objectFromJson(R"({
        "ok":{"kind":"return","uri":" \t "},
        "up":{"kind":"close_application","close_mode":null,"target":" \"sample.exe\" "},
        "down":{"kind":"open_application","close_mode":{"unused":1},"target":"sample.exe"},
        "left":{"kind":"focus_input","focus_mode":null},
        "right":{"kind":"focus_input","focus_mode":"point","focus_point":["0.25","1.5"]},
        "back":{"kind":"focus_input","focus_mode":"point","focus_point":[false,"-1e-1"]},
        "home":{"kind":"focus_input","focus_mode":[]},
        "power":{"kind":"composite","steps":[{"kind":"mouse_wheel_up"},{"kind":"mouse_wheel_down"}]}
    })");
}

const std::array<const char*, 6>& invalidLegacyActions()
{
    static const std::array<const char*, 6> cases{
        R"({"kind":"return","uri":"nonempty"})", R"({"kind":"return","uri":null})",
        R"({"kind":"close_application","close_mode":null})",
        R"({"kind":"focus_input","focus_mode":" "})",
        R"({"kind":"focus_input","focus_mode":"point","focus_point":["NaN","0"]})",
        R"({"kind":"composite","steps":[{"kind":"mouse_wheel_up","keys":["a"]}]})"
    };
    return cases;
}

void expectLegacyActions(const MappingView& mapping)
{
    EXPECT_FALSE(cell(mapping, "ok").action.value().uri);
    EXPECT_TRUE(cell(mapping, "up").action.value().closeMode == "specified");
    EXPECT_TRUE(cell(mapping, "up").action.value().target == "sample.exe");
    EXPECT_FALSE(cell(mapping, "down").action.value().closeMode);
    EXPECT_TRUE(cell(mapping, "left").action.value().focusMode == "auto");
    EXPECT_TRUE(cell(mapping, "home").action.value().focusMode == "auto");
    const std::array<std::string, 2> right{"0.25", "1"};
    const std::array<std::string, 2> back{"0", "0"};
    EXPECT_TRUE(cell(mapping, "right").action.value().focusPoint == right);
    EXPECT_TRUE(cell(mapping, "back").action.value().focusPoint == back);
    const auto& steps = cell(mapping, "power").action.value().steps.value();
    ASSERT_EQ(steps.size(), 2u);
    EXPECT_TRUE(steps[0].kind == "mouse_wheel_up" && steps[1].kind == "mouse_wheel_down");
}

bool sameAction(const ActionData& left, const ActionData& right)
{
    if (std::tie(left.kind, left.keys, left.injectMode, left.uri, left.device, left.op, left.label,
                 left.target, left.closeMode, left.focusMode, left.focusSignature, left.focusKeys, left.focusPoint)
        != std::tie(right.kind, right.keys, right.injectMode, right.uri, right.device, right.op, right.label,
                    right.target, right.closeMode, right.focusMode, right.focusSignature, right.focusKeys, right.focusPoint)) {
        return false;
    }
    return left.steps.has_value() == right.steps.has_value()
        && (!left.steps || (left.steps->size() == right.steps->size()
            && std::equal(left.steps->begin(), left.steps->end(), right.steps->begin(), sameAction)));
}

void expectSameMapping(const MappingView& left, const MappingView& right)
{
    ASSERT_EQ(left.buttons.size(), right.buttons.size());
    for (std::size_t index = 0; index < left.buttons.size(); ++index) {
        EXPECT_TRUE(left.buttons[index].button.text == right.buttons[index].button.text);
        for (std::size_t trigger = 0; trigger < 3; ++trigger) {
            const auto& a = left.buttons[index].gestures[trigger];
            const auto& b = right.buttons[index].gestures[trigger];
            EXPECT_TRUE(std::tie(a.actionSource, a.actionState, a.legacyOnly, a.noteSource, a.noteState, a.note)
                     == std::tie(b.actionSource, b.actionState, b.legacyOnly, b.noteSource, b.noteState, b.note));
            ASSERT_EQ(a.action.has_value(), b.action.has_value());
            if (a.action) {
                EXPECT_TRUE(sameAction(*a.action, *b.action));
            }
        }
    }
}

template <typename T>
bool sameDesktop(const DesktopValue<T>& left, const DesktopValue<T>& right)
{
    return left.value == right.value && left.source == right.source;
}

void expectSameView(const SnapshotView& left, const SnapshotView& right)
{
    EXPECT_TRUE(left.profileId == right.profileId && left.active == right.active && left.available == right.available);
    EXPECT_TRUE(sameDesktop(left.desktop.launchBridgeOnAppStart, right.desktop.launchBridgeOnAppStart));
    EXPECT_TRUE(sameDesktop(left.desktop.diagnosticTraceEnabled, right.desktop.diagnosticTraceEnabled));
    EXPECT_TRUE(sameDesktop(left.desktop.closeBehavior, right.desktop.closeBehavior));
    EXPECT_TRUE(sameDesktop(left.desktop.brandIconMode, right.desktop.brandIconMode));
    EXPECT_TRUE(sameDesktop(left.desktop.openMexiaAutoConnect, right.desktop.openMexiaAutoConnect));
    ASSERT_EQ(left.entityMapping.has_value(), right.entityMapping.has_value());
    if (left.entityMapping) {
        expectSameMapping(*left.entityMapping, *right.entityMapping);
    }
    expectSameMapping(left.profileTemplate, right.profileTemplate);
    EXPECT_TRUE(left.library.applied == right.library.applied);
    ASSERT_EQ(left.library.profiles.size(), right.library.profiles.size());
    for (std::size_t index = 0; index < left.library.profiles.size(); ++index) {
        const auto& a = left.library.profiles[index];
        const auto& b = right.library.profiles[index];
        EXPECT_TRUE(std::tie(a.id.text, a.name, a.scope, a.process, a.hotkey, a.preview)
                 == std::tie(b.id.text, b.name, b.scope, b.process, b.hotkey, b.preview));
        expectSameMapping(a.mapping, b.mapping);
    }
}

} // namespace motedeck::config::test
