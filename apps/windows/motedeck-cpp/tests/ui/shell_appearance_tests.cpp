#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string_view>

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPalette>
#include <QSettings>
#include <QTemporaryDir>

#include <windows.h>

#include "app/resources/text.h"
#include "platform/windows/ui/appearance_file.h"
#include "ui/main_window.h"
#include "standalone_widget_session.h"

namespace motedeck::ui::test {
namespace {

using namespace resources;
using namespace std::chrono_literals;

constexpr bool chineseBuild = std::string_view(MOTEDECK_TEST_LANGUAGE) == "zh_CN";

template<typename Predicate>
bool dispatchUntil(Predicate predicate)
{
    QElapsedTimer deadline;
    deadline.start();
    while (!predicate() && deadline.elapsed() < 4000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return predicate();
}

QString appearancePath(const QString& root)
{
    return QDir(root).filePath(QStringLiteral("MoteDeck/ui.ini"));
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) && file.open(QIODevice::WriteOnly)
        && file.write(bytes) == bytes.size() && file.flush();
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

QStringList pathsIn(const QString& root)
{
    QStringList entries;
    QDirIterator reader(root, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (reader.hasNext()) {
        entries.append(QDir(root).relativeFilePath(reader.next()));
    }
    entries.sort();
    return entries;
}

void expectRead(const AppearanceRead& actual, AppearanceStatus status, std::optional<int> mode = {})
{
    EXPECT_EQ(actual.status, status);
    EXPECT_EQ(actual.mode, mode);
}

void expectFileUntouched(const QString& root, const QString& path, AppearanceStatus status, std::optional<int> mode = {})
{
    const auto bytes = readFile(path);
    const auto stamp = QFileInfo(path).lastModified();
    const auto entries = pathsIn(root);
    expectRead(readFromLocalRoot(root), status, mode);
    EXPECT_EQ(readFile(path), bytes);
    EXPECT_EQ(QFileInfo(path).lastModified(), stamp);
    EXPECT_EQ(pathsIn(root), entries);
}

class CurrentDirectory {
public:
    ~CurrentDirectory() { EXPECT_TRUE(QDir::setCurrent(original_)); }

private:
    const QString original_ = QDir::currentPath();
};

TEST(ShellAppearance, ProductLocation)
{
    QTemporaryDir first;
    QTemporaryDir second;
    QTemporaryDir current;
    ASSERT_TRUE(first.isValid() && second.isValid() && current.isValid());
    const CurrentDirectory restore;
    ASSERT_TRUE(QDir::setCurrent(current.path()));
    for (int mode : {0, 1, 2}) {
        const auto decoy = "[appearance]\nthemeMode=" + QByteArray::number((mode + 1) % 3) + '\n';
        ASSERT_TRUE(writeFile(QDir(first.path()).filePath(QStringLiteral("Widget/ui.ini")), decoy));
        ASSERT_TRUE(writeFile(appearancePath(second.path()), decoy));
        ASSERT_TRUE(writeFile(appearancePath(current.path()), decoy));
        ASSERT_TRUE(writeFile(QDir(current.path()).filePath(QStringLiteral("ui.ini")), decoy));
        const auto product = appearancePath(first.path());
        ASSERT_TRUE(writeFile(product, "[appearance]\r\nthemeMode=" + QByteArray::number(mode) + "\r\n"));
        expectFileUntouched(first.path(), product, AppearanceStatus::Loaded, mode);
        ASSERT_TRUE(QFile::remove(product));
        {
            QSettings legacy(product, QSettings::IniFormat);
            legacy.setValue(QStringLiteral("appearance/themeMode"), mode);
            legacy.sync();
            ASSERT_EQ(legacy.status(), QSettings::NoError);
        }
        expectFileUntouched(first.path(), product, AppearanceStatus::Loaded, mode);
    }
    expectRead(readFromLocalRoot(QString{}), AppearanceStatus::NoRoot);
    expectRead(readFromLocalRoot(QStringLiteral(".")), AppearanceStatus::NoRoot);
}

class ExclusiveFile {
public:
    explicit ExclusiveFile(const QString& path)
        : handle_(::CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, 0,
              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {}
    ~ExclusiveFile() { if (valid()) { ::CloseHandle(handle_); } }
    bool valid() const { return handle_ != INVALID_HANDLE_VALUE; }

private:
    HANDLE handle_;
};

std::unique_ptr<AppearanceFile> expectNoOpen(const QString&, AppearanceStatus&)
{
    ADD_FAILURE() << "An invalid root reached open";
    return {};
}

class InterruptedFile final : public AppearanceFile {
public:
    explicit InterruptedFile(bool shortRead) : shortRead_(shortRead) {}
    std::optional<std::uint64_t> size() noexcept override { return 6000; }

    std::optional<unsigned> read(char* buffer, unsigned capacity) noexcept override
    {
        if (!first_) {
            return shortRead_ ? std::optional<unsigned>(0) : std::nullopt;
        }
        first_ = false;
        std::fill_n(buffer, capacity, ' ');
        constexpr std::string_view invalid = "[appearance]\nthemeMode=99\n";
        std::copy(invalid.begin(), invalid.end(), buffer);
        return capacity;
    }

private:
    bool first_ = true;
    bool shortRead_;
};

std::unique_ptr<AppearanceFile> openShortRead(const QString&, AppearanceStatus&)
{
    return std::make_unique<InterruptedFile>(true);
}

std::unique_ptr<AppearanceFile> openFaultyRead(const QString&, AppearanceStatus&)
{
    return std::make_unique<InterruptedFile>(false);
}

TEST(ShellAppearance, ReadFallback)
{
    for (const auto* root : {"", ".", "Widget", "C:relative", "\\relative-to-drive", "//", "//server",
             "//server/", "//?/C:relative", "//./device"}) {
        expectRead(readFromLocalRoot(QString::fromLatin1(root), expectNoOpen), AppearanceStatus::NoRoot);
    }
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto path = appearancePath(temp.path());
    expectRead(readFromLocalRoot(temp.path()), AppearanceStatus::MissingDirectory);
    EXPECT_TRUE(pathsIn(temp.path()).isEmpty());
    ASSERT_TRUE(QDir(temp.path()).mkdir(QStringLiteral("MoteDeck")));
    const auto entries = pathsIn(temp.path());
    expectRead(readFromLocalRoot(temp.path()), AppearanceStatus::MissingFile);
    EXPECT_EQ(pathsIn(temp.path()), entries);
    ASSERT_TRUE(writeFile(path, "[appearance]\nthemeMode=1\n"));
    const auto stamp = QFileInfo(path).lastModified();
    {
        const ExclusiveFile exclusive(QDir::toNativeSeparators(path));
        ASSERT_TRUE(exclusive.valid());
        expectRead(readFromLocalRoot(temp.path()), AppearanceStatus::Access);
    }
    EXPECT_EQ(readFile(path), "[appearance]\nthemeMode=1\n");
    EXPECT_EQ(QFileInfo(path).lastModified(), stamp);
    for (DWORD error : {ERROR_ACCESS_DENIED, ERROR_SHARING_VIOLATION, ERROR_LOCK_VIOLATION}) {
        EXPECT_EQ(appearanceOpenError(error), AppearanceStatus::Access);
    }
    EXPECT_EQ(appearanceOpenError(ERROR_INVALID_HANDLE), AppearanceStatus::Io);
    expectRead(readFromLocalRoot(temp.path(), openShortRead), AppearanceStatus::Io);
    expectRead(readFromLocalRoot(temp.path(), openFaultyRead), AppearanceStatus::Io);
    EXPECT_EQ(QFileInfo(path).lastModified(), stamp);
    EXPECT_EQ(pathsIn(temp.path()).size(), 2);

    for (const auto* input : {"", "; comment\n[elsewhere]\nthemeMode=1", "[appearance]\nother=2"}) {
        ASSERT_TRUE(writeFile(path, input));
        expectFileUntouched(temp.path(), path, AppearanceStatus::MissingKey);
    }
    for (const auto* input : {"[appearance]\nthemeMode=1\nthemeMode=1", "[appearance]\nthemeMode=",
             "[appearance]\nthemeMode=text", "[appearance]\nthemeMode=-1", "[appearance]\nthemeMode=3",
             "[appearance]\nthemeMode=01", "[appearance\nthemeMode=1", "[appearance]\nstray\nthemeMode=1",
             "[appearance]\n=other=2\nthemeMode=1", "[appearance]\nthemeMode=1\n[appearance]\nthemeMode=2"}) {
        ASSERT_TRUE(writeFile(path, input));
        expectFileUntouched(temp.path(), path, AppearanceStatus::Invalid);
    }
    ASSERT_TRUE(writeFile(path, QByteArray("[appearance]\nthemeMode=2\n;") + '\0'));
    expectFileUntouched(temp.path(), path, AppearanceStatus::Invalid);
    const QByteArray longLine(9000, 'x');
    ASSERT_TRUE(writeFile(path, "\xef\xbb\xbf[other]\r\nfoo=" + longLine
        + "\r\n[appearance]\n" + longLine + "=other\n\t themeMode \t= 1 \t"));
    expectFileUntouched(temp.path(), path, AppearanceStatus::Loaded, 1);
    ASSERT_TRUE(writeFile(path, "[appearance]\nthemeMode=1" + QByteArray(9000, ' ') + '2'));
    expectFileUntouched(temp.path(), path, AppearanceStatus::Invalid);
}

class Gate {
public:
    void wait() noexcept
    {
        std::unique_lock<std::mutex> lock(mutex_);
        reached.store(true);
        timedOut = !ready_.wait_for(lock, 8s, [this] { return released_; });
    }

    void release() noexcept
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        released_ = true;
        ready_.notify_one();
    }

    std::atomic<bool> reached = false;
    std::atomic<bool> timedOut = false;

private:
    std::mutex mutex_;
    std::condition_variable ready_;
    bool released_ = false;
};

class GatedHandoff final : public CatalogHandoff {
public:
    void deliver(std::promise<CatalogLoadResults>& promise, CatalogLoadResults result) override
    {
        ++attempts;
        if (fail) {
            throw std::runtime_error("Test: catalog delivery rejected");
        }
        CatalogHandoff::deliver(promise, std::move(result));
    }

    void beforeReclaim() noexcept override { gate.wait(); }

    Gate gate;
    bool fail = false;
    std::atomic<unsigned> attempts = 0;
};

class GuiReply final : public QObject {
public:
    explicit GuiReply(Gate* releaseAfterReply = nullptr) : gate_(releaseAfterReply) {}
    void post() { QMetaObject::invokeMethod(this, &GuiReply::reply, Qt::QueuedConnection); }
    bool received = false;

private:
    void reply()
    {
        received = true;
        if (gate_) {
            gate_->release();
        }
    }

    Gate* const gate_;
};

class ScopedApplicationStyle {
public:
    ScopedApplicationStyle() { qApp->setQuitOnLastWindowClosed(false); }
    ~ScopedApplicationStyle()
    {
        qApp->setStyleSheet(style_);
        QApplication::setFont(font_);
        QApplication::setPalette(palette_);
        QCoreApplication::setAttribute(Qt::AA_SetPalette, paletteWasSet_);
        qApp->setQuitOnLastWindowClosed(lastWindow_);
    }

    static void systemColor(const QColor& color)
    {
        auto palette = qApp->palette();
        palette.setColor(QPalette::Active, QPalette::Window, color);
        QApplication::setPalette(palette);
    }

private:
    const QString style_ = qApp->styleSheet();
    const QFont font_ = QApplication::font();
    const QPalette palette_ = QApplication::palette();
    const bool paletteWasSet_ = QCoreApplication::testAttribute(Qt::AA_SetPalette);
    const bool lastWindow_ = qApp->quitOnLastWindowClosed();
};

class TestSetup final : public WindowSetup {
public:
    bool acceptPresentation(const AppearanceRead& appearance, const ThemeResult& theme) override
    {
        ++calls;
        observed = appearance;
        applied = theme;
        if (hostToStop) {
            hostToStop->requestStop();
        }
        return allow;
    }

    unsigned calls = 0;
    bool allow = true;
    AppearanceRead observed;
    ThemeResult applied;
    StandaloneWidgetSession* hostToStop = nullptr;
};

class StartupProbe final : public QObject, public ResourceObserver {
public:
    StartupProbe() { qApp->installEventFilter(this); }
    ~StartupProbe() override { qApp->removeEventFilter(this); }

    void report(ResourceNotice notice) noexcept override
    {
        if (notice.result == ResourceResult::Begin
            && (notice.kind == ResourceKind::Common || notice.kind == ResourceKind::Light || notice.kind == ResourceKind::Dark)) {
            ++styleBegins;
        }
    }

    unsigned styleBegins = 0;
    unsigned styleReads = 0;
    unsigned constructed = 0;
    unsigned shown = 0;
    unsigned painted = 0;
    unsigned destroyed = 0;
    QColor firstPaintColor;
    QString wordAtWindowDestruction;
    QString wordAtStyleDestruction;
    bool reclaimedBeforeStyle = false;
    std::unique_ptr<TestSetup>* invalidateAtPolish = nullptr;
    StandaloneWidgetSession* host = nullptr;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        auto* window = qobject_cast<MainWindow*>(watched);
        if (window && event->type() == QEvent::Polish) {
            ++constructed;
            connect(window, &QObject::destroyed, this, &StartupProbe::windowDestroyed);
            if (invalidateAtPolish) {
                invalidateAtPolish->reset();
            }
        }
        if (window && event->type() == QEvent::Show) {
            ++shown;
        }
        if (window && event->type() == QEvent::Paint && painted++ == 0) {
            firstPaintColor = window->palette().color(QPalette::Active, QPalette::Window);
        }
        return false;
    }

private:
    void windowDestroyed()
    {
        ++destroyed;
        wordAtWindowDestruction = text::device();
    }
};

class RecordingStyle final : public StyleSource {
public:
    RecordingStyle(StartupProbe& probe, bool fail = false) : probe_(probe), real_(makeStyleSource()), fail_(fail) {}
    ~RecordingStyle() override { probe_.wordAtStyleDestruction = text::device(); }

    StyleRead read(StyleId id) override
    {
        if (++probe_.styleReads == 1 && probe_.host) {
            probe_.reclaimedBeforeStyle = probe_.host->counts().appearanceReclaimed == 1;
        }
        return fail_ ? StyleRead{{}, ResourceError::Missing} : real_->read(id);
    }

private:
    StartupProbe& probe_;
    std::unique_ptr<StyleSource> real_;
    bool fail_;
};

StandaloneInputs inputsFor(StartupProbe& probe, bool styleFail = false)
{
    StandaloneInputs inputs;
    inputs.style = std::make_unique<RecordingStyle>(probe, styleFail);
    inputs.observer = &probe;
    return inputs;
}

class ScopedSession {
public:
    ScopedSession(ShellIntent intent, WindowSetup& setup, StandaloneInputs inputs, Gate* letFinish = nullptr)
        : session(*qApp, intent, setup, std::move(inputs)), gate_(letFinish) {}

    ~ScopedSession()
    {
        if (gate_) {
            gate_->release();
        }
        session.drainAfterLoop();
    }

    StandaloneWidgetSession session;

private:
    Gate* const gate_;
};

void expectNoAssembly(const StandaloneWidgetSession& host, const StartupProbe& probe)
{
    EXPECT_EQ(host.counts().shellStarts, 0U);
    EXPECT_EQ(host.counts().shellCompletions, 0U);
    EXPECT_EQ(probe.styleReads, 0U);
    EXPECT_EQ(probe.styleBegins, 0U);
    EXPECT_EQ(probe.constructed, 0U);
    EXPECT_EQ(probe.shown, 0U);
}

CatalogLoadResults throwCatalogResult()
{
    throw std::runtime_error("Test: catalog worker read error");
}

class ThrowCatalogLoader final : public CatalogLoader {
public:
    std::future<CatalogLoadResults> launch(std::vector<CatalogId>, std::unique_ptr<CatalogSource>) override
    {
        return std::async(std::launch::async, throwCatalogResult);
    }
};

TEST(ShellAppearance, AdmissionAndStop)
{
    for (bool beforeStart : {true, false}) {
        const ScopedApplicationStyle restore;
        StartupProbe probe;
        TestSetup setup;
        ScopedSession run(ShellIntent::HiddenIdle, setup, inputsFor(probe));
        auto& host = run.session;
        if (!beforeStart) {
            ASSERT_TRUE(host.start());
        }
        host.requestStop();
        host.requestStop();
        EXPECT_FALSE(host.start());
        host.drainAfterLoop();
        expectNoAssembly(host, probe);
        EXPECT_EQ(host.counts().ready, 0U);
        EXPECT_EQ(host.counts().sessionStarts, beforeStart ? 0U : 1U);
        EXPECT_EQ(host.counts().catalogReclaimed, !beforeStart && chineseBuild ? 1U : 0U);
        EXPECT_EQ(host.counts().sessionStops, beforeStart ? 0U : 1U);
        EXPECT_EQ(host.counts().sessionDestroyed, beforeStart ? 0U : 1U);
    }
    for (bool deliveryFails : {false, true}) {
        if (!chineseBuild) {
            break;
        }
        const ScopedApplicationStyle restore;
        GatedHandoff handoff;
        handoff.fail = deliveryFails;
        StartupProbe probe;
        TestSetup setup;
        auto inputs = inputsFor(probe);
        inputs.catalogHandoff = &handoff;
        ScopedSession run(ShellIntent::HiddenIdle, setup, std::move(inputs), &handoff.gate);
        auto& host = run.session;
        ASSERT_TRUE(host.start());
        ASSERT_TRUE(dispatchUntil([&host, &handoff] { return host.counts().ready == 1 && handoff.gate.reached; }));
        EXPECT_TRUE(host.catalogPending());
        GuiReply reply;
        reply.post();
        ASSERT_TRUE(dispatchUntil([&reply] { return reply.received; }));
        expectNoAssembly(host, probe);
        if (!deliveryFails) {
            host.requestStop();
        }
        handoff.gate.release();
        ASSERT_TRUE(dispatchUntil([&host] { return host.done(); }));
        expectNoAssembly(host, probe);
        EXPECT_EQ(host.cleanupFailed(), deliveryFails);
        EXPECT_EQ(host.counts().catalogReclaimed, 1U);
        EXPECT_EQ(host.counts().sessionStops, 1U);
        EXPECT_EQ(host.counts().sessionDestroyed, 1U);
        EXPECT_EQ(handoff.attempts.load(), 1U);
        EXPECT_FALSE(handoff.gate.timedOut);
    }
    const ScopedApplicationStyle restore;
    StartupProbe probe;
    TestSetup setup;
    auto inputs = inputsFor(probe);
    inputs.catalogLoader = std::make_unique<ThrowCatalogLoader>();
    ScopedSession run(ShellIntent::HiddenIdle, setup, std::move(inputs));
    ASSERT_TRUE(run.session.start());
    ASSERT_TRUE(dispatchUntil([&run] { return run.session.startResult().has_value(); }));
    EXPECT_EQ(run.session.language().language, chineseBuild ? TranslationLanguage::EnglishFallback : TranslationLanguage::EnglishBuild);
    EXPECT_EQ(run.session.startResult()->state, ShellState::HiddenReady);
    EXPECT_EQ(run.session.counts().catalogReclaimed, chineseBuild ? 1U : 0U);
}

class HiddenCheck final : public QObject {
public:
    explicit HiddenCheck(StandaloneWidgetSession& host) : host_(host) {}

    void initialized()
    {
        ++calls;
        ASSERT_TRUE(host_.startResult());
        const auto outcome = *host_.startResult();
        ASSERT_EQ(outcome.state, ShellState::HiddenReady);
        expectRead(outcome.appearance, AppearanceStatus::NotRequested);
        ASSERT_NE(host_.shell(), nullptr);
        auto* window = host_.shell()->window();
        ASSERT_NE(window, nullptr);
        EXPECT_TRUE(window->isHidden());
        EXPECT_EQ(window->size(), QSize(880, 660));
        EXPECT_TRUE(window->windowFlags().testFlag(Qt::FramelessWindowHint));
        EXPECT_FALSE(host_.shell()->start(ShellIntent::HiddenIdle));
        EXPECT_EQ(host_.shell()->outcome().state, ShellState::HiddenReady);
        EXPECT_EQ(host_.shell()->window(), window);
    }

    unsigned calls = 0;

private:
    StandaloneWidgetSession& host_;
};

class UnusedSource final : public AppearanceSource {
public:
    AppearanceRead read() override
    {
        ADD_FAILURE() << "Hidden startup requested appearance";
        return {AppearanceStatus::Io, {}};
    }
};

TEST(ShellAppearance, HiddenSynchronous)
{
    const ScopedApplicationStyle restore;
    ScopedApplicationStyle::systemColor(Qt::white);
    StartupProbe probe;
    TestSetup setup;
    auto inputs = inputsFor(probe);
    inputs.appearance = std::make_unique<UnusedSource>();
    inputs.readLauncher = makeAppearanceReadLauncher();
    ScopedSession run(ShellIntent::HiddenIdle, setup, std::move(inputs));
    auto& host = run.session;
    HiddenCheck check(host);
    QObject::connect(&host, &StandaloneWidgetSession::enteredShell, &check, &HiddenCheck::initialized);
    ASSERT_TRUE(host.start());
    ASSERT_TRUE(dispatchUntil([&check] { return check.calls != 0; }));
    ASSERT_NE(host.shell(), nullptr);
    EXPECT_EQ(host.shell()->outcome().effectiveTheme, Theme::Light);
    EXPECT_EQ(setup.applied.requestedMode, 0);
    EXPECT_EQ(probe.constructed, 1U);
    EXPECT_EQ(probe.styleReads, 2U);
    EXPECT_EQ(probe.styleBegins, 2U);
    EXPECT_EQ(setup.calls, 1U);
    EXPECT_EQ(probe.shown, 0U);
    EXPECT_EQ(host.counts().shellCompletions, 0U);
    EXPECT_EQ(host.appearanceTask(), nullptr);
    const auto wordWhileActive = text::device();
    host.requestStop();
    host.requestStop();
    host.drainAfterLoop();
    EXPECT_EQ(probe.constructed, 1U);
    EXPECT_EQ(probe.destroyed, 1U);
    EXPECT_EQ(probe.wordAtWindowDestruction, wordWhileActive);
    EXPECT_EQ(probe.wordAtStyleDestruction, wordWhileActive);
    EXPECT_EQ(text::device(), QStringLiteral("Device"));
    EXPECT_EQ(host.counts().sessionStops, 1U);
    EXPECT_EQ(host.counts().sessionDestroyed, 1U);
}

QColor actualBackground(MainWindow& window)
{
    QImage image(window.size(), QImage::Format_RGB32);
    image.fill(Qt::magenta);
    window.render(&image);
    return image.pixelColor(220, 160);
}

QColor themeBackground(Theme theme)
{
    return QColor(theme == Theme::Dark ? "#0f0f0f" : "#f5f5f5");
}

void beforeFirstWindow(int mode, const QColor& initialSystem, Theme theme, bool styleFail)
{
    const ScopedApplicationStyle restore;
    ScopedApplicationStyle::systemColor(initialSystem);
    const auto defaultBackground = qApp->palette().color(QPalette::Active, QPalette::Window);
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    const auto path = appearancePath(temp.path());
    ASSERT_TRUE(writeFile(path, "[appearance]\nthemeMode=" + QByteArray::number(mode)));
    const auto stamp = QFileInfo(path).lastModified();
    StartupProbe probe;
    TestSetup setup;
    auto inputs = inputsFor(probe, styleFail);
    inputs.appearance = makeLocalAppearanceSource(temp.path());
    inputs.readLauncher = makeAppearanceReadLauncher();
    ScopedSession run(ShellIntent::Present, setup, std::move(inputs));
    auto& host = run.session;
    probe.host = &host;
    ASSERT_TRUE(host.start());
    ASSERT_TRUE(dispatchUntil([&host, &probe] { return host.counts().shellCompletions == 1 && probe.painted != 0; }));
    ASSERT_NE(host.shell(), nullptr);
    ASSERT_NE(host.shell()->window(), nullptr);
    auto& window = *host.shell()->window();
    EXPECT_TRUE(window.isVisible());
    EXPECT_EQ(host.startResult()->state, ShellState::Pending);
    EXPECT_EQ(host.shell()->outcome().state, ShellState::Shown);
    EXPECT_EQ(host.shell()->outcome().effectiveTheme, theme);
    expectRead(host.shell()->outcome().appearance, AppearanceStatus::Loaded, mode);
    EXPECT_TRUE(probe.reclaimedBeforeStyle);
    EXPECT_EQ(probe.constructed, 1U);
    EXPECT_EQ(probe.shown, 1U);
    const auto expected = styleFail ? defaultBackground : themeBackground(theme);
    EXPECT_EQ(probe.firstPaintColor, expected);
    EXPECT_EQ(actualBackground(window), expected);
    std::cout << "First frame " << mode << ' ' << expected.name().toStdString()
        << ' ' << window.logicalDpiX() << " dpi " << window.devicePixelRatioF() << " dpr\n";
    EXPECT_EQ(host.counts().ready, 1U);
    EXPECT_EQ(host.counts().shellStarts, 1U);
    EXPECT_EQ(host.counts().appearanceReclaimed, 1U);
    EXPECT_EQ(host.language().language, chineseBuild ? TranslationLanguage::Chinese : TranslationLanguage::EnglishBuild);
    if (!styleFail) {
        auto palette = qApp->palette();
        const auto changedColor = initialSystem == Qt::black ? Qt::white : Qt::black;
        palette.setColor(QPalette::Active, QPalette::Window, changedColor);
        ASSERT_TRUE(QMetaObject::invokeMethod(qApp, "paletteChanged", Qt::DirectConnection, Q_ARG(QPalette, palette)));
        const auto changedTheme = changedColor == Qt::black ? Theme::Dark : Theme::Light;
        EXPECT_EQ(actualBackground(window), themeBackground(mode == 0 ? changedTheme : theme));
        EXPECT_EQ(probe.constructed, 1U);
        EXPECT_EQ(probe.shown, 1U);
    }
    host.drainAfterLoop();
    EXPECT_EQ(probe.destroyed, 1U);
    EXPECT_EQ(QFileInfo(path).lastModified(), stamp);
    EXPECT_TRUE(temp.remove());
}

TEST(ShellAppearance, BeforeFirstWindow)
{
    ASSERT_EQ(QGuiApplication::platformName(), QStringLiteral("offscreen"));
    beforeFirstWindow(0, Qt::white, Theme::Light, false);
    beforeFirstWindow(0, Qt::black, Theme::Dark, false);
    beforeFirstWindow(1, Qt::black, Theme::Light, false);
    beforeFirstWindow(2, Qt::white, Theme::Dark, false);
    beforeFirstWindow(0, Qt::white, Theme::QtDefault, true);
}

struct ReadFacts final : AppearanceTaskObserver {
    void takingResult() noexcept override
    {
        receiver = std::this_thread::get_id();
        ++gets;
    }

    std::thread::id receiver;
    std::thread::id readThread;
    std::thread::id destroyedThread;
    unsigned gets = 0;
    unsigned reads = 0;
    unsigned destroyed = 0;
};

class RecordingSource final : public AppearanceSource {
public:
    RecordingSource(ReadFacts& facts, Gate* gate, bool fail = false, QString root = {})
        : facts_(facts), gate_(gate), fail_(fail), root_(std::move(root)) {}
    ~RecordingSource() override
    {
        facts_.destroyedThread = std::this_thread::get_id();
        ++facts_.destroyed;
    }

    AppearanceRead read() override
    {
        facts_.readThread = std::this_thread::get_id();
        ++facts_.reads;
        if (gate_) {
            if (root_.isEmpty()) {
                gate_->wait();
            } else {
                const ExclusiveFile file(QDir::toNativeSeparators(appearancePath(root_)));
                if (!file.valid()) {
                    throw std::runtime_error("Test: could not hold the temporary appearance file");
                }
                gate_->wait();
            }
        }
        if (fail_) {
            throw std::runtime_error("Test: appearance source rejected");
        }
        return root_.isEmpty() ? AppearanceRead{AppearanceStatus::Loaded, 2} : readFromLocalRoot(root_);
    }

private:
    ReadFacts& facts_;
    Gate* const gate_;
    bool fail_;
    QString root_;
};

enum class LaunchCase { Creation, Throw, Empty, Deferred, ThrowSource, ThrowGet };

std::thread rejectAppearanceThread(AppearanceThreadEntry, void*)
{
    throw std::runtime_error("Test: thread creation rejected");
}

AppearanceRead deferredRead(std::unique_ptr<AppearanceSource> source)
{
    return source->read();
}

AppearanceRead throwReadResult(std::unique_ptr<AppearanceSource>)
{
    throw std::runtime_error("Test: asynchronous get rejected");
}

class FaultyLauncher final : public ReadLauncher {
public:
    explicit FaultyLauncher(LaunchCase choice) : choice_(choice) {}

    std::future<AppearanceRead> launch(std::unique_ptr<AppearanceSource> source) override
    {
        switch (choice_) {
        case LaunchCase::Throw:
            throw std::runtime_error("Test: launcher rejected");
        case LaunchCase::Deferred:
            return std::async(std::launch::deferred, deferredRead, std::move(source));
        case LaunchCase::ThrowGet:
            return std::async(std::launch::async, throwReadResult, std::move(source));
        default:
            return {};
        }
    }

private:
    LaunchCase choice_;
};

class RepeatReclaim final : public QObject {
public:
    explicit RepeatReclaim(AppearanceReadTask& receiver) : receiver_(receiver)
    {
        connect(&receiver_, &AppearanceReadTask::reclaimed, this, &RepeatReclaim::afterJoin);
    }

    bool sent = false;

private:
    void afterJoin()
    {
        if (!sent && !receiver_.pending()) {
            sent = true;
            receiver_.reclaimed();
        }
    }

    AppearanceReadTask& receiver_;
};

TEST(ShellAppearance, LaunchFallback)
{
    for (auto choice : {LaunchCase::Creation, LaunchCase::Throw, LaunchCase::Empty, LaunchCase::Deferred,
             LaunchCase::ThrowSource, LaunchCase::ThrowGet}) {
        SCOPED_TRACE(static_cast<int>(choice));
        const ScopedApplicationStyle restore;
        ScopedApplicationStyle::systemColor(Qt::white);
        ReadFacts facts;
        StartupProbe probe;
        TestSetup setup;
        auto inputs = inputsFor(probe);
        inputs.appearance = std::make_unique<RecordingSource>(facts, nullptr, choice == LaunchCase::ThrowSource);
        inputs.readLauncher = choice == LaunchCase::ThrowSource ? makeAppearanceReadLauncher() : std::make_unique<FaultyLauncher>(choice);
        inputs.appearanceObserver = &facts;
        if (choice == LaunchCase::Creation) {
            inputs.threadFactory = rejectAppearanceThread;
        }
        ScopedSession run(ShellIntent::Present, setup, std::move(inputs));
        ASSERT_TRUE(run.session.start());
        ASSERT_TRUE(dispatchUntil([&run] { return run.session.counts().shellCompletions == 1; }));
        const bool acceptedFuture = choice == LaunchCase::ThrowSource || choice == LaunchCase::ThrowGet;
        expectRead(run.session.shell()->outcome().appearance, acceptedFuture ? AppearanceStatus::Io : AppearanceStatus::StartFailed);
        EXPECT_EQ(run.session.shell()->outcome().state, ShellState::Shown);
        EXPECT_EQ(setup.applied.requestedMode, 0);
        EXPECT_EQ(setup.calls, 1U);
        EXPECT_EQ(probe.shown, 1U);
        EXPECT_EQ(probe.constructed, 1U);
        EXPECT_EQ(facts.gets, acceptedFuture ? 1U : 0U);
        EXPECT_EQ(facts.reads, choice == LaunchCase::ThrowSource ? 1U : 0U);
        EXPECT_EQ(facts.destroyed, 1U);
        EXPECT_FALSE(run.session.appearancePending());
        EXPECT_EQ(run.session.counts().appearanceReclaimed, choice == LaunchCase::Creation ? 0U : 1U);
    }
}

TEST(ShellAppearance, StopAndRetry)
{
    {
        const ScopedApplicationStyle restore;
        ReadFacts facts;
        Gate gate;
        StartupProbe probe;
        TestSetup setup;
        auto inputs = inputsFor(probe);
        inputs.appearance = std::make_unique<RecordingSource>(facts, &gate);
        inputs.readLauncher = makeAppearanceReadLauncher();
        inputs.appearanceObserver = &facts;
        ScopedSession run(ShellIntent::Present, setup, std::move(inputs), &gate);
        auto& host = run.session;
        ASSERT_TRUE(host.start());
        ASSERT_TRUE(dispatchUntil([&gate] { return gate.reached.load(); }));
        ASSERT_TRUE(host.appearancePending());
        host.requestStop();
        host.requestStop();
        EXPECT_FALSE(host.start());
        ASSERT_NE(host.shell(), nullptr);
        EXPECT_EQ(host.shell()->outcome().state, ShellState::Cancelled);
        EXPECT_FALSE(host.shell()->start(ShellIntent::Present));
        auto* receiver = host.appearanceTask();
        ASSERT_NE(receiver, nullptr);
        RepeatReclaim repeat(*receiver);
        QMetaObject::invokeMethod(receiver, &AppearanceReadTask::reclaimed, Qt::QueuedConnection);
        ASSERT_TRUE(dispatchUntil([&host] { return host.shell() == nullptr; }));
        QMetaObject::invokeMethod(receiver, &AppearanceReadTask::reclaimed, Qt::QueuedConnection);
        GuiReply reply;
        reply.post();
        ASSERT_TRUE(dispatchUntil([&reply] { return reply.received; }));
        EXPECT_TRUE(host.appearancePending());
        EXPECT_FALSE(host.done());
        EXPECT_EQ(host.counts().appearanceReclaimed, 0U);
        gate.release();
        ASSERT_TRUE(dispatchUntil([&host] { return host.counts().appearanceReclaimed == 1; }));
        host.drainAfterLoop();
        EXPECT_TRUE(repeat.sent);
        EXPECT_EQ(host.counts().appearanceReclaimed, 1U);
        EXPECT_EQ(facts.gets, 1U);
        EXPECT_EQ(facts.reads, 1U);
        EXPECT_EQ(facts.destroyed, 1U);
        EXPECT_NE(facts.receiver, std::this_thread::get_id());
        EXPECT_NE(facts.readThread, facts.receiver);
        EXPECT_NE(facts.readThread, std::this_thread::get_id());
        EXPECT_NE(facts.destroyedThread, std::this_thread::get_id());
        EXPECT_EQ(probe.styleReads, 0U);
        EXPECT_EQ(probe.constructed, 0U);
        EXPECT_EQ(probe.shown, 0U);
        EXPECT_EQ(host.counts().shellCompletions, 0U);
        EXPECT_FALSE(gate.timedOut);
    }
    const ScopedApplicationStyle restore;
    StartupProbe probe;
    TestSetup setup;
    ScopedSession run(ShellIntent::HiddenIdle, setup, inputsFor(probe));
    setup.hostToStop = &run.session;
    ASSERT_TRUE(run.session.start());
    ASSERT_TRUE(dispatchUntil([&run] { return run.session.startResult().has_value(); }));
    EXPECT_EQ(run.session.startResult()->state, ShellState::Cancelled);
    EXPECT_EQ(setup.calls, 1U);
    EXPECT_EQ(probe.styleReads, 2U);
    EXPECT_EQ(probe.constructed, 0U);
    EXPECT_EQ(probe.shown, 0U);
    EXPECT_EQ(run.session.counts().shellCompletions, 0U);
    run.session.drainAfterLoop();
    EXPECT_EQ(run.session.counts().sessionDestroyed, 1U);
}

class ApplicationRun final : public QObject {
public:
    ApplicationRun(Gate& gate, StandaloneWidgetSession& host, bool earlyReturn)
        : gate_(gate), host_(host), earlyReturn_(earlyReturn), reply_(&gate)
    {
        connect(&poll_, &QTimer::timeout, this, &ApplicationRun::check);
        connect(&timeout_, &QTimer::timeout, this, &ApplicationRun::expired);
        timeout_.setSingleShot(true);
        poll_.start(5);
        timeout_.start(4000);
    }

    bool replied() const noexcept { return reply_.received; }

private:
    void check()
    {
        if (!gate_.reached) {
            return;
        }
        if (earlyReturn_ || host_.done()) {
            timeout_.stop();
            poll_.stop();
            QCoreApplication::exit(71);
        } else if (!stopRequested_) {
            stopRequested_ = true;
            host_.requestStop();
            reply_.post();
        }
    }
    void expired() { QCoreApplication::exit(72); }

    Gate& gate_;
    StandaloneWidgetSession& host_;
    const bool earlyReturn_;
    GuiReply reply_;
    QTimer poll_;
    QTimer timeout_;
    bool stopRequested_ = false;
};

void drainAndRestart(bool catalogStage, bool earlyReturn)
{
    const ScopedApplicationStyle restore;
    QTemporaryDir temp;
    ASSERT_TRUE(temp.isValid());
    ASSERT_TRUE(writeFile(appearancePath(temp.path()), "[appearance]\nthemeMode=2\n"));
    ReadFacts facts;
    Gate work;
    GatedHandoff handoff;
    Gate& gate = catalogStage ? handoff.gate : work;
    StartupProbe probe;
    TestSetup setup;
    auto inputs = inputsFor(probe);
    if (catalogStage) {
        inputs.catalogHandoff = &handoff;
    } else {
        inputs.appearance = std::make_unique<RecordingSource>(facts, &work, false, temp.path());
        inputs.readLauncher = makeAppearanceReadLauncher();
        inputs.appearanceObserver = &facts;
    }
    ScopedSession run(catalogStage ? ShellIntent::HiddenIdle : ShellIntent::Present, setup, std::move(inputs), &gate);
    auto& host = run.session;
    ASSERT_TRUE(host.start());
    ApplicationRun loop(gate, host, earlyReturn);
    ASSERT_EQ(QApplication::exec(), 71);
    if (earlyReturn) {
        EXPECT_TRUE(catalogStage ? host.catalogPending() : host.appearancePending());
        EXPECT_FALSE(host.done());
        GuiReply reply(&gate);
        reply.post();
        host.drainAfterLoop();
        EXPECT_TRUE(reply.received);
    } else {
        EXPECT_TRUE(host.done());
        EXPECT_TRUE(loop.replied());
    }
    EXPECT_FALSE(gate.timedOut);
    EXPECT_FALSE(host.cleanupFailed());
    EXPECT_FALSE(host.catalogPending());
    EXPECT_FALSE(host.appearancePending());
    EXPECT_EQ(host.counts().sessionStarts, 1U);
    EXPECT_EQ(host.counts().sessionStops, 1U);
    EXPECT_EQ(host.counts().sessionDestroyed, 1U);
    EXPECT_EQ(host.counts().catalogReclaimed, chineseBuild ? 1U : 0U);
    EXPECT_EQ(host.counts().appearanceReclaimed, catalogStage ? 0U : 1U);
    EXPECT_EQ(probe.styleReads, 0U);
    EXPECT_EQ(probe.shown, 0U);
    EXPECT_EQ(host.counts().shellCompletions, 0U);
    EXPECT_TRUE(temp.remove());
    EXPECT_FALSE(host.start());

    const ScopedApplicationStyle restoreRetry;
    StartupProbe retryProbe;
    TestSetup retrySetup;
    QTemporaryDir retryRoot;
    ASSERT_TRUE(retryRoot.isValid());
    ASSERT_TRUE(writeFile(appearancePath(retryRoot.path()), "[appearance]\nthemeMode=1\n"));
    auto retryInputs = inputsFor(retryProbe);
    retryInputs.appearance = makeLocalAppearanceSource(retryRoot.path());
    retryInputs.readLauncher = makeAppearanceReadLauncher();
    ScopedSession retry(ShellIntent::Present, retrySetup, std::move(retryInputs));
    ASSERT_TRUE(retry.session.start());
    ASSERT_TRUE(dispatchUntil([&retry] { return retry.session.counts().shellCompletions == 1; }));
    EXPECT_EQ(retry.session.shell()->outcome().state, ShellState::Shown);
    expectRead(retry.session.shell()->outcome().appearance, AppearanceStatus::Loaded, 1);
    EXPECT_EQ(retryProbe.shown, 1U);
    // Both application filters see the retry window. Their total must contain only that window.
    EXPECT_EQ(probe.shown, retryProbe.shown);
    EXPECT_EQ(host.counts().shellCompletions, 0U);
    EXPECT_EQ(host.counts().sessionDestroyed, 1U);
    retry.session.drainAfterLoop();
    EXPECT_TRUE(retryRoot.remove());
}

TEST(ShellAppearance, DrainBeforeRestart)
{
    for (bool earlyReturn : {false, true}) {
        if (chineseBuild) {
            drainAndRestart(true, earlyReturn);
        }
        drainAndRestart(false, earlyReturn);
    }
}

TEST(ShellAppearance, AssemblyFailure)
{
    for (const auto intent : {ShellIntent::HiddenIdle, ShellIntent::Present}) {
        for (bool dependencyLost : {false, true}) {
            const ScopedApplicationStyle restore;
            StartupProbe probe;
            auto setup = std::make_unique<TestSetup>();
            setup->allow = dependencyLost;
            probe.invalidateAtPolish = dependencyLost ? &setup : nullptr;
            QTemporaryDir temp;
            ASSERT_TRUE(temp.isValid());
            ASSERT_TRUE(writeFile(appearancePath(temp.path()), "[appearance]\nthemeMode=2\n"));
            auto inputs = inputsFor(probe);
            inputs.appearance = makeLocalAppearanceSource(temp.path());
            inputs.readLauncher = makeAppearanceReadLauncher();
            ScopedSession run(intent, *setup, std::move(inputs));
            auto& host = run.session;
            ASSERT_TRUE(host.start());
            ASSERT_TRUE(dispatchUntil([&host, intent] {
                return intent == ShellIntent::HiddenIdle ? host.startResult().has_value() : host.counts().shellCompletions == 1;
            }));
            ASSERT_NE(host.shell(), nullptr);
            EXPECT_EQ(host.startResult()->state, intent == ShellIntent::HiddenIdle ? ShellState::Failed : ShellState::Pending);
            EXPECT_EQ(host.shell()->outcome().state, ShellState::Failed);
            EXPECT_EQ(host.shell()->outcome().stage, dependencyLost ? ShellStage::Window : ShellStage::Setup);
            EXPECT_EQ(host.shell()->window(), nullptr);
            EXPECT_EQ(probe.shown, 0U);
            EXPECT_EQ(probe.constructed, dependencyLost ? 1U : 0U);
            EXPECT_EQ(probe.destroyed, probe.constructed);
            EXPECT_FALSE(probe.wordAtStyleDestruction.isEmpty());
            host.drainAfterLoop();
            EXPECT_EQ(host.counts().shellCompletions, intent == ShellIntent::Present ? 1U : 0U);
        }
    }
}

} // namespace
} // namespace motedeck::ui::test
