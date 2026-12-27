#pragma once

#include "app/resources/application_key_index.h"
#include "app/resources/catalog_source.h"
#include "app/resources/resource_notice.h"

#include <future>
#include <optional>
#include <vector>

class QTranslator;

namespace motedeck::resources {

struct CatalogLoadResult
{
    std::optional<CheckedCatalog> catalog;
    std::optional<ResourceError> error;
    std::optional<ApplicationKeyIndex> applicationKeys = std::nullopt;
};

struct CatalogLoadResults
{
    CatalogLoadResult qt;
    CatalogLoadResult application;
};

class CatalogLoader
{
public:
    virtual ~CatalogLoader() = default;
    virtual std::future<CatalogLoadResults> launch(std::vector<CatalogId> requested,
        std::unique_ptr<CatalogSource> source) = 0;
};

class TranslatorRegistry
{
public:
    virtual ~TranslatorRegistry() = default;
    virtual bool load(CatalogId id, QTranslator& translator, const CheckedCatalog& catalog) = 0;
    virtual bool install(CatalogId id, QTranslator& translator) = 0;
    virtual void remove(CatalogId id, QTranslator& translator) = 0;
};

std::unique_ptr<CatalogLoader> makeCatalogLoader();
std::unique_ptr<TranslatorRegistry> makeTranslatorRegistry();

} // namespace motedeck::resources
