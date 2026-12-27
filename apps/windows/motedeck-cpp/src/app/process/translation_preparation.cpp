#include "app/process/translation_preparation.h"

#include <QScopedValueRollback>

#include <algorithm>
#include <chrono>
#include <utility>

namespace motedeck::app {
namespace {

using namespace resources;

bool requests(const std::vector<CatalogId>& requested, CatalogId id)
{
    return std::find(requested.begin(), requested.end(), id) != requested.end();
}

class CatalogWork final : public StartupWork {
public:
    CatalogWork(std::vector<CatalogId> requested, std::unique_ptr<CatalogSource> source,
                std::unique_ptr<CatalogLoader> loader, std::unique_ptr<CatalogDelivery> delivery,
                std::unique_ptr<CatalogWorkObserver> observer, std::promise<CatalogLoadResults> promise)
        : qtRequested_(requests(requested, CatalogId::QtWidgetsZh)),
          appRequested_(requests(requested, CatalogId::ApplicationZh)),
          requested_(std::move(requested)), source_(std::move(source)), loader_(std::move(loader)),
          delivery_(std::move(delivery)), observer_(std::move(observer)), promise_(std::move(promise))
    {
    }

    StartupWorkResult run() noexcept override
    {
        delivery_->beforeLaunch();
        auto results = read();
        auto result = StartupWorkResult::Delivered;
        try {
            delivery_->deliver(*promise_, std::move(results));
            observe(CatalogWorkPhase::Delivered);
        } catch (...) {
            result = StartupWorkResult::DeliveryFailed;
            observe(CatalogWorkPhase::DeliveryFailed);
        }
        // Destroy an unsatisfied promise before the host acknowledges reclamation.
        promise_.reset();
        observe(CatalogWorkPhase::PromiseReleased);
        delivery_->beforeReclaim();
        return result;
    }

private:
    CatalogLoadResults failedReads(ResourceError error) const
    {
        CatalogLoadResults results;
        if (qtRequested_) {
            results.qt.error = error;
        }
        if (appRequested_) {
            results.application.error = error;
        }
        return results;
    }

    CatalogLoadResults read() noexcept
    {
        std::future<CatalogLoadResults> read;
        observe(CatalogWorkPhase::Launch);
        try {
            read = loader_->launch(std::move(requested_), std::move(source_));
            observe(CatalogWorkPhase::LaunchReturned);
            if (!read.valid() || read.wait_for(std::chrono::seconds::zero()) == std::future_status::deferred) {
                return failedReads(ResourceError::WorkerStart);
            }
        } catch (...) {
            observe(CatalogWorkPhase::LaunchFailed);
            return failedReads(ResourceError::WorkerStart);
        }

        observe(CatalogWorkPhase::Get);
        try {
            auto results = read.get();
            observe(CatalogWorkPhase::GetReturned);
            return results;
        } catch (...) {
            observe(CatalogWorkPhase::GetFailed);
            return failedReads(ResourceError::ReadException);
        }
    }

    void observe(CatalogWorkPhase phase) noexcept
    {
        if (observer_) {
            observer_->observe(phase);
        }
    }

    const bool qtRequested_;
    const bool appRequested_;
    std::vector<CatalogId> requested_;
    std::unique_ptr<CatalogSource> source_;
    std::unique_ptr<CatalogLoader> loader_;
    std::unique_ptr<CatalogDelivery> delivery_;
    std::unique_ptr<CatalogWorkObserver> observer_;
    std::optional<std::promise<CatalogLoadResults>> promise_;
};

class ManagedCatalogLoader final : public CatalogLoader {
public:
    ManagedCatalogLoader(StartupSlot& slot, TranslationDependencies& dependencies) noexcept
        : slot_(slot), loader_(std::move(dependencies.loader)), delivery_(std::move(dependencies.delivery)),
          observer_(std::move(dependencies.workObserver))
    {
    }

    std::future<CatalogLoadResults> launch(std::vector<CatalogId> requested,
                                           std::unique_ptr<CatalogSource> source) override
    {
        auto promise = delivery_->makePromise();
        auto proxy = promise.get_future();
        auto work = std::make_unique<CatalogWork>(std::move(requested), std::move(source), std::move(loader_),
                                                  std::move(delivery_), std::move(observer_), std::move(promise));
        if (!slot_.submit(std::move(work))) {
            return {};
        }
        return proxy;
    }

private:
    StartupSlot& slot_;
    std::unique_ptr<CatalogLoader> loader_;
    std::unique_ptr<CatalogDelivery> delivery_;
    std::unique_ptr<CatalogWorkObserver> observer_;
};

class GuardedRegistry final : public TranslatorRegistry {
public:
    GuardedRegistry(std::unique_ptr<TranslatorRegistry> registry, bool& busy) noexcept
        : registry_(std::move(registry)), busy_(busy)
    {
    }

    bool load(CatalogId id, QTranslator& translator, const CheckedCatalog& catalog) override
    {
        const QScopedValueRollback<bool> usingRegistry(busy_, true);
        return registry_->load(id, translator, catalog);
    }

    bool install(CatalogId id, QTranslator& translator) override
    {
        const QScopedValueRollback<bool> usingRegistry(busy_, true);
        return registry_->install(id, translator);
    }

    void remove(CatalogId id, QTranslator& translator) override
    {
        const QScopedValueRollback<bool> usingRegistry(busy_, true);
        registry_->remove(id, translator);
    }

private:
    std::unique_ptr<TranslatorRegistry> registry_;
    bool& busy_;
};

} // namespace

std::promise<resources::CatalogLoadResults> CatalogDelivery::makePromise()
{
    return {};
}

void CatalogDelivery::deliver(std::promise<resources::CatalogLoadResults>& promise,
                              resources::CatalogLoadResults results)
{
    promise.set_value(std::move(results));
}

void TranslationReadyForwarder::ready(TranslationReadyReceiver& receiver, const resources::TranslationOutcome&) noexcept
{
    receiver.translationReady();
}

TranslationRoleResources::TranslationRoleResources(resources::Audience audience) noexcept : audience_(audience) {}

Preparation TranslationRoleResources::beginPreparation(StartupSlot& slot)
{
    const QScopedValueRollback<bool> preparing(busy_, true);
    auto dependencies = makeTranslationDependencies(audience_);
    if (!dependencies.source || !dependencies.loader || !dependencies.registry || !dependencies.delivery
        || !dependencies.forwarder) {
        return Preparation::Failed;
    }
    observer_ = std::move(dependencies.resourceObserver);
    forwarder_ = std::move(dependencies.forwarder);
    session_ = std::make_unique<resources::TranslationSession>(audience_, std::move(dependencies.source),
        std::make_unique<ManagedCatalogLoader>(slot, dependencies),
        std::make_unique<GuardedRegistry>(std::move(dependencies.registry), busy_), observer_.get());
    connect(session_.get(), &resources::TranslationSession::ready, this, &TranslationRoleResources::resourceReady);
    if (!session_->start()) {
        return Preparation::Failed;
    }
    forwarder_->started(*session_, slot);
    return Preparation::Pending;
}

Preparation TranslationRoleResources::preparation() const noexcept
{
    return ready_ ? Preparation::Ready : Preparation::Pending;
}

void TranslationRoleResources::cancelPreparation() noexcept
{
    if (cancelled_) {
        return;
    }
    const QScopedValueRollback<bool> cancelling(busy_, true);
    cancelled_ = true;
    ready_ = false;
    if (forwarder_) {
        forwarder_->cancelled();
    }
    if (session_) {
        session_->stop();
        forwarder_->stopped();
    }
}

bool TranslationRoleResources::preparationBusy() const noexcept
{
    return busy_;
}

bool TranslationRoleResources::release() noexcept
{
    releaseConsumers();
    cancelPreparation();
    session_.reset();
    forwarder_.reset();
    observer_.reset();
    return true;
}

void TranslationRoleResources::resourceReady() noexcept
{
    const QScopedValueRollback<bool> notifying(busy_, true);
    const auto outcome = session_->outcome();
    if (!cancelled_ && outcome.state == resources::TranslationState::Ready) {
        forwarder_->ready(*this, outcome);
    }
}

void TranslationRoleResources::translationReady() noexcept
{
    if (!cancelled_ && !ready_ && session_ && session_->outcome().state == resources::TranslationState::Ready) {
        ready_ = true;
    }
}

} // namespace motedeck::app
