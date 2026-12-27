#pragma once

#include "config/snapshot.h"

#include <utility>

namespace motedeck::config {

struct Select {
    EntityKey key;
    std::string profile;
};
struct Remove { EntityKey key; };
using SelectionChange = std::variant<Select, Remove>;

using DesktopInput = std::variant<bool, CloseBehavior, int>;
struct SetDesktop {
    DesktopField field;
    DesktopInput value;
};

struct CurrentEntity {};
struct MappingTarget {
    std::variant<CurrentEntity, ProfileUuid> owner;
    ButtonId button;
    Gesture gesture;
};

struct SetAction {
    MappingTarget target;
    ActionData action;
    std::optional<std::string> injectMode;
};
struct ClearAction { MappingTarget target; };
struct SetNote { MappingTarget target; std::string note; };
struct ClearNote { MappingTarget target; };

using FieldChange = std::variant<SetDesktop, SetAction, ClearAction, SetNote, ClearNote>;
using ChangeOperations = std::variant<SelectionChange, std::vector<FieldChange>>;

struct ChangeSet {
    ChangeSet(std::string profile, std::optional<EntityKey> active, ChangeOperations requested)
        : profileId(std::move(profile)), expectedActive(std::move(active)), operations(std::move(requested))
    {
    }

    std::string profileId;
    std::optional<EntityKey> expectedActive;
    ChangeOperations operations;
};

struct NoChange {};
struct Candidate {
    FileKind file;
    std::string bytes;
};
struct Prepared {
    std::vector<Candidate> candidates;
    SnapshotView expectedView;
};

using PrepareResult = std::variant<NoChange, Prepared, Issue>;

PrepareResult prepare(const Snapshot& snapshot, const ChangeSet& changes);

} // namespace motedeck::config
