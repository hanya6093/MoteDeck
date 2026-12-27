#pragma once

#include "app/resources/catalog_guard.h"

#include <memory>

namespace motedeck::resources {

enum class CatalogReadStatus { Ok, Missing, Access, Io, Format };

struct CatalogRead
{
    CatalogReadStatus status;
    QByteArray bytes;
};

class CatalogSource
{
public:
    virtual ~CatalogSource() = default;
    virtual CatalogRead read(CatalogId id) = 0;
};

std::unique_ptr<CatalogSource> makeCatalogSource();

} // namespace motedeck::resources
