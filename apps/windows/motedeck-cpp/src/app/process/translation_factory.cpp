#include "app/process/translation_preparation.h"

namespace motedeck::app {

TranslationDependencies makeTranslationDependencies(resources::Audience)
{
    TranslationDependencies dependencies;
    dependencies.source = resources::makeCatalogSource();
    dependencies.loader = resources::makeCatalogLoader();
    dependencies.registry = resources::makeTranslatorRegistry();
    dependencies.delivery = std::make_unique<CatalogDelivery>();
    dependencies.forwarder = std::make_unique<TranslationReadyForwarder>();
    return dependencies;
}

} // namespace motedeck::app
