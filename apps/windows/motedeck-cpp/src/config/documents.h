#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <variant>

namespace motedeck::config {

enum class FileKind { Settings, Bindings, Profiles };

enum class Stage { Read, Decode, Validate, Project, Merge, Verify };
enum class Reason {
    ReadFailed, Capacity, InvalidJson, InvalidDocument, UnsupportedVersion,
    ForbiddenIdentity, InvalidContainer, InvalidSelection, ProfileMismatch,
    OwnerMismatch, InvalidChange, ProtectedField, VerificationFailed
};

struct Issue {
    std::optional<FileKind> file;
    Stage stage;
    Reason reason;
};

struct Missing {};
struct Present { std::string bytes; };
struct ReadError {};
struct TooLarge {};
using FileImage = std::variant<Missing, Present, ReadError, TooLarge>;

struct DocumentSet {
    std::array<FileImage, 3> files;

    FileImage& operator[](FileKind file) { return files[static_cast<std::size_t>(file)]; }
    const FileImage& operator[](FileKind file) const { return files[static_cast<std::size_t>(file)]; }
};

} // namespace motedeck::config
