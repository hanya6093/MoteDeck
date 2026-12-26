#pragma once

#include "config/documents.h"

#include <string>
#include <string_view>
#include <variant>

namespace motedeck::config {

struct EntityKey {
    std::string text;
};

inline bool operator==(const EntityKey& left, const EntityKey& right)
{
    return left.text == right.text;
}
inline bool operator!=(const EntityKey& left, const EntityKey& right)
{
    return !(left == right);
}

using EntityKeyResult = std::variant<EntityKey, Issue>;

EntityKeyResult entityKeyFromContainer(std::string_view uuidText);
EntityKeyResult parseEntityKey(std::string_view text);

} // namespace motedeck::config
