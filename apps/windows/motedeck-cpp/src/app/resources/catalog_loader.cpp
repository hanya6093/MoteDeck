#include "app/resources/catalog_loader.h"

#include <QCoreApplication>
#include <QTranslator>

#include <array>
#include <utility>

#ifdef MOTEDECK_HAS_APPLICATION_KEYS
#include "application_catalog_keys.h"
#endif

namespace motedeck::resources {
namespace {

#ifndef MOTEDECK_HAS_APPLICATION_KEYS
constexpr std::array<ApplicationLogicalKey, 0> applicationLogicalKeys{};
#endif

CatalogLoadResult readCatalog(CatalogSource& source, CatalogId id)
{
    try {
        const auto read = source.read(id);
        switch (read.status) {
        case CatalogReadStatus::Missing:
            return {std::nullopt, ResourceError::Missing};
        case CatalogReadStatus::Access:
            return {std::nullopt, ResourceError::Access};
        case CatalogReadStatus::Io:
            return {std::nullopt, ResourceError::Io};
        case CatalogReadStatus::Format:
            return {std::nullopt, ResourceError::Format};
        case CatalogReadStatus::Ok:
            break;
        }

        auto inspected = inspectCatalog(id, read.bytes);
        if (inspected.status == CatalogStatus::Format) {
            return {std::nullopt, ResourceError::Format};
        }
        CatalogLoadResult result{std::move(inspected.catalog), std::nullopt};
        if (id == CatalogId::ApplicationZh) {
            result.applicationKeys = ApplicationKeyIndex::build(*result.catalog,
                applicationLogicalKeys.data(), applicationLogicalKeys.size());
            if (!result.applicationKeys) {
                return {std::nullopt, ResourceError::Format};
            }
        }
        if (inspected.status == CatalogStatus::BadEntry
            || (result.applicationKeys && result.applicationKeys->hasAmbiguities())) {
            result.error = ResourceError::BadEntry;
        }
        return result;
    } catch (...) {
        return {std::nullopt, ResourceError::ReadException};
    }
}

CatalogLoadResults readCatalogs(const std::vector<CatalogId>& requested, std::unique_ptr<CatalogSource> source)
{
    CatalogLoadResults results;
    for (const auto id : requested) {
        auto& result = id == CatalogId::QtWidgetsZh ? results.qt : results.application;
        result = readCatalog(*source, id);
    }
    return results;
}

class AsyncCatalogLoader final : public CatalogLoader
{
public:
    std::future<CatalogLoadResults> launch(std::vector<CatalogId> requested,
        std::unique_ptr<CatalogSource> source) override
    {
        return std::async(std::launch::async, readCatalogs, std::move(requested), std::move(source));
    }
};

class QtTranslatorRegistry final : public TranslatorRegistry
{
public:
    bool load(CatalogId, QTranslator& translator, const CheckedCatalog& catalog) override
    {
        const auto& bytes = catalog.bytes();
        return translator.load(reinterpret_cast<const uchar*>(bytes.constData()), bytes.size());
    }

    bool install(CatalogId, QTranslator& translator) override
    {
        return QCoreApplication::installTranslator(&translator);
    }

    void remove(CatalogId, QTranslator& translator) override
    {
        QCoreApplication::removeTranslator(&translator);
    }
};

} // namespace

std::unique_ptr<CatalogLoader> makeCatalogLoader()
{
    return std::make_unique<AsyncCatalogLoader>();
}

std::unique_ptr<TranslatorRegistry> makeTranslatorRegistry()
{
    return std::make_unique<QtTranslatorRegistry>();
}

} // namespace motedeck::resources
