#include "process/fixture.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>

#include <QCoreApplication>
#include <QTimer>
#include <QVariant>

namespace motedeck::app {
namespace {

namespace fixture = process::test;

bool offscreenPluginMatches() noexcept
{
#ifdef _DEBUG
    constexpr wchar_t name[] = L"qoffscreend.dll";
#else
    constexpr wchar_t name[] = L"qoffscreen.dll";
#endif
    const auto plugin = ::GetModuleHandleW(name);
    std::array<wchar_t, 1024> actual{};
    const DWORD length = plugin ? ::GetModuleFileNameW(plugin, actual.data(), static_cast<DWORD>(actual.size())) : 0;
    if (length == 0 || length >= actual.size()) {
        return false;
    }
    constexpr wchar_t expected[] = MOTEDECK_TEST_QT_PREFIX L"/plugins/platforms/"
#ifdef _DEBUG
        L"qoffscreend.dll";
#else
        L"qoffscreen.dll";
#endif
    std::replace(actual.begin(), actual.begin() + length, L'\\', L'/');
    return ::CompareStringOrdinal(actual.data(), static_cast<int>(length), expected, -1, TRUE) == CSTR_EQUAL;
}

class FixtureOwner final : public QObject, public EntryOwner {
public:
    explicit FixtureOwner(ProcessRole role) : role_(role)
    {
        connect(&stopPoll_, &QTimer::timeout, this, &FixtureOwner::checkStop);
        if (fixture::description().exitScenario == fixture::ExitScenario::RepeatedExit) {
            connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &FixtureOwner::repeatExit);
        } else if (fixture::description().exitScenario == fixture::ExitScenario::LateBridge) {
            lateBridge_.reset(::CreateEventW(nullptr, TRUE, FALSE, nullptr));
            lateRelease_.setSingleShot(true);
            lateRelease_.setTimerType(Qt::PreciseTimer);
            connect(&lateRelease_, &QTimer::timeout, this, &FixtureOwner::releaseBridge);
        }
        stopPoll_.start(10);
    }

    std::unique_ptr<diagnostics::LogPlatform> makeLogPlatform() override { return fixture::makeObservedPlatform(role_); }
    EntryContext context() const noexcept override { return EntryContext::Idle; }

    void observe(EntryPhase phase) noexcept override
    {
        if (phase == EntryPhase::ApplicationCreated) {
            const auto* application = QCoreApplication::instance();
            const bool widget = application && application->inherits("QApplication");
            fixture::evidence().applicationVerified = application && widget == (role_ == ProcessRole::Widget);
        }
        if (phase == EntryPhase::RoleReleased) {
            stopPoll_.stop();
            lateRelease_.stop();
            roleReleased_ = true;
        }
        record(fixture::evidence().phases[static_cast<std::size_t>(phase)]);
        fixture::observeQtPhase(phase);
        if (phase == EntryPhase::RoleInitialized && fixture::description().exitScenario == fixture::ExitScenario::RepeatedExit) {
            externalExit();
        } else if (phase == EntryPhase::BridgeBound && lateBridge_) {
            if (QMetaObject::invokeMethod(this, &FixtureOwner::armBridgeRelease, Qt::QueuedConnection)) {
                fixture::evidence().lateBridgeReleased = ::WaitForSingleObject(lateBridge_.get(), 8000) == WAIT_OBJECT_0;
            }
        }
    }

    void observeWindow(QObject& window, const WindowState& state) noexcept override
    {
        auto& observed = fixture::evidence();
        ++observed.windows;
        observed.window = state;
        connect(&window, &QObject::destroyed, this, &FixtureOwner::windowDestroyed, Qt::DirectConnection);
        observed.offscreen = QCoreApplication::instance()->property("platformName").toString() == QStringLiteral("offscreen");
        observed.pluginVerified = offscreenPluginMatches();
    }

private:
    void record(fixture::PhaseEvidence& observed) noexcept
    {
        ++observed.count;
        observed.sequence = sequence_.fetch_add(1, std::memory_order_relaxed) + 1;
        observed.thread = ::GetCurrentThreadId();
    }

    void windowDestroyed() noexcept { record(fixture::evidence().windowDestroyed); }

    void externalExit() noexcept
    {
        ++fixture::evidence().externalExits;
        QCoreApplication::exit(EXIT_SUCCESS);
    }

    void repeatExit() noexcept
    {
        externalExit();
        QTimer::singleShot(0, this, &FixtureOwner::externalExit);
    }

    void armBridgeRelease() noexcept
    {
        if (!roleReleased_) {
            lateRelease_.start(5250);
        }
    }
    void releaseBridge() noexcept { ::SetEvent(lateBridge_.get()); }

    void checkStop() noexcept
    {
        if (fixture::fixtureStopRequested()) {
            stopPoll_.stop();
            QCoreApplication::quit();
        }
    }

    ProcessRole role_;
    std::atomic<unsigned> sequence_{0};
    QTimer stopPoll_;
    QTimer lateRelease_;
    fixture::Handle lateBridge_;
    bool roleReleased_ = false;
};

} // namespace

std::unique_ptr<EntryOwner> makeEntryDependencies(ProcessRole role)
{
    const auto image = fixture::fixtureImage();
    if (!fixture::confirmFixture(role, image)) {
        return {};
    }
    if (image == fixture::Image::Regular && !fixture::writeStreamProbes(role)) {
        return {};
    }
    return std::make_unique<FixtureOwner>(role);
}

} // namespace motedeck::app
