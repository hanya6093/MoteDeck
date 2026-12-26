#include "common/diagnostics/qt_log_bridge.h"

#include <mutex>
#include <thread>
#include <utility>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

#ifdef MOTEDECK_TEST_QT_GUARD_OBSERVATION
#include "common/diagnostics/qt_log_guard_observation.h"
#endif

#include <QCoreApplication>
#include <QLoggingCategory>

#include "common/diagnostics/admission_gate.h"

namespace motedeck::diagnostics {
namespace {

Q_LOGGING_CATEGORY(diagnosticsCategory, "motedeck.diagnostics")

struct Registry {
    std::mutex management;
    detail::AdmissionGate gate;
    const EventSink* sink = nullptr;
    QtMessageHandler previous = nullptr;
    bool guarded = false;
    bool guardAttempted = false;
    bool bound = false;
};

Registry registry;
thread_local bool inHandler = false;

#ifdef MOTEDECK_TEST_QT_GUARD_OBSERVATION
std::atomic<std::uint64_t> silentMessages{0};
static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
#endif

void silenceQtMessage(QtMsgType, const QMessageLogContext&, const QString&) noexcept
{
#ifdef MOTEDECK_TEST_QT_GUARD_OBSERVATION
    silentMessages.fetch_add(1, std::memory_order_relaxed);
#endif
}

#if defined(_MSC_VER) && defined(_DEBUG)
int discardCrtError(int type, int* result) noexcept
{
    if (type != _CRT_ERROR) {
        return 0;
    }
    *result = -1;
    return 1;
}

int __cdecl silenceCrtReport(int type, char*, int* result) noexcept
{
    return discardCrtError(type, result);
}

int __cdecl silenceWideCrtReport(int type, wchar_t*, int* result) noexcept
{
    return discardCrtError(type, result);
}
#endif

bool installCrtProtection() noexcept
{
#if defined(_MSC_VER) && defined(_DEBUG)
    if (_CrtSetReportHook2(_CRT_RPTHOOK_INSTALL, silenceCrtReport) < 0) {
        return false;
    }
    if (_CrtSetReportHookW2(_CRT_RPTHOOK_INSTALL, silenceWideCrtReport) < 0) {
        _CrtSetReportHook2(_CRT_RPTHOOK_REMOVE, silenceCrtReport);
        return false;
    }
#endif
    return true;
}

bool removeCrtProtection() noexcept
{
#if defined(_MSC_VER) && defined(_DEBUG)
    const auto wide = _CrtSetReportHookW2(_CRT_RPTHOOK_REMOVE, silenceWideCrtReport);
    const auto narrow = _CrtSetReportHook2(_CRT_RPTHOOK_REMOVE, silenceCrtReport);
    return wide >= 0 && narrow >= 0;
#else
    return true;
#endif
}

void drainRegistration() noexcept
{
    while (!registry.gate.drained()) {
        std::this_thread::yield();
    }
}

Event qtEvent(QtMsgType type) noexcept
{
    Event event;
    switch (type) {
    case QtDebugMsg:
        event.kind = EventKind::QtDebug;
        event.count = 1;
        break;
    case QtInfoMsg:
        event.kind = EventKind::QtInfo;
        event.count = 1;
        break;
    case QtWarningMsg:
        event.kind = EventKind::QtWarning;
        event.result = Result::Degraded;
        event.reason = Reason::Unknown;
        break;
    case QtCriticalMsg:
    case QtFatalMsg:
        event.kind = type == QtCriticalMsg ? EventKind::QtCritical : EventKind::QtFatal;
        event.result = Result::Failed;
        event.reason = Reason::Unknown;
        break;
    }
    return event;
}

void handleQtMessage(QtMsgType type, const QMessageLogContext&, const QString&) noexcept
{
    if (!registry.gate.enter()) {
        return;
    }
    if (!inHandler) {
        inHandler = true;
        registry.sink->trySubmit(qtEvent(type));
        inHandler = false;
    }
    registry.gate.leave();
}

} // namespace

QtMessageGuard::QtMessageGuard() noexcept
{
    try {
        const std::lock_guard lock{registry.management};
        if (registry.guardAttempted || QCoreApplication::instance()) {
            return;
        }
        registry.guardAttempted = true;
        if (!installCrtProtection()) {
            return;
        }
        registry.previous = qInstallMessageHandler(silenceQtMessage);
        registry.guarded = true;
        installed_ = true;
    } catch (...) {
        installed_ = false;
    }
}

QtMessageGuard::~QtMessageGuard()
{
    restore();
}

bool QtMessageGuard::installed() const noexcept
{
    return installed_;
}

bool QtMessageGuard::restore() noexcept
{
    if (!installed_) {
        return restored_;
    }
    try {
        const std::lock_guard lock{registry.management};
        if (QCoreApplication::instance() || registry.sink) {
            return false;
        }
        const auto previous = qInstallMessageHandler(registry.previous);
        const auto restoredCrt = removeCrtProtection();
        restored_ = previous == silenceQtMessage && restoredCrt;
        registry.previous = nullptr;
        registry.guarded = false;
        installed_ = false;
        return restored_;
    } catch (...) {
        return false;
    }
}

QtLogBridge::QtLogBridge(EventSink sink)
    : sink_(std::move(sink))
{
    const std::lock_guard lock{registry.management};
    if (!registry.guarded || registry.bound || !QCoreApplication::instance()) {
        return;
    }
    diagnosticsCategory();
    registry.bound = true;
    if (qInstallMessageHandler(handleQtMessage) != silenceQtMessage) {
        qInstallMessageHandler(silenceQtMessage);
        return;
    }
    registry.sink = &sink_;
    registry.gate.open();
    installed_ = true;
}

QtLogBridge::~QtLogBridge()
{
    if (!installed_) {
        return;
    }
    const std::lock_guard lock{registry.management};
    registry.gate.seal();
    qInstallMessageHandler(silenceQtMessage);
    drainRegistration();
    registry.sink = nullptr;
}

bool QtLogBridge::installed() const noexcept
{
    return installed_;
}

#ifdef MOTEDECK_TEST_QT_GUARD_OBSERVATION
std::uint64_t test::silentQtMessageCount() noexcept
{
    return silentMessages.load(std::memory_order_relaxed);
}
#endif

} // namespace motedeck::diagnostics
