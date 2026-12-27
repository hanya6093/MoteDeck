#pragma once

#include "app/resources/catalog_guard.h"

#include <map>
#include <tuple>

namespace motedeck::resources {

struct ApplicationLogicalKey
{
    const char* context;
    const char* source;
    const char* comment;
    const char* translationDigest;
};

class ApplicationKeyIndex
{
public:
    static std::optional<ApplicationKeyIndex> build(const CheckedCatalog& catalog,
        const ApplicationLogicalKey* logicalKeys, size_t count);

    const QByteArray* physicalComment(const char* context, const char* source, const char* comment) const;
    bool hasAmbiguities() const noexcept { return hasAmbiguities_; }

private:
    using Key = std::tuple<QByteArray, QByteArray, QByteArray>;
    std::map<Key, QByteArray> comments_;
    bool hasAmbiguities_ = false;
};

} // namespace motedeck::resources
