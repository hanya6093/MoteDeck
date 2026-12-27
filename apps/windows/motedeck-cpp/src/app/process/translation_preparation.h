#pragma once

#include "app/process/entry.h"
#include "app/resources/translation_session.h"

namespace motedeck::app {

enum class CatalogWorkPhase {
    Launch, LaunchReturned, LaunchFailed, Get, GetReturned, GetFailed,
    Delivered, DeliveryFailed, PromiseReleased, Count
};

class CatalogWorkObserver {
public:
    virtual ~CatalogWorkObserver() = default;
    virtual void observe(CatalogWorkPhase) noexcept = 0;
};

class CatalogDelivery {
public:
    virtual ~CatalogDelivery() = default;
    virtual std::promise<resources::CatalogLoadResults> makePromise();
    virtual void deliver(std::promise<resources::CatalogLoadResults>& promise, resources::CatalogLoadResults results);
    virtual void beforeLaunch() noexcept {}
    virtual void beforeReclaim() noexcept {}
};

class TranslationReadyReceiver {
public:
    virtual ~TranslationReadyReceiver() = default;
    virtual void translationReady() noexcept = 0;
};

class TranslationReadyForwarder {
public:
    virtual ~TranslationReadyForwarder() = default;
    virtual void started(resources::TranslationSession&, StartupSlot&) noexcept {}
    virtual void ready(TranslationReadyReceiver& receiver, const resources::TranslationOutcome&) noexcept;
    virtual void cancelled() noexcept {}
    virtual void stopped() noexcept {}
};

struct TranslationDependencies {
    std::unique_ptr<resources::CatalogSource> source;
    std::unique_ptr<resources::CatalogLoader> loader;
    std::unique_ptr<resources::TranslatorRegistry> registry;
    std::unique_ptr<CatalogDelivery> delivery;
    std::unique_ptr<CatalogWorkObserver> workObserver;
    std::unique_ptr<TranslationReadyForwarder> forwarder;
    std::unique_ptr<resources::ResourceObserver> resourceObserver;
};

TranslationDependencies makeTranslationDependencies(resources::Audience audience);

class TranslationRoleResources : public QObject, public RoleResources, private TranslationReadyReceiver {
public:
    explicit TranslationRoleResources(resources::Audience audience) noexcept;

    Preparation beginPreparation(StartupSlot& slot) final;
    Preparation preparation() const noexcept final;
    void cancelPreparation() noexcept final;
    bool preparationBusy() const noexcept final;
    bool release() noexcept final;

protected:
    virtual void releaseConsumers() noexcept {}

private:
    void resourceReady() noexcept;
    void translationReady() noexcept override;

    const resources::Audience audience_;
    bool busy_ = false;
    bool cancelled_ = false;
    bool ready_ = false;
    std::unique_ptr<resources::ResourceObserver> observer_;
    std::unique_ptr<TranslationReadyForwarder> forwarder_;
    std::unique_ptr<resources::TranslationSession> session_;
};

} // namespace motedeck::app
