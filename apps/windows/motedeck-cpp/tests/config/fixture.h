#pragma once

#include "config/changes.h"

#include <gtest/gtest.h>

#include <QJsonObject>
#include <QTemporaryDir>

namespace motedeck::config::test {

inline constexpr char kProfile[] = "chromecast-remote";
inline constexpr char kContainerA[] = "11111111-1111-4111-8111-111111111111";
inline constexpr char kContainerB[] = "22222222-2222-4222-8222-222222222222";
inline constexpr char kA[] = "5c9c4cb92e474060c466c423cc41f0c38d97ce4d391bcadcdd4f06e252887dad";
inline constexpr char kB[] = "7f08b04d0fae680a96c1392a3c95e652587516d72485b4b3c84ccb13ed7866d7";
inline constexpr char kOther[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
inline constexpr char kRetired[] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
inline constexpr char kSimulation[] = "c3deaf3a900eb588360bffa1f485ca8d980bb7e84931615a2cbd3dc163767fce";
inline constexpr char kApp[] = "aaaaaaaa-0000-4000-a000-000000000001";
inline constexpr char kGlobal[] = "aaaaaaaa-0000-4000-a000-000000000002";
inline constexpr std::array<FileKind, 3> kFiles{FileKind::Settings, FileKind::Bindings, FileKind::Profiles};

QJsonObject selection(const char* active, bool two = true, bool other = false);
QJsonObject profileRow(const char* id, bool global, int version);
QJsonObject library(int version, QJsonObject appMapping = {}, bool global = true);
std::string jsonBytes(const QJsonObject& node);
QJsonObject document(const DocumentSet& source, FileKind file);
const std::string& bytes(const DocumentSet& source, FileKind file);
bool unchanged(const FileImage& left, const FileImage& right);
void set(DocumentSet& source, FileKind file, const QJsonObject& value);
Snapshot loaded(const DocumentSet& source);
ChangeSet fields(const Snapshot& snapshot, std::vector<FieldChange> operations = {});
ChangeSet choose(const Snapshot& snapshot, const char* key);
ChangeSet remove(const Snapshot& snapshot, const char* key);
MappingTarget entity(Gesture gesture, const char* key = "ok");
MappingTarget app(Gesture gesture, const char* key = "ok", const char* id = kApp);
ActionData action(const char* kind);
ActionData chord(std::initializer_list<std::string> tokens);
const MappingCell& cell(const MappingView& mapping, const char* key, Gesture gesture = Gesture::SingleClick);
bool isIssue(const PrepareResult& result, std::optional<FileKind> file, Stage stage, Reason reason);
bool isIssue(const DecodeResult& result, std::optional<FileKind> file, Stage stage, Reason reason);
QJsonObject objectFromJson(const char* json);
QJsonObject legacyActions();
const std::array<const char*, 6>& invalidLegacyActions();
void expectLegacyActions(const MappingView& mapping);
void expectSameView(const SnapshotView& left, const SnapshotView& right);
void expectOrdinary(const MappingCell& value, const char* kind, Source source);

class DiskFixture : public ::testing::Test {
protected:
    void roundTrip(DocumentSet& input, const Prepared& candidate);
    DocumentSet seed(const DocumentSet& input);

private:
    void write(const QString& directory, const DocumentSet& source);
    DocumentSet read(const QString& directory);
    QTemporaryDir root_;
    QString sourceDir_;
    int seedIndex_ = 0;
    DocumentSet original_;
};

} // namespace motedeck::config::test
