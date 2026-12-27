#include "app/process/translation_preparation.h"
#include "process/fixture.h"

#include <QCoreApplication>
#include <QEvent>
#include <QFile>
#include <QMap>
#ifdef MOTEDECK_FIXTURE_WIDGET
#include <QDialogButtonBox>
#include <QPushButton>
#endif

#include <atomic>
#include <cstdlib>
#include <stdexcept>
#include <utility>

#include "app/resources/text.h"
#ifdef MOTEDECK_FIXTURE_SERVICE
#include "fixture_catalog_keys.h"
#endif

namespace motedeck::app {
namespace {

using namespace resources;
namespace fixture = process::test;
using fixture::TranslationPhase;
using fixture::TranslationScenario;

enum class Pause { None, BeforeLaunch, Reading, BeforeDelivery, BeforeReclaim };

fixture::TranslationEvidence& observed() noexcept { return fixture::evidence().translation; }

void record(TranslationPhase phase) noexcept
{
    fixture::recordPhase(observed().phases[static_cast<std::size_t>(phase)]);
}

bool seen(EntryPhase phase) noexcept
{
    // These checkpoints are all emitted on the application thread.
    return fixture::evidence().phases[static_cast<std::size_t>(phase)].count != 0;
}

std::size_t catalogIndex(CatalogId id) noexcept { return id == CatalogId::QtWidgetsZh ? 0 : 1; }

struct Control {
    explicit Control(TranslationScenario scenario)
        : scenario(scenario), gate(::CreateEventW(nullptr, TRUE, FALSE, nullptr))
    {
    }

    void wait(Pause point) noexcept
    {
        paused.store(point, std::memory_order_release);
        if (::WaitForSingleObject(gate.get(), 5000) != WAIT_OBJECT_0) {
            ++observed().gateTimeouts;
        }
    }

    bool at(Pause point) const noexcept { return paused.load(std::memory_order_acquire) == point; }
    void unblock() noexcept { ::SetEvent(gate.get()); }

    const TranslationScenario scenario;
    fixture::Handle gate;
    std::atomic<Pause> paused{Pause::None};
    // Used only on the application thread and cleared when the session is destroyed.
    StartupSlot* slot = nullptr;
};

class ReadSource final : public CatalogSource {
public:
    explicit ReadSource(std::shared_ptr<Control> control) : control_(std::move(control)), source_(makeCatalogSource()) {}

    CatalogRead read(CatalogId id) override
    {
        fixture::recordPhase(observed().reads[catalogIndex(id)]);
        const auto scenario = control_->scenario;
        if (control_->at(Pause::None)
            && (scenario == TranslationScenario::StopDuringRead || scenario == TranslationScenario::ExitDuringRead
                || scenario == TranslationScenario::ExitAtHandoff || scenario == TranslationScenario::FailedStopReading)) {
            control_->wait(Pause::Reading);
        }
        if ((id == CatalogId::QtWidgetsZh && scenario == TranslationScenario::MissingStandard)
            || (id == CatalogId::ApplicationZh && scenario == TranslationScenario::MissingApplication)) {
            return {CatalogReadStatus::Missing, {}};
        }
        return source_->read(id);
    }

private:
    std::shared_ptr<Control> control_;
    std::unique_ptr<CatalogSource> source_;
};

#ifdef MOTEDECK_FIXTURE_SERVICE
QString keyFile(TranslationScenario scenario)
{
    switch (scenario) {
    case TranslationScenario::KeysFull: return QStringLiteral("full");
    case TranslationScenario::KeysNoAction: return QStringLiteral("no-action");
    case TranslationScenario::KeysNoDefault: return QStringLiteral("no-default");
    case TranslationScenario::KeysNoFirst: return QStringLiteral("no-first");
    default: return {};
    }
}

CatalogLoadResults loadKeys(QString path)
{
    CatalogLoadResults results;
    QFile file(std::move(path));
    if (!file.open(QIODevice::ReadOnly)) {
        results.application.error = ResourceError::Missing;
        return results;
    }
    auto checked = inspectCatalog(CatalogId::ApplicationZh, file.readAll());
    if (!checked.catalog) {
        results.application.error = ResourceError::Format;
        return results;
    }
    auto keys = ApplicationKeyIndex::build(*checked.catalog, applicationLogicalKeys.data(), applicationLogicalKeys.size());
    if (!keys) {
        results.application.error = ResourceError::Format;
        return results;
    }
    const auto error = keys->hasAmbiguities() ? std::optional{ResourceError::BadEntry} : std::nullopt;
    results.application = {std::move(checked.catalog), error, std::move(keys)};
    return results;
}
#endif

CatalogLoadResults throwRead() { throw std::runtime_error("Fixture read failure"); }

CatalogLoadResults deferredRead()
{
    record(TranslationPhase::DeferredExecuted);
    return {};
}

class FixtureLoader final : public CatalogLoader {
public:
    explicit FixtureLoader(TranslationScenario scenario) : scenario_(scenario), loader_(makeCatalogLoader()) {}

    std::future<CatalogLoadResults> launch(std::vector<CatalogId> requested, std::unique_ptr<CatalogSource> source) override
    {
        switch (scenario_) {
        case TranslationScenario::ThrowLaunch: throw std::runtime_error("Fixture launch failure");
        case TranslationScenario::InvalidFuture: return {};
        case TranslationScenario::DeferredFuture: return std::async(std::launch::deferred, deferredRead);
        case TranslationScenario::ThrowGet: return std::async(std::launch::async, throwRead);
        default: break;
        }
#ifdef MOTEDECK_FIXTURE_SERVICE
        if (scenario_ >= TranslationScenario::KeysFull && requested == std::vector{CatalogId::ApplicationZh}) {
            return std::async(std::launch::async, loadKeys, keyPath_);
        }
#endif
        return loader_->launch(std::move(requested), std::move(source));
    }

private:
    TranslationScenario scenario_;
    std::unique_ptr<CatalogLoader> loader_;
#ifdef MOTEDECK_FIXTURE_SERVICE
    const QString keyPath_ = QCoreApplication::applicationDirPath() + QStringLiteral("/../key-fixtures/")
        + keyFile(scenario_) + QStringLiteral(".qm");
#endif
};

class FixtureDelivery final : public CatalogDelivery {
public:
    explicit FixtureDelivery(std::shared_ptr<Control> control) : control_(std::move(control)) {}

    std::promise<CatalogLoadResults> makePromise() override
    {
        if (control_->scenario == TranslationScenario::RejectPromise) {
            throw std::runtime_error("Fixture promise creation failure");
        }
        return CatalogDelivery::makePromise();
    }

    void beforeLaunch() noexcept override
    {
        if (control_->scenario == TranslationScenario::StopBeforeLaunch
            || control_->scenario == TranslationScenario::ExitBeforeLaunch) {
            record(TranslationPhase::BeforeLaunch);
            control_->wait(Pause::BeforeLaunch);
        }
    }

    void deliver(std::promise<CatalogLoadResults>& promise, CatalogLoadResults results) override
    {
        if (control_->scenario == TranslationScenario::StopBeforeDelivery) {
            record(TranslationPhase::BeforeDelivery);
            control_->wait(Pause::BeforeDelivery);
        }
        if (control_->scenario >= TranslationScenario::FailedReadyFirst
            && control_->scenario <= TranslationScenario::FailedStopBeforeReclaim) {
            throw std::runtime_error("Fixture promise delivery failure");
        }
        CatalogDelivery::deliver(promise, std::move(results));
    }

    void beforeReclaim() noexcept override
    {
        if (control_->scenario == TranslationScenario::ReadyFirst
            || control_->scenario == TranslationScenario::StopAfterReady
            || control_->scenario == TranslationScenario::FailedReadyFirst
            || control_->scenario == TranslationScenario::FailedReclaimFirst
            || control_->scenario == TranslationScenario::FailedStopBeforeReclaim) {
            record(TranslationPhase::BeforeReclaim);
            control_->wait(Pause::BeforeReclaim);
        }
    }

private:
    std::shared_ptr<Control> control_;
};

class WorkObserver final : public CatalogWorkObserver {
public:
    void observe(CatalogWorkPhase phase) noexcept override
    {
        static_assert(static_cast<std::size_t>(CatalogWorkPhase::Count) == fixture::TranslationEvidence{}.work.size());
        fixture::recordPhase(observed().work[static_cast<std::size_t>(phase)]);
    }
};

class NoticeObserver final : public ResourceObserver {
public:
    void report(ResourceNotice notice) noexcept override
    {
        const auto index = observed().noticeCount++;
        if (index < observed().notices.size()) {
            observed().notices[index] = {static_cast<unsigned>(notice.kind), static_cast<unsigned>(notice.result),
                notice.error ? static_cast<unsigned>(*notice.error) : 0u, ::GetCurrentThreadId()};
        }
    }
};

class FixtureRegistry final : public QObject, public TranslatorRegistry {
public:
    explicit FixtureRegistry(std::shared_ptr<Control> control)
        : control_(std::move(control)), registry_(makeTranslatorRegistry())
    {
        if (control_->scenario == TranslationScenario::StopInInstall) {
            QCoreApplication::instance()->installEventFilter(this);
        }
    }

    bool load(CatalogId id, QTranslator& translator, const CheckedCatalog& catalog) override
    {
        return registry_->load(id, translator, catalog);
    }

    bool install(CatalogId id, QTranslator& translator) override
    {
        installing_ = true;
        const bool installed = registry_->install(id, translator);
        installing_ = false;
        if (installed) {
            fixture::recordPhase(observed().installed[catalogIndex(id)]);
        }
        return installed;
    }

    void remove(CatalogId id, QTranslator& translator) override
    {
        registry_->remove(id, translator);
        fixture::recordPhase(observed().removed[catalogIndex(id)]);
    }

private:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (installing_ && event->type() == QEvent::LanguageChange && control_->slot) {
            record(TranslationPhase::Checkpoint);
            control_->slot->requestShutdown();
        }
        return false;
    }

    std::shared_ptr<Control> control_;
    std::unique_ptr<TranslatorRegistry> registry_;
    bool installing_ = false;
};

QMap<QByteArray, QString> expectationTable(const QString& path, int columns, int key, int value)
{
    QFile file(QCoreApplication::applicationDirPath() + path);
    QMap<QByteArray, QString> values;
    if (file.open(QIODevice::ReadOnly)) {
        for (const auto& line : file.readAll().trimmed().split('\n')) {
            const auto fields = line.trimmed().split('\t');
            if (fields.size() == columns) {
                values.insert(fields.at(key), QString::fromUtf8(fields.at(value)));
            }
        }
    }
    return values;
}

QString translateMenu(const char* source, const char* comment)
{
    return QCoreApplication::translate("MoteDeckTray", source, comment).arg(QStringLiteral("MoteDeck"));
}

bool checkKeyText(TranslationScenario scenario)
{
    const auto expected = expectationTable(QStringLiteral("/../../key_expectations.tsv"), 2, 0, 1);
    const auto english = QStringLiteral("Open MoteDeck");
    const bool absentDefault = scenario == TranslationScenario::KeysNoDefault;
    const bool absentAction = scenario == TranslationScenario::KeysNoAction;
    const bool absentFirst = scenario == TranslationScenario::KeysNoFirst;
    return expected.size() == 7
        && translateMenu("Open %1", nullptr) == (absentDefault ? english : expected["default"])
        && translateMenu("Open %1", "tray-action") == (absentAction ? english : expected["action"])
        && QCoreApplication::translate("MoteDeckTray", "Pair", "z-first") == (absentFirst ? QStringLiteral("Pair") : expected["first"])
        && QCoreApplication::translate("MoteDeckTray", "Pair", "a-second") == expected["second"]
        && QCoreApplication::translate("MoteDeckTray", "Same", "z-first") == (absentFirst ? QStringLiteral("Same") : expected["same"])
        && QCoreApplication::translate("MoteDeckTray", "Same", "a-second") == (absentFirst ? QStringLiteral("Same") : expected["same"]);
}

bool checkDeployedText(const TranslationOutcome& outcome)
{
    const bool chinese = outcome.language == TranslationLanguage::Chinese
        || outcome.language == TranslationLanguage::ChineseWithoutQt;
    const auto values = expectationTable(QStringLiteral("/../catalog_expectations.tsv"), 5, 1, chinese ? 4 : 2);
    bool standard = true;
#ifdef MOTEDECK_FIXTURE_WIDGET
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    const auto expected = outcome.qt.status == CatalogDisposition::Installed ? values["Cancel"] : QStringLiteral("Cancel");
    standard = buttons.button(QDialogButtonBox::Cancel) && buttons.button(QDialogButtonBox::Cancel)->text() == expected;
#endif
    return values.size() == 18 && text::device() == values["Device"]
        && text::openApplication(QStringLiteral("MoteDeck")) == values["Open %1"]
        && translateMenu("Open %1", "tray-action") == QStringLiteral("Open MoteDeck") && standard;
}

class ReadyForwarder final : public QObject, public TranslationReadyForwarder {
public:
    explicit ReadyForwarder(std::shared_ptr<Control> control) : control_(std::move(control))
    {
        connect(&poll_, &QTimer::timeout, this, &ReadyForwarder::advance);
    }

    void started(TranslationSession& session, StartupSlot& slot) noexcept override
    {
        control_->slot = &slot;
        record(TranslationPhase::Started);
        connect(&session, &QObject::destroyed, this, &ReadyForwarder::destroyed);
        if (control_->scenario == TranslationScenario::StopAfterStart) {
            record(TranslationPhase::Checkpoint);
            slot.requestShutdown();
        } else if (control_->scenario != TranslationScenario::Normal) {
            poll_.start(5);
        }
    }

    void ready(TranslationReadyReceiver& receiver, const TranslationOutcome& outcome) noexcept override
    {
        record(TranslationPhase::Ready);
        observed().language = outcome.language ? static_cast<unsigned>(*outcome.language) + 1u : 0u;
        try {
            observed().textVerified = control_->scenario >= TranslationScenario::KeysFull
                ? checkKeyText(control_->scenario) : checkDeployedText(outcome);
        } catch (...) {
            observed().textVerified = false;
        }
        pending_ = &receiver;
        const auto scenario = control_->scenario;
        if (scenario != TranslationScenario::ReclaimFirst && scenario != TranslationScenario::StopAfterReclaim
            && scenario != TranslationScenario::FailedReclaimFirst) {
            forward();
        }
    }

    void cancelled() noexcept override
    {
        cancelled_ = true;
        record(TranslationPhase::Cancelled);
        if (control_->scenario != TranslationScenario::FailedReclaimFirst) {
            pending_ = nullptr;
        }
    }

    void stopped() noexcept override
    {
        record(TranslationPhase::Stopped);
        if (control_->scenario == TranslationScenario::FailedReclaimFirst && pending_) {
            QMetaObject::invokeMethod(this, &ReadyForwarder::forward, Qt::QueuedConnection);
        }
    }

private:
    void forward() noexcept
    {
        if (auto* receiver = std::exchange(pending_, nullptr)) {
            if (control_->scenario == TranslationScenario::FailedReclaimFirst) {
                record(TranslationPhase::LateForwardAttempt);
            }
            if (cancelled_) {
                return;
            }
            record(TranslationPhase::Forwarded);
            receiver->translationReady();
        }
    }

    void destroyed() noexcept
    {
        control_->slot = nullptr;
        record(TranslationPhase::Destroyed);
        observed().sourceRestored = text::device() == QStringLiteral("Device")
            && text::openApplication(QStringLiteral("MoteDeck")) == QStringLiteral("Open MoteDeck");
    }

    void checkpoint() noexcept
    {
        record(TranslationPhase::Checkpoint);
        observed().admittedEarly = seen(EntryPhase::RoleInitializing) || seen(EntryPhase::ContextAccepted);
    }

    void proveResponsive() noexcept
    {
        record(TranslationPhase::Responsiveness);
        control_->unblock();
        forward();
    }

    void advance() noexcept
    {
        const auto scenario = control_->scenario;
        const bool forwarded = observed().phases[static_cast<std::size_t>(TranslationPhase::Forwarded)].count != 0;
        const bool reclaimed = seen(EntryPhase::StartupWorkReclaimed);
        if (waitingForFinishingLoop_) {
            if (seen(EntryPhase::FinishingLoop)) {
                poll_.stop();
                QMetaObject::invokeMethod(this, &ReadyForwarder::proveResponsive, Qt::QueuedConnection);
            }
            return;
        }
        switch (scenario) {
        case TranslationScenario::ReadyFirst:
        case TranslationScenario::FailedReadyFirst:
            if (seen(EntryPhase::RoleWaitingForStartupWork) && control_->at(Pause::BeforeReclaim)) {
                poll_.stop();
                checkpoint();
                control_->unblock();
            }
            return;
        case TranslationScenario::ReclaimFirst:
            if (reclaimed && pending_) {
                poll_.stop();
                checkpoint();
                forward();
            }
            return;
        case TranslationScenario::FailedReclaimFirst:
            if (pending_ && control_->at(Pause::BeforeReclaim)) {
                poll_.stop();
                checkpoint();
                control_->unblock();
            }
            return;
        case TranslationScenario::StopBeforeLaunch:
        case TranslationScenario::ExitBeforeLaunch:
            if (!control_->at(Pause::BeforeLaunch)) {
                return;
            }
            break;
        case TranslationScenario::StopDuringRead:
        case TranslationScenario::FailedStopReading:
        case TranslationScenario::ExitDuringRead:
        case TranslationScenario::ExitAtHandoff:
            if (!control_->at(Pause::Reading)) {
                return;
            }
            break;
        case TranslationScenario::StopBeforeDelivery:
            if (!control_->at(Pause::BeforeDelivery)) {
                return;
            }
            break;
        case TranslationScenario::StopAfterReclaim:
            if (!reclaimed || !pending_) {
                return;
            }
            break;
        case TranslationScenario::StopAfterReady:
        case TranslationScenario::FailedStopBeforeReclaim:
            if (!forwarded || !control_->at(Pause::BeforeReclaim)) {
                return;
            }
            break;
        default:
            poll_.stop();
            return;
        }

        checkpoint();
        if (scenario == TranslationScenario::ExitBeforeLaunch || scenario == TranslationScenario::ExitDuringRead
            || scenario == TranslationScenario::ExitAtHandoff) {
            waitingForFinishingLoop_ = true;
            QCoreApplication::exit(EXIT_SUCCESS);
            if (scenario == TranslationScenario::ExitAtHandoff) {
                control_->unblock();
            }
        } else {
            poll_.stop();
            control_->slot->requestShutdown();
            QMetaObject::invokeMethod(this, &ReadyForwarder::proveResponsive, Qt::QueuedConnection);
        }
    }

    std::shared_ptr<Control> control_;
    QTimer poll_;
    TranslationReadyReceiver* pending_ = nullptr;
    bool cancelled_ = false;
    bool waitingForFinishingLoop_ = false;
};

} // namespace

TranslationDependencies makeTranslationDependencies(resources::Audience)
{
    const auto scenario = fixture::description().translationScenario;
    auto control = std::make_shared<Control>(scenario);
    TranslationDependencies dependencies;
    if (!control->gate) {
        return dependencies;
    }
    dependencies.source = std::make_unique<ReadSource>(control);
    dependencies.loader = std::make_unique<FixtureLoader>(scenario);
    dependencies.registry = std::make_unique<FixtureRegistry>(control);
    dependencies.delivery = std::make_unique<FixtureDelivery>(control);
    dependencies.workObserver = std::make_unique<WorkObserver>();
    dependencies.forwarder = std::make_unique<ReadyForwarder>(control);
    dependencies.resourceObserver = std::make_unique<NoticeObserver>();
    return dependencies;
}

} // namespace motedeck::app
