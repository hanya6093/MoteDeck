#pragma once

#include "app/resources/catalog_loader.h"

#include <QObject>
#include <QTimer>

namespace motedeck::resources {

enum class Audience { Widget, Service };
enum class TranslationState { Idle, Reading, Ready, Stopped };
enum class TranslationLanguage { Chinese, ChineseWithoutQt, EnglishBuild, EnglishFallback };
enum class CatalogDisposition { NotRequested, Pending, Installed, InstalledWithGaps, Failed, Withdrawn, Cancelled };

struct CatalogOutcome
{
    CatalogDisposition status = CatalogDisposition::NotRequested;
    std::optional<ResourceError> error;
};

struct TranslationOutcome
{
    TranslationState state = TranslationState::Idle;
    std::optional<TranslationLanguage> language;
    CatalogOutcome qt;
    CatalogOutcome application;
};

class TranslationSession final : public QObject
{
    Q_OBJECT

public:
    TranslationSession(Audience audience, std::unique_ptr<CatalogSource> source,
        std::unique_ptr<CatalogLoader> loader, std::unique_ptr<TranslatorRegistry> registry,
        ResourceObserver* observer = nullptr);

    // Destroy after the event loop if a stopped session still owns a read task.
    ~TranslationSession() override;

    bool start();
    void stop();
    TranslationOutcome outcome() const;

signals:
    void ready();

private:
    struct LoadedTranslator
    {
        std::optional<CheckedCatalog> catalog;
        std::unique_ptr<QTranslator> translator;
    };

    void pollCompletion();
    void finish(CatalogLoadResults results);
    void clearTranslator(CatalogId id, LoadedTranslator& loaded);
    CatalogOutcome installTranslator(CatalogId id, CatalogLoadResult& result, LoadedTranslator& loaded);

    void report(ResourceKind kind, ResourceResult result, std::optional<ResourceError> error = std::nullopt);
    void reportOutcome(ResourceKind kind, const CatalogOutcome& file);
    void releaseSlot();

    const Audience audience_;
    std::unique_ptr<CatalogSource> source_;
    std::unique_ptr<CatalogLoader> loader_;
    std::unique_ptr<TranslatorRegistry> registry_;
    ResourceObserver* const observer_;

    QTimer timer_;
    std::future<CatalogLoadResults> pendingRead_;
    TranslationOutcome outcome_;
    LoadedTranslator qt_;
    LoadedTranslator application_;
    bool completing_ = false;
    bool stopRequested_ = false;
};

} // namespace motedeck::resources
