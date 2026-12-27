#include "app/resources/translation_session.h"

#include <QCoreApplication>
#include <QThread>
#include <QTranslator>

#include <chrono>
#include <cstring>
#include <string_view>
#include <utility>

namespace motedeck::resources {
namespace {

constexpr int pollIntervalMs = 10;
constexpr bool englishBuild = std::string_view(MOTEDECK_BUILD_LANGUAGE) == "en";
constexpr char standardContext[] = "QPlatformTheme";
constexpr char dialogContext[] = "QDialogButtonBox";
constexpr char cancelSource[] = "Cancel";

// Only the application's thread may access this process-wide slot.
TranslationSession* activeSession = nullptr;

void assertApplicationThread()
{
    const auto* application = QCoreApplication::instance();
    Q_ASSERT(application && application->thread() == QThread::currentThread());
    Q_UNUSED(application);
}

class GuardedTranslator final : public QTranslator
{
public:
    GuardedTranslator(CatalogId id, std::optional<ApplicationKeyIndex> applicationKeys)
        : id_(id), applicationKeys_(std::move(applicationKeys))
    {
    }

    QString translate(const char* context, const char* source, const char* disambiguation, int n) const override
    {
        if (!context || !source) {
            return {};
        }

        const bool qtCatalog = id_ == CatalogId::QtWidgetsZh;
        const bool platformContext = std::strcmp(context, standardContext) == 0;
        const bool dialogButtonContext = std::strcmp(context, dialogContext) == 0;
        if ((qtCatalog && isApplicationContext(context))
            || (!qtCatalog && (platformContext || dialogButtonContext))) {
            return {};
        }

        if (!qtCatalog) {
            const auto* physicalComment = applicationKeys_->physicalComment(context, source, disambiguation);
            return physicalComment ? checkedTranslation(context, source, physicalComment->constData(), n) : QString();
        }

        auto translation = checkedTranslation(context, source, disambiguation, n);
        if (translation.isNull() && qtCatalog && platformContext && std::strcmp(source, cancelSource) == 0
            && (!disambiguation || *disambiguation == '\0') && n == -1) {
            return checkedTranslation(dialogContext, source, disambiguation, n);
        }
        return translation;
    }

private:
    static bool isApplicationContext(const char* context)
    {
        constexpr char applicationPrefix[] = "MoteDeck";
        return std::strncmp(context, applicationPrefix, sizeof(applicationPrefix) - 1) == 0;
    }

    QString checkedTranslation(const char* context, const char* source, const char* disambiguation, int n) const
    {
        const auto translation = QTranslator::translate(context, source, disambiguation, n);
        if (translation.trimmed().isEmpty() || !matchingPlaceholders(QString::fromUtf8(source), translation)) {
            return {};
        }
        return translation;
    }

    const CatalogId id_;
    const std::optional<ApplicationKeyIndex> applicationKeys_;
};

CatalogLoadResults failedReads(ResourceError error)
{
    return {{std::nullopt, error}, {std::nullopt, error}};
}

} // namespace

TranslationSession::TranslationSession(Audience audience, std::unique_ptr<CatalogSource> source,
    std::unique_ptr<CatalogLoader> loader, std::unique_ptr<TranslatorRegistry> registry, ResourceObserver* observer)
    : audience_(audience), source_(std::move(source)), loader_(std::move(loader)), registry_(std::move(registry)),
      observer_(observer)
{
    assertApplicationThread();
    connect(&timer_, &QTimer::timeout, this, &TranslationSession::pollCompletion);
}

TranslationSession::~TranslationSession()
{
    stop();
    if (pendingRead_.valid()) {
        // The entry point reaches this only after exec() returns.
        pendingRead_.wait();
    }
    releaseSlot();
}

bool TranslationSession::start()
{
    assertApplicationThread();
    if (outcome_.state != TranslationState::Idle || activeSession) {
        return false;
    }

    activeSession = this;
    outcome_.state = TranslationState::Reading;

    if (englishBuild) {
        timer_.start(0);
        return true;
    }

    std::vector<CatalogId> requested;
    if (audience_ == Audience::Widget) {
        requested.push_back(CatalogId::QtWidgetsZh);
        outcome_.qt.status = CatalogDisposition::Pending;
        report(ResourceKind::QtWidgetsZh, ResourceResult::Begin);
    }
    requested.push_back(CatalogId::ApplicationZh);
    outcome_.application.status = CatalogDisposition::Pending;
    report(ResourceKind::ApplicationZh, ResourceResult::Begin);

    try {
        pendingRead_ = loader_->launch(std::move(requested), std::move(source_));
        if (pendingRead_.valid() && pendingRead_.wait_for(std::chrono::seconds(0)) == std::future_status::deferred) {
            pendingRead_ = {};
        }
    } catch (...) {
        // Report a failed launch on the application thread after start() returns.
    }
    timer_.start(pendingRead_.valid() ? pollIntervalMs : 0);
    return true;
}

void TranslationSession::stop()
{
    assertApplicationThread();
    if (completing_) {
        stopRequested_ = true;
        return;
    }
    if (outcome_.state == TranslationState::Stopped) {
        return;
    }

    const bool cancelled = outcome_.state == TranslationState::Reading;
    outcome_.state = TranslationState::Stopped;
    timer_.stop();
    clearTranslator(CatalogId::ApplicationZh, application_);
    clearTranslator(CatalogId::QtWidgetsZh, qt_);

    if (cancelled && outcome_.application.status != CatalogDisposition::NotRequested) {
        const CatalogOutcome stopped{CatalogDisposition::Cancelled, ResourceError::Cancelled};
        outcome_.application = stopped;
        if (audience_ == Audience::Widget) {
            outcome_.qt = stopped;
            reportOutcome(ResourceKind::QtWidgetsZh, outcome_.qt);
        }
        reportOutcome(ResourceKind::ApplicationZh, outcome_.application);
    }
    if (!pendingRead_.valid()) {
        releaseSlot();
    }
}

TranslationOutcome TranslationSession::outcome() const
{
    assertApplicationThread();
    return outcome_;
}

void TranslationSession::pollCompletion()
{
    if (outcome_.state != TranslationState::Reading) {
        return;
    }
    if (englishBuild) {
        timer_.stop();
        outcome_.language = TranslationLanguage::EnglishBuild;
        outcome_.state = TranslationState::Ready;
        report(ResourceKind::EnglishSource, ResourceResult::Ok);
        emit ready();
        return;
    }

    if (!pendingRead_.valid()) {
        timer_.stop();
        finish(failedReads(ResourceError::WorkerStart));
        return;
    }
    if (pendingRead_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
        return;
    }

    timer_.stop();
    CatalogLoadResults results;
    try {
        results = pendingRead_.get();
    } catch (...) {
        results = failedReads(ResourceError::ReadException);
    }
    finish(std::move(results));
}

void TranslationSession::finish(CatalogLoadResults results)
{
    completing_ = true;
    auto qt = outcome_.qt;
    auto application = outcome_.application;
    if (audience_ == Audience::Widget) {
        qt = installTranslator(CatalogId::QtWidgetsZh, results.qt, qt_);
    }
    if (!stopRequested_) {
        application = installTranslator(CatalogId::ApplicationZh, results.application, application_);
    }

    auto language = TranslationLanguage::Chinese;
    if (application.status == CatalogDisposition::Failed) {
        language = TranslationLanguage::EnglishFallback;
        if (qt_.translator) {
            clearTranslator(CatalogId::QtWidgetsZh, qt_);
            qt = {CatalogDisposition::Withdrawn, ResourceError::AppRollback};
        }
    } else if (qt.status == CatalogDisposition::Failed) {
        language = TranslationLanguage::ChineseWithoutQt;
    }
    completing_ = false;
    if (stopRequested_) {
        stop();
        return;
    }

    outcome_.qt = qt;
    outcome_.application = application;
    outcome_.language = language;
    outcome_.state = TranslationState::Ready;
    if (audience_ == Audience::Widget) {
        reportOutcome(ResourceKind::QtWidgetsZh, outcome_.qt);
    }
    reportOutcome(ResourceKind::ApplicationZh, outcome_.application);
    emit ready();
}

void TranslationSession::clearTranslator(CatalogId id, LoadedTranslator& loaded)
{
    if (loaded.translator) {
        registry_->remove(id, *loaded.translator);
        loaded.translator.reset();
    }
    loaded.catalog.reset();
}

CatalogOutcome TranslationSession::installTranslator(CatalogId id, CatalogLoadResult& result, LoadedTranslator& loaded)
{
    if (!result.catalog) {
        return {CatalogDisposition::Failed, result.error.value_or(ResourceError::Format)};
    }
    if (id == CatalogId::ApplicationZh && !result.applicationKeys) {
        return {CatalogDisposition::Failed, ResourceError::Format};
    }

    loaded.catalog = std::move(result.catalog);
    loaded.translator = std::make_unique<GuardedTranslator>(id, std::move(result.applicationKeys));
    if (!registry_->load(id, *loaded.translator, *loaded.catalog) || loaded.translator->isEmpty()) {
        loaded.translator.reset();
        loaded.catalog.reset();
        return {CatalogDisposition::Failed, ResourceError::Format};
    }
    if (stopRequested_) {
        loaded.translator.reset();
        loaded.catalog.reset();
        return {};
    }
    if (!registry_->install(id, *loaded.translator)) {
        clearTranslator(id, loaded);
        return {CatalogDisposition::Failed, ResourceError::Install};
    }
    if (result.error == ResourceError::BadEntry) {
        return {CatalogDisposition::InstalledWithGaps, ResourceError::BadEntry};
    }
    return {CatalogDisposition::Installed, std::nullopt};
}

void TranslationSession::report(ResourceKind kind, ResourceResult result, std::optional<ResourceError> error)
{
    if (observer_) {
        observer_->report({kind, result, error});
    }
}

void TranslationSession::reportOutcome(ResourceKind kind, const CatalogOutcome& file)
{
    switch (file.status) {
    case CatalogDisposition::Installed:
        report(kind, ResourceResult::Ok);
        break;
    case CatalogDisposition::InstalledWithGaps:
    case CatalogDisposition::Failed:
        report(kind, ResourceResult::Degraded, file.error);
        break;
    case CatalogDisposition::Withdrawn:
    case CatalogDisposition::Cancelled:
        report(kind, ResourceResult::Skipped, file.error);
        break;
    case CatalogDisposition::NotRequested:
    case CatalogDisposition::Pending:
        break;
    }
}

void TranslationSession::releaseSlot()
{
    if (activeSession == this) {
        activeSession = nullptr;
    }
}

} // namespace motedeck::resources
