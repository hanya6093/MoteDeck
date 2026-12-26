#pragma once

#include "config/changes.h"
#include "config/snapshot_internal.h"

#include <map>

namespace motedeck::config::detail {

struct ExpectedNode {
    bool removed = false;
    bool pruneEmpty = false;
    std::optional<Json> replacement;
    std::map<std::string, ExpectedNode, std::less<>> members;
    std::map<std::size_t, ExpectedNode> entries;
    std::vector<std::string_view> newFieldOrder;
    std::vector<std::string> orderedMembers;

    ExpectedNode& member(std::string_view name);
};

struct ExpectedChange {
    std::array<std::optional<ExpectedNode>, 3> roots;
    Selection selection;

    ExpectedNode& root(FileKind file);
};

bool sameSelection(const Selection& left, const Selection& right);
std::variant<ExpectedChange, Issue> planExpectation(const Snapshot& original, const ChangeSet& request);
std::optional<Issue> verifyAgainstOriginal(const SnapshotState& original, const ExpectedChange& expectation,
                                          const SnapshotState& confirmed, const std::vector<Candidate>& candidates);

} // namespace motedeck::config::detail
