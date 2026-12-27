#include "config/candidate_verification.h"

#include <algorithm>

namespace motedeck::config::detail {
namespace {

const Issue mismatch(FileKind file)
{
    return {file, Stage::Verify, Reason::VerificationFailed};
}

bool identical(const Json* original, const Json* actual)
{
    if (!original || !actual) {
        return original == actual;
    }
    return original->type == actual->type && original->original == actual->original
        && original->originalName == actual->originalName;
}

bool replacementMatches(const Json& expected, const Json& actual)
{
    if (!expected.originalName.empty() && expected.originalName != actual.originalName) {
        return false;
    }
    if (!expected.original.empty()) {
        return expected.original == actual.original;
    }
    if (expected.type != actual.type || expected.children.size() != actual.children.size()) {
        return false;
    }
    if (expected.type == JsonType::Object) {
        for (std::size_t index = 0; index < expected.children.size(); ++index) {
            const auto& child = expected.children[index];
            const auto& match = actual.children[index];
            if (child.name != match.name || !replacementMatches(child, match)) {
                return false;
            }
        }
        return true;
    }
    if (expected.type == JsonType::Array) {
        return std::equal(expected.children.begin(), expected.children.end(), actual.children.begin(), replacementMatches);
    }
    return equal(expected, actual);
}

bool matches(const Json* original, const ExpectedNode& expected, const Json* actual);

const Json* takeMember(const Json& object, std::string_view name, std::size_t& position)
{
    if (position == object.children.size() || object.children[position].name != name) {
        return nullptr;
    }
    return &object.children[position++];
}

bool matchesObject(const Json* original, const ExpectedNode& expected, const Json& actual)
{
    if (actual.type != JsonType::Object) {
        return false;
    }
    std::size_t position = 0;
    if (original) {
        for (const auto& oldChild : original->children) {
            const auto* newChild = takeMember(actual, oldChild.name, position);
            const auto change = expected.members.find(oldChild.name);
            if (change == expected.members.end() ? !identical(&oldChild, newChild)
                                                 : !matches(&oldChild, change->second, newChild)) {
                return false;
            }
            if (newChild && oldChild.originalName != newChild->originalName) {
                return false;
            }
        }
    }
    for (const auto& name : expected.orderedMembers) {
        if (original && original->find(name)) {
            continue;
        }
        if (!matches(nullptr, expected.members.at(name), takeMember(actual, name, position))) {
            return false;
        }
    }
    return position == actual.children.size();
}

bool matches(const Json* original, const ExpectedNode& expected, const Json* actual)
{
    if (expected.removed) {
        return !actual;
    }
    if (expected.replacement) {
        return actual && replacementMatches(*expected.replacement, *actual);
    }
    if (!expected.entries.empty()) {
        if (!hasType(original, JsonType::Array) || !hasType(actual, JsonType::Array)
            || original->children.size() != actual->children.size()) {
            return false;
        }
        for (std::size_t index = 0; index < original->children.size(); ++index) {
            const auto& before = original->children[index];
            const auto& after = actual->children[index];
            const auto edit = expected.entries.find(index);
            if (edit == expected.entries.end() ? !identical(&before, &after)
                                               : !matches(&before, edit->second, &after)) {
                return false;
            }
        }
        return expected.entries.rbegin()->first < original->children.size();
    }
    if (!actual && expected.pruneEmpty) {
        return matchesObject(original, expected, object());
    }
    if (!actual || (expected.pruneEmpty && actual->children.empty())) {
        return false;
    }
    return matchesObject(original, expected, *actual);
}

bool sameImage(const FileImage& before, const FileImage& after)
{
    if (const auto* present = std::get_if<Present>(&before)) {
        const auto* actual = std::get_if<Present>(&after);
        return actual && present->bytes == actual->bytes;
    }
    return std::holds_alternative<Missing>(before) && std::holds_alternative<Missing>(after);
}

} // namespace

ExpectedNode& ExpectedNode::member(std::string_view name)
{
    return members[std::string(name)];
}

ExpectedNode& ExpectedChange::root(FileKind file)
{
    auto& node = roots[static_cast<std::size_t>(file)];
    return node ? *node : node.emplace();
}

bool sameSelection(const Selection& left, const Selection& right)
{
    return left.savedActive == right.savedActive && left.devices.size() == right.devices.size()
        && std::equal(left.devices.begin(), left.devices.end(), right.devices.begin(),
            [](const DeviceRow& a, const DeviceRow& b) { return a.key == b.key && a.profile == b.profile; });
}

std::optional<Issue> verifyAgainstOriginal(const SnapshotState& original, const ExpectedChange& expectation,
                                          const SnapshotState& confirmed, const std::vector<Candidate>& candidates)
{
    std::size_t index = 0;
    for (const auto file : kCandidateOrder) {
        const auto& expected = expectation.roots[static_cast<std::size_t>(file)];
        if (!expected) {
            if (!sameImage(original.documents[file], confirmed.documents[file])) {
                return mismatch(file);
            }
            continue;
        }
        const auto* before = std::get_if<Present>(&original.documents[file]);
        const auto* after = std::get_if<Present>(&confirmed.documents[file]);
        if (index == candidates.size() || candidates[index].file != file || !after
            || (before && hasBom(before->bytes)) != hasBom(after->bytes)
            || (hasBom(after->bytes) && hasBom(std::string_view(after->bytes).substr(3)))
            || candidates[index].bytes != after->bytes
            || !matches(before ? &root(original, file) : nullptr, *expected, &root(confirmed, file))) {
            return mismatch(file);
        }
        ++index;
    }
    if (index != candidates.size()) {
        return mismatch(candidates[index].file);
    }
    if (!sameSelection(expectation.selection, confirmed.selection)) {
        return mismatch(FileKind::Settings);
    }
    return std::nullopt;
}

} // namespace motedeck::config::detail
