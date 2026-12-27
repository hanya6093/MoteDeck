#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <memory>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFrame>
#include <QGridLayout>
#include <QInputMethodEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMouseEvent>
#include <QProcess>
#include <QPainter>
#include <QPolygonF>
#include <QProxyStyle>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardItemModel>
#include <QStyleOptionSlider>
#include <QStyleOptionComboBox>
#include <QTemporaryDir>
#include <QTextLayout>
#include <QVBoxLayout>
#include <gtest/gtest.h>

#include "app/resources/text.h"
#include "resources/session_test_support.h"
#include "ui/selection_combo_box.h"
#include "ui/theme_controller.h"
#include "ui/widget_arguments.h"

namespace motedeck::ui::test {
namespace {

using namespace motedeck::resources;
using namespace motedeck::resources::test;

class StyleWarnings final
{
public:
    StyleWarnings()
    {
        count_.store(0);
        previous_ = qInstallMessageHandler(&StyleWarnings::handle);
    }

    ~StyleWarnings()
    {
        qInstallMessageHandler(previous_);
        EXPECT_EQ(count_.load(), 0) << "Qt reported stylesheet or resource warnings";
    }

private:
    static void handle(QtMsgType type, const QMessageLogContext& context, const QString& message)
    {
        const bool warning = type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg;
        if (warning && (message.contains(QStringLiteral("style"), Qt::CaseInsensitive)
                || message.contains(QStringLiteral("Unknown property"), Qt::CaseInsensitive)
                || message.contains(QStringLiteral("resource"), Qt::CaseInsensitive)
                || message.contains(QStringLiteral("Could not create pixmap"), Qt::CaseInsensitive))) {
            ++count_;
            return;
        }
        if (previous_) {
            previous_(type, context, message);
        }
    }

    inline static std::atomic<int> count_ = 0;
    inline static QtMessageHandler previous_ = nullptr;
};

class ThemeEnvironment final
{
public:
    ~ThemeEnvironment()
    {
        qApp->setStyleSheet(style_);
        if (QApplication::font() != font_) {
            QApplication::setFont(font_);
        }
    }

private:
    const StyleWarnings warnings_;
    const QString style_ = qApp->styleSheet();
    const QFont font_ = QApplication::font();
};

class StyleTrace final : public ResourceObserver
{
public:
    void report(ResourceNotice notice) noexcept override
    {
        onGuiThread &= QThread::currentThread() == qApp->thread();
        if (count < notices.size()) {
            notices[count] = notice;
        }
        ++count;
    }

    void expectRequest(std::size_t first, ResourceKind theme, ResourceResult outcome = ResourceResult::Ok,
        std::optional<ResourceError> error = std::nullopt) const
    {
        expect(first, ResourceKind::Common, ResourceResult::Begin);
        expect(first + 1, ResourceKind::Common, ResourceResult::Ok);
        expect(first + 2, theme, ResourceResult::Begin);
        expect(first + 3, theme, outcome, error);
    }

    void expect(std::size_t index, ResourceKind kind, ResourceResult result,
        std::optional<ResourceError> error = std::nullopt) const
    {
        ASSERT_LT(index, count);
        ASSERT_LT(index, notices.size());
        EXPECT_EQ(notices[index].kind, kind);
        EXPECT_EQ(notices[index].result, result);
        EXPECT_EQ(notices[index].error, error);
    }

    std::size_t count = 0;
    bool onGuiThread = true;

private:
    std::array<ResourceNotice, 32> notices{};
};

class ControlledSource final : public StyleSource
{
public:
    StyleRead read(StyleId id) override
    {
        if (id == fail) {
            return {{}, ResourceError::Missing};
        }
        if (id == damage) {
            auto read = embedded_->read(id);
            read.bytes.append('}');
            return read;
        }
        return embedded_->read(id);
    }

    std::optional<StyleId> fail;
    std::optional<StyleId> damage;

private:
    std::unique_ptr<StyleSource> embedded_ = makeStyleSource();
};

void drainEvents()
{
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
}

void setActiveWindowColor(QColor color)
{
    QPalette palette = qApp->palette();
    palette.setColor(QPalette::Active, QPalette::Window, color);
    ASSERT_TRUE(QMetaObject::invokeMethod(qApp, "paletteChanged", Qt::DirectConnection, Q_ARG(QPalette, palette)));
    drainEvents();
}

void expectTheme(ThemeResult result, int requested, Theme effective, ThemeOutcome outcome,
    std::optional<StyleId> failure = std::nullopt, std::optional<ResourceError> error = std::nullopt)
{
    EXPECT_EQ(result.requestedMode, requested);
    EXPECT_EQ(result.effective, effective);
    EXPECT_EQ(result.outcome, outcome);
    EXPECT_EQ(result.failedStyle, failure);
    EXPECT_EQ(result.error, error);
}

void expectPlaceholder(const QLineEdit& edit, QColor expected)
{
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        EXPECT_EQ(edit.palette().color(group, QPalette::PlaceholderText), expected);
    }
}

QColor pixel(QWidget& widget, QPoint point)
{
    auto* top = widget.window();
    point = widget.mapTo(top, point);
    if (top->devicePixelRatioF() == 1.0) {
        // Include the surrounding stroke so clipped antialiasing cannot skew the sample.
        constexpr int margin = 16;
        return top->grab(QRect(point - QPoint(margin, margin), QSize(33, 33))).toImage().pixelColor(margin, margin);
    }
    const QPixmap shot = top->grab();
    const QImage image = shot.toImage();
    return image.pixelColor(qRound(point.x() * shot.devicePixelRatio()), qRound(point.y() * shot.devicePixelRatio()));
}

void expectPixel(QWidget& widget, QPoint point, QColor expected)
{
    const QColor actual = pixel(widget, point);
    EXPECT_NEAR(actual.red(), expected.red(), 1) << point.x() << ',' << point.y();
    EXPECT_NEAR(actual.green(), expected.green(), 1) << point.x() << ',' << point.y();
    EXPECT_NEAR(actual.blue(), expected.blue(), 1) << point.x() << ',' << point.y();
}

void expectArrow(SelectionComboBox& combo, QColor panel, QColor ink)
{
    QStyleOptionComboBox option;
    option.initFrom(&combo);
    option.subControls = QStyle::SC_All;
    const auto text = combo.style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, &combo);
    EXPECT_EQ(text.x(), 10);
    EXPECT_EQ(combo.width() - text.right() - 1, 34);
    const QPoint origin(combo.width() - 26, (combo.height() - 16) / 2);
    const QPixmap shot = combo.grab();
    const QImage image = shot.toImage();
    const qreal dpr = shot.devicePixelRatio();
    const QPoint topLeft(qRound(origin.x() * dpr), qRound(origin.y() * dpr));
    const QSize region(qRound(16 * dpr), qRound(16 * dpr));
    QImage reference(region, QImage::Format_RGB32);
    reference.fill(panel);
    {
        QPainter painter(&reference);
        painter.scale(dpr, dpr);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(ink, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPolygonF expected(QVector<QPointF>{QPointF(4.8, 6.4), QPointF(8, 9.6), QPointF(11.2, 6.4)});
        painter.drawPolyline(expected);
    }
    int actualCoverage = 0;
    int referenceCoverage = 0;
    for (int y = 0; y < reference.height(); ++y) {
        for (int x = 0; x < reference.width(); ++x) {
            const QColor expected = reference.pixelColor(x, y);
            const QColor actual = image.pixelColor(topLeft + QPoint(x, y));
            actualCoverage += qAbs(panel.red() - actual.red());
            referenceCoverage += qAbs(panel.red() - expected.red());
            if (expected == panel) {
                EXPECT_NEAR(actual.red(), expected.red(), 1) << x << ',' << y;
            } else {
                // Both renderings can round the subpixel stroke differently.
                EXPECT_GE(actual.red(), qMin(ink.red(), panel.red()) - 1) << x << ',' << y;
                EXPECT_LE(actual.red(), qMax(ink.red(), panel.red()) + 1) << x << ',' << y;
            }
        }
    }
    EXPECT_NEAR(actualCoverage, referenceCoverage, qMax(1, referenceCoverage / 20));
    for (QPoint point : {QPoint(5, 6), QPoint(7, 8), QPoint(8, 9), QPoint(10, 7), QPoint(11, 6)}) {
        EXPECT_NE(image.pixelColor(topLeft + QPoint(qRound(point.x() * dpr), qRound(point.y() * dpr))), panel);
    }
    expectPixel(combo, origin + QPoint(8, 6), panel);
}

QColor textColor(QWidget& widget, QPalette::ColorRole role)
{
    return widget.palette().color(widget.isEnabled() ? QPalette::Active : QPalette::Disabled, role);
}

void mouse(QWidget& widget, QEvent::Type type, QPoint point, Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, point, button, buttons, Qt::NoModifier);
    QApplication::sendEvent(&widget, &event);
    drainEvents();
}

void click(QWidget& widget, QPoint point)
{
    mouse(widget, QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton);
    mouse(widget, QEvent::MouseButtonRelease, point, Qt::LeftButton, Qt::NoButton);
}

void hover(QWidget& widget, QPoint point)
{
    const bool entering = widget.rect().contains(point);
    QEvent enterOrLeave(entering ? QEvent::Enter : QEvent::Leave);
    QApplication::sendEvent(&widget, &enterOrLeave);
    QHoverEvent event(entering ? QEvent::HoverEnter : QEvent::HoverLeave, point, QPoint(-1, -1));
    QApplication::sendEvent(&widget, &event);
    mouse(widget, QEvent::MouseMove, point, Qt::NoButton, Qt::NoButton);
}

void key(QWidget& widget, int value, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString& text = {})
{
    QKeyEvent press(QEvent::KeyPress, value, modifiers, text);
    QApplication::sendEvent(&widget, &press);
    QKeyEvent release(QEvent::KeyRelease, value, modifiers, text);
    QApplication::sendEvent(&widget, &release);
    drainEvents();
}

void expectWordFits(const QWidget& widget, const QString& text, int horizontalSpace, int verticalSpace)
{
    const QFontMetrics metrics(widget.font());
    EXPECT_LE(metrics.horizontalAdvance(text), horizontalSpace);
    EXPECT_LE(metrics.boundingRect(text).height(), verticalSpace);
}

class ClickCounter final : public QObject
{
public:
    void increment() { ++count; }
    int count = 0;
};

class Controls final : public QWidget
{
public:
    Controls()
    {
        setAttribute(Qt::WA_QuitOnClose, false);
        setProperty("mdRole", "window");
        title.setText(text::appearance());
        title.setProperty("mdRole", "title");
        primary.setText(text::selectDevice());
        primary.setProperty("mdRole", "primary");
        outlined.setText(text::selectDevice());
        outlined.setProperty("mdRole", "outlined");
        outlinePanel.setProperty("mdRole", "panel");
        defaultButton.setText(text::buttons());
        flat.setText(text::buttons());
        flat.setProperty("mdRole", "flat");
        inverse.setText(text::selectDevice());
        inverse.setProperty("mdRole", "inverse");
        navigation.setText(text::device());
        navigation.setProperty("mdRole", "nav");
        navigation.setProperty("mdCurrent", true);
        voice.setText(text::voice());
        voice.setProperty("mdRole", "nav");
        voice.setProperty("mdCurrent", true);
        voice.setEnabled(false);
        voice.setShortcut(QKeySequence(QStringLiteral("Alt+V")));
        chip.setText(text::followSystem());
        chip.setProperty("mdRole", "chip");
        chip.setProperty("mdCurrent", true);
        field.setPlaceholderText(text::selectDevice());
        combo.addItems({text::followSystem(), text::light(), text::dark()});
        check.setText(text::interfaceTheme());
        list.addItems({text::followSystem(), text::light(), text::dark()});
        list.item(1)->setFlags(list.item(1)->flags() & ~Qt::ItemIsEnabled);
        horizontal.setRange(0, 100);
        vertical.setRange(0, 100);
        horizontal.setValue(30);
        vertical.setValue(30);

        auto* layout = new QGridLayout(this);
        layout->addWidget(&title, 0, 0, 1, 4);
        layout->addWidget(&primary, 1, 0);
        auto* panelLayout = new QVBoxLayout(&outlinePanel);
        panelLayout->setContentsMargins(0, 0, 0, 0);
        panelLayout->addWidget(&outlined);
        layout->addWidget(&outlinePanel, 1, 1);
        layout->addWidget(&flat, 1, 2);
        layout->addWidget(&inverse, 1, 3);
        layout->addWidget(&defaultButton, 1, 4);
        layout->addWidget(&navigation, 2, 0);
        layout->addWidget(&voice, 2, 1);
        layout->addWidget(&chip, 2, 2);
        layout->addWidget(&field, 3, 0, 1, 2);
        layout->addWidget(&combo, 3, 2, 1, 2);
        layout->addWidget(&check, 4, 0, 1, 3);
        layout->addWidget(&list, 5, 0, 1, 4);
        layout->addWidget(&vertical, 5, 4);
        layout->addWidget(&horizontal, 6, 0, 1, 4);
        setTabOrder(&navigation, &voice);
        setTabOrder(&voice, &field);
        voice.setFocusPolicy(Qt::NoFocus);
        resize(460, 330);
    }

    QLabel title;
    QWidget outlinePanel;
    QPushButton primary, outlined, flat, inverse, defaultButton, navigation, voice, chip;
    QLineEdit field;
    SelectionComboBox combo;
    QCheckBox check;
    QListWidget list;
    QScrollBar horizontal{Qt::Horizontal};
    QScrollBar vertical{Qt::Vertical};
};

void expectControlSizes(Controls& controls)
{
    for (auto* button : {&controls.primary, &controls.outlined, &controls.flat, &controls.inverse, &controls.defaultButton}) {
        EXPECT_EQ(button->height(), 30);
        EXPECT_EQ(button->font().pixelSize(), 13);
    }
    expectWordFits(controls.primary, controls.primary.text(), controls.primary.width() - 28, 28);
    expectWordFits(controls.outlined, controls.outlined.text(), controls.outlined.width() - 24, 28);
    expectWordFits(controls.flat, controls.flat.text(), controls.flat.width() - 16, 28);
    expectWordFits(controls.inverse, controls.inverse.text(), controls.inverse.width() - 24, 28);
    for (auto* button : {&controls.navigation, &controls.voice}) {
        EXPECT_EQ(button->size(), QSize(72, 56));
        EXPECT_EQ(button->font().pixelSize(), 11);
        expectWordFits(*button, button->text(), button->width() - 2, button->height() - 2);
    }
    EXPECT_EQ(controls.chip.height(), 26);
    EXPECT_EQ(controls.chip.font().pixelSize(), 12);
    expectWordFits(controls.chip, controls.chip.text(), controls.chip.width() - 24, 24);
    EXPECT_EQ(controls.title.font().pixelSize(), 15);
    EXPECT_EQ(controls.field.height(), 30);
    EXPECT_EQ(controls.field.font().pixelSize(), 12);
    expectWordFits(controls.field, controls.field.placeholderText(), controls.field.width() - 14, 28);
    EXPECT_EQ(controls.combo.height(), 30);
    EXPECT_EQ(controls.combo.font().pixelSize(), 13);
    expectWordFits(controls.combo, controls.combo.currentText(), controls.combo.width() - 44, 28);
    EXPECT_EQ(controls.check.height(), 30);
    EXPECT_EQ(controls.list.visualItemRect(controls.list.item(0)).height(), 28);
    EXPECT_EQ(controls.horizontal.height(), controls.horizontal.style()->pixelMetric(QStyle::PM_ScrollBarExtent));
    EXPECT_EQ(controls.vertical.width(), controls.vertical.style()->pixelMetric(QStyle::PM_ScrollBarExtent));
}

void expectScrollHandleStates(QScrollBar& scroll, bool dark, QColor track, QStringList& record)
{
    QStyleOptionSlider option;
    option.initFrom(&scroll);
    option.orientation = scroll.orientation();
    option.minimum = scroll.minimum();
    option.maximum = scroll.maximum();
    option.sliderPosition = scroll.sliderPosition();
    option.sliderValue = scroll.value();
    option.pageStep = scroll.pageStep();
    option.subControls = QStyle::SC_All;
    const QRect slider = scroll.style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, &scroll);
    const QRect groove = scroll.style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarGroove, &scroll);
    ASSERT_TRUE(scroll.rect().contains(slider.center()));
    ASSERT_TRUE(scroll.rect().contains(groove.bottomRight()));
    const auto away = groove.bottomRight() - QPoint(2, 2);
    ASSERT_FALSE(slider.contains(away));
    expectPixel(scroll, away, track);
    const QPoint handle = slider.center();
    QStringList colors{pixel(scroll, away).name(), pixel(scroll, handle).name()};
    expectPixel(scroll, handle, QColor(dark ? "#404040" : "#d4d4d4"));
    hover(scroll, handle);
    expectPixel(scroll, handle, QColor(dark ? "#949494" : "#6b6b6b"));
    colors << pixel(scroll, handle).name();
    mouse(scroll, QEvent::MouseButtonPress, handle, Qt::LeftButton, Qt::LeftButton);
    expectPixel(scroll, handle, QColor(dark ? "#b3b3b3" : "#525252"));
    colors << pixel(scroll, handle).name();
    mouse(scroll, QEvent::MouseButtonRelease, handle, Qt::LeftButton, Qt::NoButton);
    hover(scroll, QPoint(-1, -1));
    scroll.setEnabled(false);
    expectPixel(scroll, handle, QColor(dark ? "#313131" : "#e6e6e6"));
    colors << pixel(scroll, handle).name();
    scroll.setEnabled(true);
    record << QStringLiteral("scroll_%1 track %2,%3 handle %4,%5 %6")
        .arg(scroll.orientation() == Qt::Horizontal ? QStringLiteral("horizontal") : QStringLiteral("vertical"))
        .arg(away.x()).arg(away.y()).arg(handle.x()).arg(handle.y()).arg(colors.join(QLatin1Char(',')));
}

TEST(Theme, WidgetArguments)
{
    QTemporaryDir fixture;
    ASSERT_TRUE(fixture.isValid());
    const auto decoy = fixture.filePath(QStringLiteral("external style.qss"));
    QFile file(decoy);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    const QByteArray contents("QWidget { background: #ff00ff; }");
    ASSERT_EQ(file.write(contents), contents.size());
    file.close();

    QProcess child;
    child.setWorkingDirectory(fixture.path());
    child.start(QCoreApplication::applicationFilePath(),
        {QStringLiteral("--theme-arguments-child"), QStringLiteral("-stylesheet"), decoy,
            QStringLiteral("plain argument"), QStringLiteral("--stylesheet"), decoy,
            QStringLiteral("-stylesheet=") + decoy, QStringLiteral("--stylesheet=") + decoy,
            QStringLiteral("-Stylesheet"), QStringLiteral("--stylesheet-other"),
            QStringLiteral("--stylesheet"), decoy, QStringLiteral("-stylesheet")});
    ASSERT_TRUE(child.waitForStarted(5000));
    ASSERT_TRUE(child.waitForFinished(10000));
    EXPECT_EQ(child.exitStatus(), QProcess::NormalExit);
    EXPECT_EQ(child.exitCode(), EXIT_SUCCESS);
}

TEST(Theme, ResourcesLinked)
{
    ScopedEnvironment directory;
    ASSERT_TRUE(directory.use(QLocale::English, QLocale::UnitedStates));
    ThemeEnvironment environment;
    ASSERT_TRUE(qApp->styleSheet().isEmpty());

    auto source = makeStyleSource();
    const auto common = source->read(StyleId::Common);
    const auto light = source->read(StyleId::Light);
    const auto dark = source->read(StyleId::Dark);
    ASSERT_FALSE(common.error);
    ASSERT_FALSE(light.error);
    ASSERT_FALSE(dark.error);
    ASSERT_FALSE(common.bytes.isEmpty());
    ASSERT_FALSE(light.bytes.isEmpty());
    ASSERT_FALSE(dark.bytes.isEmpty());
    for (const auto* path : {":/styles/common.qss", ":/styles/light.qss", ":/styles/dark.qss"}) {
        QFile file(QString::fromLatin1(path));
        ASSERT_TRUE(file.open(QIODevice::ReadOnly));
        EXPECT_FALSE(file.readAll().isEmpty());
    }

    ThemeController controller(*qApp, std::move(source));
    expectTheme(controller.current(), 0, Theme::QtDefault, ThemeOutcome::Unchanged);
    expectTheme(controller.applyMode(1), 1, Theme::Light, ThemeOutcome::Applied);
    EXPECT_EQ(qApp->styleSheet(), QString::fromUtf8(common.bytes) + QLatin1Char('\n') + QString::fromUtf8(light.bytes));
    QDialog dialog;
    QLineEdit after(&dialog);
    dialog.resize(240, 160);
    dialog.show();
    drainEvents();
    EXPECT_TRUE(dialog.styleSheet().isEmpty());
    EXPECT_TRUE(after.styleSheet().isEmpty());
    expectPixel(dialog, QPoint(dialog.width() - 8, dialog.height() - 8), QColor("#f5f5f5"));
    expectPlaceholder(after, QColor("#6b6b6b"));
}

TEST(Theme, SystemAndOverrides)
{
    ThemeEnvironment environment;
    EXPECT_TRUE(isDarkWindow(0.499, 0.499, 0.499));
    EXPECT_FALSE(isDarkWindow(0.5, 0.5, 0.5));
    EXPECT_FALSE(isDarkWindow(0.501, 0.501, 0.501));
    EXPECT_TRUE(isDarkWindow(1.0, 0.0, 1.0));
    EXPECT_FALSE(isDarkWindow(0.0, 1.0, 0.0));

    const bool paletteWasSet = QCoreApplication::testAttribute(Qt::AA_SetPalette);
    ASSERT_FALSE(paletteWasSet);
    StyleTrace trace;
    ThemeController controller(*qApp, makeStyleSource(), &trace);
    QLineEdit existing;
    setActiveWindowColor(Qt::white);
    EXPECT_TRUE(qApp->styleSheet().isEmpty());
    expectTheme(controller.applyMode(std::nullopt), 0, Theme::Light, ThemeOutcome::Applied);
    expectPlaceholder(existing, QColor("#6b6b6b"));
    setActiveWindowColor(Qt::black);
    expectTheme(controller.current(), 0, Theme::Dark, ThemeOutcome::Applied);
    expectPlaceholder(existing, QColor("#949494"));
    expectTheme(controller.applyMode(2), 2, Theme::Dark, ThemeOutcome::Unchanged);
    setActiveWindowColor(Qt::white);
    expectTheme(controller.current(), 2, Theme::Dark, ThemeOutcome::Unchanged);
    expectTheme(controller.applyMode(0), 0, Theme::Light, ThemeOutcome::Applied);
    expectTheme(controller.applyMode(1), 1, Theme::Light, ThemeOutcome::Unchanged);
    setActiveWindowColor(Qt::black);
    expectTheme(controller.current(), 1, Theme::Light, ThemeOutcome::Unchanged);
    expectTheme(controller.applyMode(31), 0, Theme::Dark, ThemeOutcome::Applied);
    expectTheme(controller.applyMode(31), 0, Theme::Dark, ThemeOutcome::Unchanged);

    QDialog dialog;
    QLineEdit late(&dialog);
    dialog.show();
    drainEvents();
    expectPlaceholder(late, QColor("#949494"));
    late.setText(QStringLiteral("Sample"));
    late.setSelection(1, 2);
    late.setFocus(Qt::TabFocusReason);

    setActiveWindowColor(Qt::white);
    expectTheme(controller.current(), 0, Theme::Light, ThemeOutcome::Applied);
    expectPlaceholder(existing, QColor("#6b6b6b"));
    expectPlaceholder(late, QColor("#6b6b6b"));
    EXPECT_EQ(late.text(), QStringLiteral("Sample"));
    EXPECT_EQ(late.selectedText(), QStringLiteral("am"));
    EXPECT_TRUE(late.hasFocus());
    EXPECT_EQ(late.palette().color(QPalette::Text), QColor("#141414"));
    EXPECT_EQ(late.palette().color(QPalette::Base), QColor("#f0f0f0"));
    EXPECT_EQ(late.palette().color(QPalette::Highlight), QColor("#141414"));
    EXPECT_EQ(QCoreApplication::testAttribute(Qt::AA_SetPalette), paletteWasSet);

    ASSERT_EQ(trace.count, 20u);
    EXPECT_TRUE(trace.onGuiThread);
    trace.expectRequest(0, ResourceKind::Light);
    trace.expectRequest(4, ResourceKind::Dark);
    trace.expectRequest(8, ResourceKind::Light);
    trace.expectRequest(12, ResourceKind::Dark);
    trace.expectRequest(16, ResourceKind::Light);
}

TEST(Theme, KeepsCompleteStyleAndRetries)
{
    ThemeEnvironment environment;
    const QFont defaultFont = qApp->font();
    const QPalette defaultPalette = qApp->palette();
    StyleTrace trace;
    auto source = std::make_unique<ControlledSource>();
    auto& fixture = *source;
    fixture.fail = StyleId::Common;
    ThemeController controller(*qApp, std::move(source), &trace);

    expectTheme(controller.applyMode(1), 1, Theme::QtDefault, ThemeOutcome::KeptDefault,
        StyleId::Common, ResourceError::Missing);
    EXPECT_TRUE(qApp->styleSheet().isEmpty());
    EXPECT_EQ(qApp->font(), defaultFont);
    EXPECT_EQ(qApp->palette(), defaultPalette);
    ASSERT_EQ(trace.count, 2u);
    trace.expect(0, ResourceKind::Common, ResourceResult::Begin);
    trace.expect(1, ResourceKind::Common, ResourceResult::Degraded, ResourceError::Missing);

    fixture.fail.reset();
    expectTheme(controller.applyMode(1), 1, Theme::Light, ThemeOutcome::Applied);
    trace.expectRequest(2, ResourceKind::Light, ResourceResult::Recovered);
    const QString lightStyle = qApp->styleSheet();
    const QFont loadedFont = qApp->font();

    fixture.damage = StyleId::Dark;
    expectTheme(controller.applyMode(2), 2, Theme::Light, ThemeOutcome::KeptPrevious,
        StyleId::Dark, ResourceError::Format);
    trace.expectRequest(6, ResourceKind::Dark, ResourceResult::Degraded, ResourceError::Format);
    EXPECT_EQ(qApp->styleSheet(), lightStyle);
    EXPECT_EQ(qApp->font(), loadedFont);

    fixture.damage.reset();
    expectTheme(controller.applyMode(2), 2, Theme::Dark, ThemeOutcome::Applied);
    trace.expectRequest(10, ResourceKind::Dark, ResourceResult::Recovered);
    EXPECT_NE(qApp->styleSheet(), lightStyle);
    EXPECT_EQ(qApp->font(), loadedFont);
    expectTheme(controller.applyMode(2), 2, Theme::Dark, ThemeOutcome::Unchanged);
    EXPECT_EQ(trace.count, 14u);
    EXPECT_TRUE(trace.onGuiThread);
}

class ComboSignals final : public QObject
{
public:
    explicit ComboSignals(SelectionComboBox& combo)
    {
        connect(&combo, qOverload<int>(&QComboBox::activated), this, &ComboSignals::activated);
        connect(&combo, qOverload<int>(&QComboBox::currentIndexChanged), this, &ComboSignals::changed);
    }
    void activated(int) { ++activations; }
    void changed(int) { ++changes; }
    int activations = 0;
    int changes = 0;
};

void openCombo(SelectionComboBox& combo)
{
    click(combo, QPoint(combo.width() - 8, combo.height() / 2));
    ASSERT_TRUE(combo.view()->isVisible());
}

void expectPopupGeometry(SelectionComboBox& combo, QRect relative, int visibleRows)
{
    const auto* view = combo.view();
    auto* panel = view->window();
    const QRect actual(combo.window()->mapFromGlobal(panel->mapToGlobal(QPoint())), panel->size());
    EXPECT_EQ(actual, relative);
    EXPECT_EQ(view->viewport()->height(), visibleRows * 28);
    const QPoint viewport = view->viewport()->mapTo(panel, QPoint());
    EXPECT_EQ(viewport, QPoint(1, 5));
    EXPECT_EQ(view->horizontalScrollBar()->maximum(), 0);
    QStyleOptionComboBox option;
    option.initFrom(&combo);
    EXPECT_FALSE(combo.style()->styleHint(QStyle::SH_ComboBox_Popup, &option, &combo));
}

void expectOptionText(SelectionComboBox& combo, int row, QColor background, QColor ink, bool committed)
{
    auto* view = combo.view();
    const auto index = combo.model()->index(row, combo.modelColumn(), combo.rootModelIndex());
    const auto option = view->visualRect(index);
    ASSERT_EQ(option.height(), 28);
    ASSERT_TRUE(view->viewport()->rect().contains(option.topLeft()));
    const QRect crop(option.topLeft(), QSize(150, 28));
    const auto image = view->viewport()->grab(crop).toImage();
    QImage reference(image.size(), QImage::Format_RGB32);
    reference.setDevicePixelRatio(image.devicePixelRatio());
    reference.fill(background);
    {
        QPainter painter(&reference);
        QFont font = view->font();
        font.setPixelSize(12);
        font.setWeight(committed ? QFont::DemiBold : QFont::Normal);
        painter.setFont(font);
        painter.setPen(ink);
        painter.drawText(QRect(7, 0, 136, 28), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
            index.data().toString());
    }
    for (int y = 2; y < image.height() - 2; ++y) {
        for (int x = 2; x < image.width() - 2; ++x) {
            EXPECT_EQ(image.pixelColor(x, y), reference.pixelColor(x, y)) << x << ',' << y;
        }
    }
}

TEST(Theme, ComboPopup)
{
    ThemeEnvironment environment;
    auto source = std::make_unique<ControlledSource>();
    auto& fixture = *source;
    fixture.fail = StyleId::Common;
    ThemeController controller(*qApp, std::move(source));

    QWidget host;
    host.resize(450, 430);
    SelectionComboBox combo(&host);
    combo.setGeometry(25, 150, 200, 30);
    combo.addItems({QStringLiteral("Normal"), QStringLiteral("Name & value"), QStringLiteral("Choice")});
    combo.setCurrentIndex(1);
    host.show();
    host.activateWindow();
    combo.setFocus();
    drainEvents();

    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::KeptDefault);
    const auto* nativeView = combo.view();
    const auto* nativeDelegate = combo.itemDelegate();
    openCombo(combo);
    EXPECT_EQ(combo.view(), nativeView);
    EXPECT_EQ(combo.itemDelegate(), nativeDelegate);
    EXPECT_FALSE(combo.chevronColor().isValid());
    key(*combo.view(), Qt::Key_Escape);
    EXPECT_FALSE(combo.view()->isVisible());

    fixture.fail.reset();
    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::Applied);
    drainEvents();
    EXPECT_EQ(combo.currentIndex(), 1);
    EXPECT_EQ(combo.font().weight(), QFont::Normal);
    expectArrow(combo, QColor("#ffffff"), QColor("#6b6b6b"));
    ComboSignals counts(combo);
    openCombo(combo);
    expectPopupGeometry(combo, QRect(25, 124, 200, 94), 3);
    auto& view = *combo.view();
    EXPECT_EQ(view.currentIndex().row(), 1);
    EXPECT_EQ(view.sizeHintForRow(1), 28);
    expectOptionText(combo, 1, QColor("#f0f0f0"), QColor("#141414"), true);
    expectArrow(combo, QColor("#f0f0f0"), QColor("#6b6b6b"));
    const auto rowAt = [&combo, &view](int row) { return view.visualRect(combo.model()->index(row, 0)); };
    mouse(*view.viewport(), QEvent::MouseMove, rowAt(0).center(), Qt::NoButton, Qt::NoButton);
    EXPECT_EQ(view.currentIndex().row(), 0);
    key(view, Qt::Key_Home);
    EXPECT_EQ(view.currentIndex().row(), 0);
    expectOptionText(combo, 0, QColor("#f0f0f0"), QColor("#141414"), false);
    expectOptionText(combo, 1, QColor("#ffffff"), QColor("#141414"), true);
    key(view, Qt::Key_Down);
    EXPECT_EQ(view.currentIndex().row(), 1);
    key(view, Qt::Key_End);
    EXPECT_EQ(view.currentIndex().row(), 2);
    EXPECT_EQ(combo.currentIndex(), 1);
    EXPECT_EQ(counts.activations, 0);
    EXPECT_EQ(counts.changes, 0);

    key(view, Qt::Key_Escape);
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(combo.currentIndex(), 1);
    openCombo(combo);
    EXPECT_EQ(view.currentIndex().row(), 1);
    key(view, Qt::Key_End);
    key(view, Qt::Key_Return);
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(combo.currentIndex(), 2);
    EXPECT_EQ(counts.activations, 1);
    EXPECT_EQ(counts.changes, 1);

    key(combo, Qt::Key_Space);
    ASSERT_TRUE(view.isVisible());
    expectPopupGeometry(combo, QRect(25, 124, 200, 94), 3);
    auto* model = qobject_cast<QStandardItemModel*>(combo.model());
    ASSERT_NE(model, nullptr);
    model->item(1)->setFlags(model->item(1)->flags() & ~Qt::ItemIsEnabled);
    // A disabled click must emit neither signal, even if the previous current item is valid.
    mouse(*view.viewport(), QEvent::MouseMove, rowAt(1).center(), Qt::NoButton, Qt::NoButton);
    click(*view.viewport(), rowAt(1).center());
    EXPECT_TRUE(view.isVisible());
    expectOptionText(combo, 1, QColor("#ffffff"), QColor("#6b6b6b"), false);
    EXPECT_EQ(combo.currentIndex(), 2);
    EXPECT_EQ(counts.activations, 1);
    EXPECT_EQ(counts.changes, 1);
    mouse(*view.viewport(), QEvent::MouseMove, rowAt(0).center(), Qt::NoButton, Qt::NoButton);
    click(*view.viewport(), rowAt(0).center());
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(combo.currentIndex(), 0);
    EXPECT_EQ(counts.activations, 2);
    EXPECT_EQ(counts.changes, 2);

    openCombo(combo);
    key(view, Qt::Key_End);
    click(*view.window(), QPoint(view.window()->width() + 15, 4));
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(combo.currentIndex(), 0);
    EXPECT_EQ(counts.activations, 2);
    EXPECT_EQ(counts.changes, 2);
    key(combo, Qt::Key_Down);
    EXPECT_EQ(combo.currentIndex(), 2);
    EXPECT_EQ(counts.activations, 3);
    EXPECT_EQ(counts.changes, 3);

    combo.setEnabled(false);
    click(combo, QPoint(combo.width() - 8, 15));
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(counts.activations, 3);
    EXPECT_EQ(counts.changes, 3);
    expectArrow(combo, QColor("#ffffff"), QColor("#6b6b6b"));
    combo.setEnabled(true);
    combo.clear();
    combo.showPopup();
    EXPECT_FALSE(view.isVisible());

    for (int row = 0; row < 12; ++row) {
        combo.addItem(QStringLiteral("Choice %1").arg(row));
    }
    combo.setCurrentIndex(0);
    combo.move(25, 5);
    openCombo(combo);
    expectPopupGeometry(combo, QRect(25, 8, 200, 346), 12);
    EXPECT_EQ(view.verticalScrollBar()->maximum(), 0);
    key(view, Qt::Key_Escape);
    combo.move(25, 395);
    openCombo(combo);
    expectPopupGeometry(combo, QRect(25, 76, 200, 346), 12);
    key(view, Qt::Key_Escape);

    combo.setMaxVisibleItems(4);
    openCombo(combo);
    expectPopupGeometry(combo, QRect(25, 300, 200, 122), 4);
    ASSERT_GT(view.verticalScrollBar()->maximum(), 0);
    key(view, Qt::Key_End);
    EXPECT_TRUE(view.viewport()->rect().contains(rowAt(11).center()));
    EXPECT_FALSE(view.viewport()->rect().intersects(rowAt(0)));
    key(view, Qt::Key_Home);
    EXPECT_TRUE(view.viewport()->rect().contains(rowAt(0).center()));

    QWheelEvent wheel(QPointF(25, 25), view.viewport()->mapToGlobal(QPoint(25, 25)), QPoint(), QPoint(0, -120),
        Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(view.viewport(), &wheel);
    EXPECT_GT(view.verticalScrollBar()->value(), 0);
    auto& bar = *view.verticalScrollBar();
    key(bar, Qt::Key_End);
    EXPECT_EQ(bar.value(), bar.maximum());
    key(bar, Qt::Key_Home);
    EXPECT_EQ(bar.value(), bar.minimum());
    key(view, Qt::Key_Escape);
    EXPECT_FALSE(view.isVisible());

    combo.setMaxVisibleItems(QWIDGETSIZE_MAX);
    for (int row = 12; row < 30; ++row) {
        combo.addItem(QStringLiteral("Choice %1").arg(row));
    }
    combo.setCurrentIndex(29);
    openCombo(combo);
    EXPECT_EQ(view.window()->height(), 414);
    EXPECT_TRUE(view.viewport()->rect().intersects(rowAt(29)));
    EXPECT_GT(bar.maximum(), 0);
    ASSERT_EQ(controller.applyMode(2).outcome, ThemeOutcome::Applied);
    drainEvents();
    EXPECT_EQ(view.window()->height(), 414);
    EXPECT_EQ(combo.currentIndex(), 29);
    key(view, Qt::Key_Escape);
}

class HighlightSignals final : public QObject
{
public:
    explicit HighlightSignals(SelectionComboBox& combo)
    {
        connect(&combo, qOverload<int>(&QComboBox::highlighted), this, &HighlightSignals::saveRow);
        connect(&combo, qOverload<const QString&>(&QComboBox::highlighted), this, &HighlightSignals::saveLabel);
    }

    void saveRow(int row) { rows.push_back(row); }
    void saveLabel(const QString& label) { labels.push_back(label); }

    std::vector<int> rows;
    QStringList labels;
};

TEST(Theme, ComboModelAndHighlights)
{
    ThemeEnvironment environment;
    ThemeController controller(*qApp, makeStyleSource());
    QStandardItemModel model;
    QStandardItemModel replacement;
    auto* branch = new QStandardItem(QStringLiteral("Parent"));
    model.appendRow({branch, new QStandardItem(QStringLiteral("Other branch column"))});
    model.appendRow({new QStandardItem(QStringLiteral("Unexpected root")),
        new QStandardItem(QStringLiteral("Unexpected root label"))});
    const QStringList labels{QStringLiteral("Zero"), QStringLiteral("No selection"), QStringLiteral("Disabled"),
        QStringLiteral("Three"), QStringLiteral("Four")};
    for (const auto& label : labels) {
        branch->appendRow({new QStandardItem(QStringLiteral("Wrong column")), new QStandardItem(label)});
    }
    auto* nonSelectable = branch->child(1, 1);
    nonSelectable->setFlags(nonSelectable->flags() & ~Qt::ItemIsSelectable);
    EXPECT_TRUE(nonSelectable->isEnabled());
    branch->child(2, 1)->setEnabled(false);

    QWidget host;
    host.resize(450, 350);
    SelectionComboBox combo(&host);
    combo.setGeometry(25, 150, 200, 30);
    combo.setModel(&model);
    combo.setRootModelIndex(branch->index());
    combo.setModelColumn(1);
    combo.setCurrentIndex(0);
    auto* originalSelection = combo.view()->selectionModel();
    host.show();
    host.activateWindow();
    drainEvents();

    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::Applied);
    ComboSignals counts(combo);
    HighlightSignals browse(combo);
    openCombo(combo);
    auto* options = qobject_cast<QListView*>(combo.view());
    ASSERT_NE(options, nullptr);
    EXPECT_EQ(options->selectionModel(), originalSelection);
    EXPECT_EQ(options->model(), &model);
    EXPECT_EQ(options->rootIndex(), branch->index());
    EXPECT_EQ(options->modelColumn(), 1);
    EXPECT_EQ(options->currentIndex(), branch->child(0, 1)->index());
    EXPECT_EQ(browse.rows, std::vector<int>{0});
    EXPECT_EQ(browse.labels, QStringList{labels.at(0)});
    expectOptionText(combo, 0, QColor("#f0f0f0"), QColor("#141414"), true);
    expectOptionText(combo, 1, QColor("#ffffff"), QColor("#6b6b6b"), false);

    const auto bounds = options->visualRect(nonSelectable->index());
    ASSERT_TRUE(bounds.isValid());
    ASSERT_FALSE(options->visualRect(model.index(1, 1)).isValid());
    auto* surface = options->viewport();
    mouse(*surface, QEvent::MouseMove, bounds.center(), Qt::NoButton, Qt::NoButton);
    click(*surface, bounds.center());
    EXPECT_TRUE(options->isVisible());
    EXPECT_EQ(options->currentIndex(), branch->child(0, 1)->index());
    EXPECT_EQ(browse.rows.size(), 1u);
    EXPECT_EQ(counts.activations, 0);
    EXPECT_EQ(counts.changes, 0);

    const auto selectable = options->visualRect(branch->child(3, 1)->index()).center();
    mouse(*surface, QEvent::MouseMove, selectable, Qt::NoButton, Qt::NoButton);
    EXPECT_EQ(options->currentIndex(), branch->child(3, 1)->index());
    ASSERT_EQ(browse.rows.size(), 2u);
    ASSERT_EQ(browse.labels.size(), 2);
    EXPECT_EQ(browse.rows.back(), 3);
    EXPECT_EQ(browse.labels.back(), labels.at(3));
    key(*options, Qt::Key_Home);
    key(*options, Qt::Key_Down);
    EXPECT_EQ(options->currentIndex(), branch->child(3, 1)->index());
    key(*options, Qt::Key_End);
    EXPECT_EQ(options->currentIndex(), branch->child(4, 1)->index());
    branch->child(4, 1)->setSelectable(false);
    key(*options, Qt::Key_Return);
    EXPECT_TRUE(options->isVisible());
    EXPECT_EQ(combo.currentIndex(), 0);
    EXPECT_EQ(counts.activations, 0);
    EXPECT_EQ(counts.changes, 0);
    ASSERT_EQ(controller.applyMode(2).outcome, ThemeOutcome::Applied);
    drainEvents();
    EXPECT_TRUE(options->isVisible());
    EXPECT_EQ(options->rootIndex(), branch->index());
    EXPECT_EQ(options->modelColumn(), 1);
    EXPECT_EQ(combo.currentIndex(), 0);
    key(*options, Qt::Key_Up);
    EXPECT_EQ(options->currentIndex(), branch->child(3, 1)->index());
    key(*options, Qt::Key_Return);
    EXPECT_FALSE(options->isVisible());
    EXPECT_EQ(combo.currentIndex(), 3);
    EXPECT_EQ(combo.currentText(), labels.at(3));
    EXPECT_EQ(counts.activations, 1);
    EXPECT_EQ(counts.changes, 1);
    const std::vector<int> expectedRows{0, 3, 0, 3, 4, 3};
    const QStringList expectedLabels{labels.at(0), labels.at(3), labels.at(0), labels.at(3), labels.at(4), labels.at(3)};
    EXPECT_EQ(browse.rows, expectedRows);
    EXPECT_EQ(browse.labels, expectedLabels);

    // Qt reconnects highlighted normally when the business model is changed later.
    replacement.appendRow({new QStandardItem(QStringLiteral("A")), new QStandardItem(QStringLiteral("First"))});
    replacement.appendRow({new QStandardItem(QStringLiteral("B")), new QStandardItem(QStringLiteral("Second"))});
    combo.setModel(&replacement);
    openCombo(combo);
    const auto previousRows = browse.rows.size();
    const auto previousLabels = browse.labels.size();
    key(*options, Qt::Key_Down);
    ASSERT_EQ(browse.rows.size(), previousRows + 1);
    ASSERT_EQ(browse.labels.size(), previousLabels + 1);
    EXPECT_EQ(browse.rows.back(), 1);
    EXPECT_EQ(browse.labels.back(), QStringLiteral("Second"));
    key(*options, Qt::Key_Escape);
    EXPECT_EQ(combo.currentIndex(), 0);
}

class ComboLabelSignals final : public QObject
{
public:
    explicit ComboLabelSignals(SelectionComboBox& combo)
    {
        connect(&combo, qOverload<const QString&>(&QComboBox::activated), this, &ComboLabelSignals::saveActivation);
        connect(&combo, &QComboBox::currentTextChanged, this, &ComboLabelSignals::saveChange);
    }

    void saveActivation(const QString& label) { activated.append(label); }
    void saveChange(const QString& label) { changed.append(label); }

    QStringList activated, changed;
};

class ComboWheelPolicy final : public QProxyStyle
{
public:
    int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
        QStyleHintReturn* data) const override
    {
        if (hint == SH_ComboBox_AllowWheelScrolling) {
            return enabled;
        }
        return QProxyStyle::styleHint(hint, option, widget, data);
    }

    bool enabled = true;
};

void wheel(SelectionComboBox& combo, QPoint delta)
{
    const auto at = combo.rect().center();
    QWheelEvent event(at, combo.mapToGlobal(at), QPoint(), delta, Qt::NoButton, Qt::NoModifier,
        Qt::NoScrollPhase, false);
    QApplication::sendEvent(&combo, &event);
    drainEvents();
}

void inputMethodCommit(SelectionComboBox& combo, const QString& text)
{
    QInputMethodEvent event;
    event.setCommitString(text);
    QApplication::sendEvent(&combo, &event);
    drainEvents();
}

TEST(Theme, ComboClosedSelection)
{
    ThemeEnvironment environment;
    auto source = std::make_unique<ControlledSource>();
    auto& fixture = *source;
    fixture.fail = StyleId::Common;
    ThemeController controller(*qApp, std::move(source));
    ComboWheelPolicy policy;

    QWidget host;
    host.resize(430, 260);
    SelectionComboBox combo(&host);
    combo.setGeometry(25, 75, 220, 30);
    combo.addItems({QStringLiteral("Zero"), QStringLiteral("Alpha locked"), QStringLiteral("Alpha disabled"),
        QStringLiteral("Alpha available"), QStringLiteral("Zebra locked")});
    auto* items = qobject_cast<QStandardItemModel*>(combo.model());
    ASSERT_NE(items, nullptr);
    items->item(1)->setSelectable(false);
    items->item(2)->setEnabled(false);
    items->item(4)->setSelectable(false);
    host.show();
    host.activateWindow();
    combo.setFocus(Qt::OtherFocusReason);
    drainEvents();

    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::KeptDefault);
    EXPECT_FALSE(combo.chevronColor().isValid());
    key(combo, Qt::Key_Down);
    // Before the shared style is available Qt's native selection policy applies.
    EXPECT_EQ(combo.currentIndex(), 1);
    combo.setCurrentIndex(0);

    fixture.fail.reset();
    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::Applied);
    combo.setStyle(&policy);
    ASSERT_TRUE(combo.chevronColor().isValid());
    ComboSignals calls(combo);
    ComboLabelSignals labels(combo);
    const auto expectSelection = [&combo, &calls, &labels](int row, int times, const QString& text) {
        EXPECT_FALSE(combo.view()->isVisible());
        EXPECT_EQ(combo.currentIndex(), row);
        EXPECT_EQ(combo.currentText(), text);
        EXPECT_EQ(calls.activations, times);
        EXPECT_EQ(calls.changes, times);
        ASSERT_EQ(labels.activated.size(), times);
        ASSERT_EQ(labels.changed.size(), times);
        if (times) {
            EXPECT_EQ(labels.activated.back(), text);
            EXPECT_EQ(labels.changed.back(), text);
        }
    };

    const auto zero = QStringLiteral("Zero");
    const auto alpha = QStringLiteral("Alpha available");
    key(combo, Qt::Key_Down, Qt::AltModifier);
    ASSERT_TRUE(combo.view()->isVisible());
    key(*combo.view(), Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
    EXPECT_EQ(combo.view()->currentIndex().row(), 3);
    EXPECT_EQ(combo.currentIndex(), 0);
    key(*combo.view(), Qt::Key_Escape);
    combo.view()->keyboardSearch(QString());
    expectSelection(0, 0, zero);
    key(combo, Qt::Key_Down);
    expectSelection(3, 1, alpha);
    key(combo, Qt::Key_Up);
    expectSelection(0, 2, zero);
    key(combo, Qt::Key_End);
    expectSelection(3, 3, alpha);
    key(combo, Qt::Key_Home);
    expectSelection(0, 4, zero);
    key(combo, Qt::Key_PageDown);
    expectSelection(3, 5, alpha);
    key(combo, Qt::Key_PageUp);
    expectSelection(0, 6, zero);

    ASSERT_TRUE(combo.style()->styleHint(QStyle::SH_ComboBox_AllowWheelScrolling, nullptr, &combo));
    wheel(combo, QPoint(0, -120));
    expectSelection(3, 7, alpha);
    wheel(combo, QPoint(120, 0));
    expectSelection(0, 8, zero);
    policy.enabled = false;
    ASSERT_FALSE(combo.style()->styleHint(QStyle::SH_ComboBox_AllowWheelScrolling, nullptr, &combo));
    wheel(combo, QPoint(0, -120));
    expectSelection(0, 8, zero);
    policy.enabled = true;

    key(combo, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
    expectSelection(3, 9, alpha);
    key(combo, Qt::Key_L, Qt::NoModifier, QStringLiteral("l"));
    expectSelection(3, 9, alpha);

    SelectionComboBox ime(&host);
    ime.setGeometry(25, 140, 220, 30);
    ime.setStyle(&policy);
    ime.setModel(items);
    ime.setCurrentIndex(0);
    ime.show();
    ime.setFocus(Qt::OtherFocusReason);
    drainEvents();
    ComboSignals imeCalls(ime);
    ComboLabelSignals imeLabels(ime);
    inputMethodCommit(ime, QStringLiteral("alpha"));
    EXPECT_EQ(ime.currentIndex(), 3);
    EXPECT_EQ(imeCalls.activations, 1);
    EXPECT_EQ(imeCalls.changes, 1);
    ASSERT_EQ(imeLabels.activated.size(), 1);
    ASSERT_EQ(imeLabels.changed.size(), 1);
    EXPECT_EQ(imeLabels.activated.front(), alpha);
    EXPECT_EQ(imeLabels.changed.front(), alpha);

    items->item(0)->setSelectable(false);
    items->item(3)->setSelectable(false);
    ime.view()->keyboardSearch(QString());
    ComboSignals empty(ime);
    ComboLabelSignals emptyLabels(ime);
    HighlightSignals browse(ime);
    ASSERT_TRUE(ime.style()->styleHint(QStyle::SH_ComboBox_AllowWheelScrolling, nullptr, &ime));
    key(ime, Qt::Key_Home);
    key(ime, Qt::Key_End);
    key(ime, Qt::Key_Up);
    key(ime, Qt::Key_Down);
    wheel(ime, QPoint(0, -120));
    key(ime, Qt::Key_Z, Qt::NoModifier, QStringLiteral("z"));
    ime.view()->keyboardSearch(QString());
    inputMethodCommit(ime, QStringLiteral("Alpha"));
    EXPECT_EQ(ime.currentIndex(), 3);
    EXPECT_EQ(empty.activations, 0);
    EXPECT_EQ(empty.changes, 0);
    EXPECT_TRUE(emptyLabels.activated.isEmpty());
    EXPECT_TRUE(emptyLabels.changed.isEmpty());
    EXPECT_TRUE(browse.rows.empty());
    EXPECT_TRUE(browse.labels.isEmpty());
}

void expectButtonRing(QPushButton& button, QColor ring, QColor surface);

struct ControlColors
{
    explicit ControlColors(bool dark)
        : dark(dark), background(dark ? "#0f0f0f" : "#f5f5f5"), panel(dark ? "#181818" : "#ffffff"),
          inset(dark ? "#212121" : "#f0f0f0"), ink(dark ? "#f2f2f2" : "#141414"),
          muted(dark ? "#949494" : "#6b6b6b"), selected(dark ? "#242424" : "#f0f0f0"),
          hover(dark ? "#1d1d1d" : "#e8e8e8"), inverseInk(dark ? "#111111" : "#ffffff")
    {
    }

    bool dark;
    QColor background, panel, inset, ink, muted, selected, hover, inverseInk;
};

class RenderRecord
{
public:
    void sample(const QByteArray& state, QWidget& widget, QPoint point, QColor expected)
    {
        const QColor actual = pixel(widget, point);
        SCOPED_TRACE(state.constData());
        EXPECT_NEAR(actual.red(), expected.red(), 1);
        EXPECT_NEAR(actual.green(), expected.green(), 1);
        EXPECT_NEAR(actual.blue(), expected.blue(), 1);
        const QRect area(widget.mapTo(widget.window(), QPoint()), widget.size());
        fields << QStringLiteral("%1=%2 @ %3,%4 [%5,%6,%7,%8]")
            .arg(QString::fromLatin1(state), actual.name()).arg(point.x()).arg(point.y())
            .arg(area.x()).arg(area.y()).arg(area.width()).arg(area.height());
    }

    void add(const QString& field) { fields << field; }
    QStringList fields;
};

void checkButtonStates(Controls& c, const ControlColors& palette, RenderRecord& record)
{
    const QPoint fill(12, 5);
    struct Sample
    {
        QPushButton* button;
        QColor normal;
        QColor hover;
        QColor pressed;
        QFont::Weight weight;
        const char* name;
    };
    const std::array<Sample, 5> samples{{
        {&c.defaultButton, palette.panel, palette.inset, palette.inset, QFont::Medium, "default"},
        {&c.outlined, palette.panel, palette.inset, palette.inset, QFont::Medium, "outlined"},
        {&c.flat, palette.background, palette.hover, palette.hover, QFont::Normal, "flat"},
        {&c.primary, palette.ink, QColor(palette.dark ? "#dcdcdc" : "#2b2b2b"),
            QColor(palette.dark ? "#c9c9c9" : "#000000"), QFont::DemiBold, "primary"},
        {&c.inverse, QColor("#f2f2f2"), QColor("#ffffff"), QColor("#e8e8e8"), QFont::Medium, "inverse"},
    }};
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.name);
        auto& button = *sample.button;
        const QByteArray label(sample.name);
        ClickCounter actions;
        QObject::connect(&button, &QPushButton::clicked, &actions, &ClickCounter::increment);
        c.field.setFocus(Qt::OtherFocusReason);
        hover(button, QPoint(-1, -1));
        record.sample(label + "_normal", button, fill, sample.normal);
        const QImage normal = button.grab().toImage();
        EXPECT_EQ(button.font().weight(), sample.weight);
        button.setFocus(Qt::TabFocusReason);
        drainEvents();
        EXPECT_TRUE(button.hasFocus());
        EXPECT_TRUE(normal == button.grab().toImage());
        expectButtonRing(button, palette.ink, palette.background);
        record.sample(label + "_key", *button.window(), button.mapTo(button.window(), QPoint(button.width() / 2, -3)), palette.ink);

        hover(button, fill);
        record.sample(label + "_hover", button, fill, sample.hover);
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
        QApplication::sendEvent(&button, &press);
        record.sample(label + "_pressed", button, fill, sample.pressed);
        expectButtonRing(button, palette.ink, palette.background);
        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
        QApplication::sendEvent(&button, &release);
        EXPECT_EQ(actions.count, 1);
        hover(button, QPoint(-1, -1));
        button.setEnabled(false);
        drainEvents();
        EXPECT_FALSE(button.hasFocus());
        EXPECT_EQ(button.font().weight(), sample.weight);
        EXPECT_EQ(textColor(button, QPalette::ButtonText), palette.muted);
        expectButtonRing(button, palette.background, palette.background);
        click(button, button.rect().center());
        EXPECT_EQ(actions.count, 1);
        button.setEnabled(true);
        record.add(QStringLiteral("%1=%2/%3 actions %4").arg(QString::fromLatin1(sample.name),
            QFontInfo(button.font()).family()).arg(button.font().weight()).arg(actions.count));
    }

    for (auto* button : {&c.navigation, &c.chip}) {
        const bool nav = button == &c.navigation;
        const QString label = nav ? QStringLiteral("nav") : QStringLiteral("chip");
        ClickCounter actions;
        QObject::connect(button, &QPushButton::clicked, &actions, &ClickCounter::increment);
        c.field.setFocus(Qt::OtherFocusReason);
        button->setProperty("mdCurrent", false);
        const QColor weak = nav ? palette.muted : QColor(palette.dark ? "#b3b3b3" : "#525252");
        EXPECT_EQ(textColor(*button, QPalette::ButtonText), weak);
        record.sample((label + "_inactive").toLatin1(), *button, fill, palette.background);
        hover(*button, fill);
        record.sample((label + "_hover").toLatin1(), *button, fill, palette.hover);
        mouse(*button, QEvent::MouseButtonPress, button->rect().center(), Qt::LeftButton, Qt::LeftButton);
        record.sample((label + "_pressed").toLatin1(), *button, fill, palette.hover);
        mouse(*button, QEvent::MouseButtonRelease, button->rect().center(), Qt::LeftButton, Qt::NoButton);
        EXPECT_EQ(actions.count, 1);
        hover(*button, QPoint(-1, -1));
        button->setProperty("mdCurrent", true);
        EXPECT_EQ(textColor(*button, QPalette::ButtonText), palette.ink);
        record.sample((label + "_current").toLatin1(), *button, fill, nav ? palette.background : palette.panel);
        c.field.setFocus(Qt::OtherFocusReason);
        button->setFocus(Qt::TabFocusReason);
        drainEvents();
        record.sample((label + "_focus").toLatin1(), *button, QPoint(button->width() / 2, 0), palette.ink);
        button->setEnabled(false);
        drainEvents();
        record.sample((label + "_disabled").toLatin1(), *button, fill, palette.background);
        EXPECT_EQ(textColor(*button, QPalette::ButtonText), palette.muted);
        click(*button, button->rect().center());
        EXPECT_EQ(actions.count, 1);
        button->setEnabled(true);
    }

    ClickCounter voiceActions;
    QObject::connect(&c.voice, &QPushButton::clicked, &voiceActions, &ClickCounter::increment);
    c.navigation.setFocus(Qt::TabFocusReason);
    key(c.navigation, Qt::Key_Tab);
    EXPECT_TRUE(c.field.hasFocus());
    key(c.field, Qt::Key_Backtab, Qt::ShiftModifier);
    EXPECT_TRUE(c.navigation.hasFocus());
    hover(c.voice, fill);
    mouse(c.voice, QEvent::MouseButtonPress, c.voice.rect().center(), Qt::LeftButton, Qt::LeftButton);
    record.sample("voice_disabled_pressed", c.voice, fill, palette.background);
    mouse(c.voice, QEvent::MouseButtonRelease, c.voice.rect().center(), Qt::LeftButton, Qt::NoButton);
    key(c.voice, Qt::Key_Space);
    key(c.navigation, Qt::Key_V, Qt::AltModifier);
    EXPECT_EQ(voiceActions.count, 0);
    EXPECT_TRUE(c.voice.isVisible());
    EXPECT_FALSE(c.voice.isEnabled());
    EXPECT_EQ(c.voice.focusPolicy(), Qt::NoFocus);
    EXPECT_EQ(textColor(c.voice, QPalette::ButtonText), palette.muted);
}

int countInk(const QImage& image, QColor background, bool lighter)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const int delta = image.pixelColor(x, y).lightness() - background.lightness();
            count += (lighter ? delta : -delta) > 15;
        }
    }
    return count;
}

void checkLineEdit(Controls& c, const ControlColors& palette, RenderRecord& record)
{
    auto& field = c.field;
    field.clear();
    c.check.setFocus(Qt::OtherFocusReason);
    drainEvents();
    const auto placeholder = field.grab(QRect(8, 7, 78, 16)).toImage();
    const int hintPixels = countInk(placeholder, palette.inset, palette.dark);
    EXPECT_GT(hintPixels, 5);
    expectPlaceholder(field, palette.muted);

    field.setFocus(Qt::TabFocusReason);
    drainEvents();
    record.sample("field_focus", field, QPoint(16, 0), palette.ink);
    key(field, Qt::Key_T, Qt::NoModifier, QStringLiteral("TEST"));
    EXPECT_EQ(field.text(), QStringLiteral("TEST"));
    const auto content = field.grab(QRect(8, 7, 78, 16)).toImage();
    EXPECT_NE(content, placeholder);
    EXPECT_GT(countInk(content, palette.inset, palette.dark), 5);
    key(field, Qt::Key_Home);
    key(field, Qt::Key_End, Qt::ShiftModifier);
    EXPECT_EQ(field.selectedText(), QStringLiteral("TEST"));
    record.sample("field_selection", field, QPoint(15, 9), palette.ink);
    const auto selected = field.grab(QRect(10, 9, 20, 12)).toImage();
    const int selectedPixels = countInk(selected, palette.ink, !palette.dark);
    EXPECT_GT(selectedPixels, 5);
    EXPECT_EQ(field.palette().color(QPalette::HighlightedText), palette.inverseInk);

    field.setEnabled(false);
    key(field, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
    EXPECT_EQ(field.text(), QStringLiteral("TEST"));
    EXPECT_EQ(textColor(field, QPalette::Text), palette.muted);
    record.sample("field_disabled", field, QPoint(field.width() - 14, 6), palette.inset);
    field.setEnabled(true);
    record.add(QStringLiteral("field glyphs %1 %2").arg(hintPixels).arg(selectedPixels));
}

struct InkMeasurement
{
    QColor strongest;
    int peak = 0;
    int peakChannel = 0;
    int highCoverage = 0;
    int beyond = 0;
};

InkMeasurement measureInk(const QImage& image, QColor background, QColor expected)
{
    const int direction = expected.red() > background.red() ? 1 : -1;
    const int contrast = qAbs(expected.red() - background.red());
    InkMeasurement result{background};
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            const int red = direction * (pixel.red() - background.red());
            const int green = direction * (pixel.green() - background.green());
            const int blue = direction * (pixel.blue() - background.blue());
            const int coverage = std::min({red, green, blue});
            const int channel = std::max({red, green, blue});
            result.peakChannel = qMax(result.peakChannel, channel);
            result.highCoverage += coverage >= 3 * contrast / 4;
            result.beyond += channel > contrast + 1;
            if (coverage > result.peak) {
                result.peak = coverage;
                result.strongest = pixel;
            }
        }
    }
    return result;
}

void expectTextInk(const char* state, QWidget& widget, QRect area, const QString& text,
    QColor background, QColor expected, RenderRecord& record)
{
    SCOPED_TRACE(state);
    ASSERT_TRUE(widget.rect().contains(area));
    auto* host = widget.window();
    const QRect mapped(widget.mapTo(host, area.topLeft()), area.size());
    const QImage image = host->grab(mapped).toImage();
    QPixmap witness(image.size());
    witness.setDevicePixelRatio(image.devicePixelRatio());
    witness.fill(background);
    {
        QPainter painter(&witness);
        painter.setFont(widget.font());
        painter.setPen(expected);
        painter.drawText(QRect(QPoint(), area.size()), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, text);
    }

    const auto actual = measureInk(image, background, expected);
    const auto reference = measureInk(witness.toImage(), background, expected);
    ASSERT_GT(reference.highCoverage, 0);
    EXPECT_GT(actual.highCoverage, 0);
    // The rasterizer can place maximum coverage in different color channels.
    EXPECT_NEAR(actual.peakChannel, reference.peakChannel, qMax(6, reference.peakChannel / 20));
    EXPECT_EQ(actual.beyond, 0) << actual.strongest.name().toStdString();
    record.add(QStringLiteral("%1 ink %2 / %3 @ %4,%5 %6x%7 reference=%8 strong=%9/%10 beyond=%11")
        .arg(QString::fromLatin1(state), actual.strongest.name(), background.name())
        .arg(area.x()).arg(area.y()).arg(area.width()).arg(area.height()).arg(reference.strongest.name())
        .arg(actual.highCoverage).arg(reference.highCoverage).arg(actual.beyond));
}

void expectListInk(QListWidget& list, int row, const char* state, QColor background,
    QColor expected, RenderRecord& record)
{
    const auto item = list.visualItemRect(list.item(row));
    const QString text = list.item(row)->text();
    const int textWidth = QFontMetrics(list.font()).horizontalAdvance(text);
    const QRect label(item.x() + 2, item.y() + 4, textWidth + 12, item.height() - 8);
    expectTextInk(state, *list.viewport(), label, text, background, expected, record);
}

void clickOutsideComboPopup(SelectionComboBox& combo)
{
    auto* popup = combo.view()->window();
    auto* host = combo.window();
    const QPoint position(4, 4);
    const QPoint screen = host->mapToGlobal(position);
    const QPoint outside = popup->mapFromGlobal(screen);
    ASSERT_FALSE(popup->rect().contains(outside));
    QMouseEvent press(QEvent::MouseButtonPress, outside, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(popup, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, position, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(host, &release);
    drainEvents();
}

void checkListAndCombo(Controls& c, const ControlColors& palette, RenderRecord& record)
{
    auto& list = c.list;
    auto* viewport = list.viewport();
    const auto point = [&list](int row) {
        const auto area = list.visualItemRect(list.item(row));
        return QPoint(area.right() - 12, area.center().y());
    };
    list.setCurrentRow(0);
    hover(*viewport, QPoint(-1, -1));
    record.sample("list_normal", *viewport, point(2), palette.panel);
    expectListInk(list, 2, "list_normal", palette.panel, palette.ink, record);
    hover(*viewport, point(2));
    record.sample("list_hover", *viewport, point(2), palette.selected);
    expectListInk(list, 2, "list_hover", palette.selected, palette.ink, record);
    click(*viewport, point(2));
    EXPECT_EQ(list.currentRow(), 2);
    hover(*viewport, QPoint(-1, -1));
    c.field.setFocus(Qt::OtherFocusReason);
    record.sample("list_selected_unfocused", *viewport, point(2), palette.selected);
    expectListInk(list, 2, "list_selected_unfocused", palette.selected, palette.ink, record);
    hover(*viewport, point(1));
    record.sample("list_disabled", *viewport, point(1), palette.panel);
    click(*viewport, point(1));
    EXPECT_EQ(list.currentRow(), 2);
    ASSERT_EQ(list.selectedItems().size(), 1);
    EXPECT_EQ(list.selectedItems().front(), list.item(2));
    expectListInk(list, 1, "list_disabled", palette.panel, palette.muted, record);
    hover(*viewport, QPoint(-1, -1));

    auto& combo = c.combo;
    combo.setCurrentIndex(0);
    ComboSignals counts(combo);
    const QPoint fill(12, 5);
    hover(combo, QPoint(-1, -1));
    expectArrow(combo, palette.panel, palette.muted);
    hover(combo, fill);
    expectArrow(combo, palette.inset, palette.muted);
    hover(combo, QPoint(-1, -1));
    combo.setFocus(Qt::TabFocusReason);
    drainEvents();
    record.sample("combo_focus", combo, QPoint(combo.width() / 2, 0), palette.ink);
    expectArrow(combo, palette.panel, palette.muted);
    openCombo(combo);
    expectArrow(combo, palette.inset, palette.muted);
    auto& view = *combo.view();
    const QRect first = view.visualRect(combo.model()->index(0, 0));
    EXPECT_EQ(first.height(), 28);
    record.sample("combo_initial", *view.viewport(), first.center(), palette.selected);
    key(view, Qt::Key_End);
    EXPECT_EQ(view.currentIndex().row(), 2);
    EXPECT_EQ(combo.currentIndex(), 0);
    record.sample("combo_browse", *view.viewport(), view.visualRect(combo.model()->index(2, 0)).center(), palette.selected);
    record.sample("combo_committed_unhighlighted", *view.viewport(), first.center(), palette.panel);
    expectOptionText(combo, 0, palette.panel, palette.ink, true);
    const QRect panel = view.window()->geometry();
    key(view, Qt::Key_Escape);
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(counts.activations, 0);
    EXPECT_EQ(counts.changes, 0);
    key(combo, Qt::Key_Space);
    ASSERT_TRUE(view.isVisible());
    EXPECT_EQ(view.currentIndex().row(), 0);
    key(view, Qt::Key_End);
    key(view, Qt::Key_Return);
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(combo.currentIndex(), 2);
    EXPECT_EQ(counts.activations, 1);
    EXPECT_EQ(counts.changes, 1);

    openCombo(combo);
    const auto row = view.visualRect(combo.model()->index(1, 0));
    mouse(*view.viewport(), QEvent::MouseMove, row.center(), Qt::NoButton, Qt::NoButton);
    click(*view.viewport(), row.center());
    EXPECT_FALSE(view.isVisible());
    EXPECT_EQ(combo.currentIndex(), 1);
    EXPECT_EQ(counts.activations, 2);
    EXPECT_EQ(counts.changes, 2);

    openCombo(combo);
    key(view, Qt::Key_End);
    ASSERT_EQ(view.currentIndex().row(), 2);
    EXPECT_EQ(combo.currentIndex(), 1);
    record.sample("combo_before_external_cancel", *view.viewport(),
        view.visualRect(combo.model()->index(2, 0)).center(), palette.selected);
    clickOutsideComboPopup(combo);
    EXPECT_FALSE(view.isVisible());
    EXPECT_TRUE(combo.hasFocus());
    EXPECT_EQ(combo.currentIndex(), 1);
    EXPECT_EQ(counts.activations, 2);
    EXPECT_EQ(counts.changes, 2);
    openCombo(combo);
    EXPECT_EQ(view.currentIndex().row(), 1);
    key(view, Qt::Key_Escape);
    EXPECT_FALSE(view.isVisible());
    record.add(QStringLiteral("combo external cancel current=%1 reopen=%2 signals unchanged=%3/%4")
        .arg(combo.currentIndex()).arg(view.currentIndex().row()).arg(counts.activations).arg(counts.changes));
    combo.setEnabled(false);
    click(combo, QPoint(combo.width() - 8, 15));
    EXPECT_FALSE(view.isVisible());
    expectArrow(combo, palette.panel, palette.muted);
    EXPECT_EQ(textColor(combo, QPalette::ButtonText), palette.muted);
    EXPECT_EQ(counts.activations, 2);
    EXPECT_EQ(counts.changes, 2);
    combo.setEnabled(true);
    record.add(QStringLiteral("combo popup %1x%2 commit %3 signals %4/%5")
        .arg(panel.width()).arg(panel.height()).arg(combo.currentIndex()).arg(counts.activations).arg(counts.changes));
}

int differentPixels(const QImage& first, const QImage& second)
{
    if (first.size() != second.size()) {
        ADD_FAILURE() << "Indicator crops differ in size";
        return 0;
    }
    int difference = 0;
    for (int y = 0; y < first.height(); ++y) {
        for (int x = 0; x < first.width(); ++x) {
            difference += first.pixel(x, y) != second.pixel(x, y);
        }
    }
    return difference;
}

void checkCheckBox(Controls& c, const ControlColors& palette, RenderRecord& record)
{
    auto& box = c.check;
    box.setChecked(false);
    QStyleOptionButton option;
    option.initFrom(&box);
    option.text = box.text();
    const auto indicator = box.style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, &box);
    ASSERT_TRUE(indicator.isValid());
    auto label = box.style()->subElementRect(QStyle::SE_CheckBoxContents, &option, &box).adjusted(0, 3, 0, -3);
    label.setWidth(qMin(label.width(), QFontMetrics(box.font()).horizontalAdvance(box.text()) + 6));
    ClickCounter actions;
    QObject::connect(&box, &QCheckBox::clicked, &actions, &ClickCounter::increment);

    c.field.setFocus(Qt::OtherFocusReason);
    hover(box, QPoint(-1, -1));
    const QImage unchecked = box.grab(indicator).toImage();
    const QPoint fill(box.width() - 20, 6);
    record.sample("checkbox_normal", box, fill, palette.background);
    expectTextInk("checkbox_normal", box, label, box.text(), palette.background, palette.ink, record);
    hover(box, indicator.center());
    record.sample("checkbox_hover", box, fill, palette.hover);
    expectTextInk("checkbox_hover", box, label, box.text(), palette.hover, palette.ink, record);
    mouse(box, QEvent::MouseButtonPress, indicator.center(), Qt::LeftButton, Qt::LeftButton);
    record.sample("checkbox_pressed", box, fill, palette.selected);
    expectTextInk("checkbox_pressed", box, label, box.text(), palette.selected, palette.ink, record);
    mouse(box, QEvent::MouseButtonRelease, indicator.center(), Qt::LeftButton, Qt::NoButton);
    ASSERT_TRUE(box.isChecked());
    EXPECT_EQ(actions.count, 1);
    c.field.setFocus(Qt::OtherFocusReason);
    hover(box, QPoint(-1, -1));
    const QImage checked = box.grab(indicator).toImage();
    const int markDifference = differentPixels(unchecked, checked);
    EXPECT_GT(markDifference, 0);
    expectTextInk("checkbox_checked", box, label, box.text(), palette.background, palette.ink, record);

    box.setFocus(Qt::TabFocusReason);
    drainEvents();
    record.sample("checkbox_key", box, QPoint(box.width() / 2, 0), palette.ink);
    const auto focusLabel = box.style()->subElementRect(QStyle::SE_CheckBoxFocusRect, &option, &box)
        .adjusted(1, 1, -1, -1).intersected(label);
    expectTextInk("checkbox_key", box, focusLabel, box.text(), palette.background, palette.ink, record);
    key(box, Qt::Key_Space);
    EXPECT_FALSE(box.isChecked());
    EXPECT_EQ(actions.count, 2);
    key(box, Qt::Key_Space);
    ASSERT_TRUE(box.isChecked());
    EXPECT_EQ(actions.count, 3);
    box.setEnabled(false);
    click(box, indicator.center());
    key(box, Qt::Key_Space);
    EXPECT_TRUE(box.isChecked());
    EXPECT_EQ(actions.count, 3);
    EXPECT_EQ(textColor(box, QPalette::WindowText), palette.muted);
    record.sample("checkbox_disabled", box, fill, palette.background);
    const QImage disabled = box.grab(indicator).toImage();
    const int disabledDifference = differentPixels(checked, disabled);
    EXPECT_GT(disabledDifference, 0);
    expectTextInk("checkbox_disabled", box, label, box.text(), palette.background, palette.muted, record);
    box.setEnabled(true);
    record.add(QStringLiteral("checkbox indicator %1,%2,%3,%4 changed=%5 disabled=%6 actions=%7")
        .arg(indicator.x()).arg(indicator.y()).arg(indicator.width()).arg(indicator.height())
        .arg(markDifference).arg(disabledDifference).arg(actions.count));
}

struct ControlState
{
    explicit ControlState(Controls& c)
        : text(c.field.text()), selection(c.field.selectedText()), selectionStart(c.field.selectionStart()),
          focus(QApplication::focusWidget()), combo(c.combo.currentIndex()), list(c.list.currentRow()),
          selected(c.list.selectedItems()), checked(c.check.isChecked()), horizontal(c.horizontal.value()),
          vertical(c.vertical.value()), voice(c.voice.isEnabled()), input(c.field.isEnabled())
    {
    }

    void expectPreserved(Controls& c) const
    {
        EXPECT_EQ(c.field.text(), text);
        EXPECT_EQ(c.field.selectedText(), selection);
        EXPECT_EQ(c.field.selectionStart(), selectionStart);
        EXPECT_EQ(QApplication::focusWidget(), focus);
        EXPECT_EQ(c.combo.currentIndex(), combo);
        EXPECT_EQ(c.list.currentRow(), list);
        const auto actual = c.list.selectedItems();
        ASSERT_EQ(actual.size(), selected.size());
        for (int i = 0; i < actual.size(); ++i) {
            EXPECT_EQ(actual.at(i), selected.at(i));
        }
        EXPECT_EQ(c.check.isChecked(), checked);
        EXPECT_EQ(c.horizontal.value(), horizontal);
        EXPECT_EQ(c.vertical.value(), vertical);
        EXPECT_EQ(c.voice.isEnabled(), voice);
        EXPECT_EQ(c.field.isEnabled(), input);
    }

    QString text, selection;
    int selectionStart;
    QWidget* focus;
    int combo, list;
    QList<QListWidgetItem*> selected;
    bool checked;
    int horizontal, vertical;
    bool voice, input;
};

class MatrixActions
{
public:
    explicit MatrixActions(Controls& c) : combo_(c.combo)
    {
        const std::array<QAbstractButton*, 9> buttons{&c.defaultButton, &c.outlined, &c.flat, &c.primary,
            &c.inverse, &c.navigation, &c.chip, &c.voice, &c.check};
        for (std::size_t i = 0; i < buttons.size(); ++i) {
            QObject::connect(buttons[i], &QAbstractButton::clicked, &buttons_[i], &ClickCounter::increment);
        }
        QObject::connect(&c.list, &QListWidget::itemSelectionChanged, &list_, &ClickCounter::increment);
    }

    std::array<int, 12> values() const
    {
        std::array<int, 12> values{};
        for (std::size_t i = 0; i < buttons_.size(); ++i) {
            values[i] = buttons_[i].count;
        }
        values[9] = list_.count;
        values[10] = combo_.activations;
        values[11] = combo_.changes;
        return values;
    }

private:
    std::array<ClickCounter, 9> buttons_;
    ClickCounter list_;
    ComboSignals combo_;
};

void runMatrix(ThemeController& controller, QWidget& host, Controls& c, const char* purpose)
{
    host.resize(570, 365);
    host.show();
    host.activateWindow();
    c.field.setFocus(Qt::OtherFocusReason);
    drainEvents();
    EXPECT_TRUE(host.isActiveWindow());
    EXPECT_NE(host.windowHandle(), nullptr);

    struct Mode
    {
        int requested;
        QColor system;
        bool dark;
        const char* label;
    };
    const std::array<Mode, 4> cases{{
        {0, Qt::white, false, "follow_light"}, {0, Qt::black, true, "follow_dark"},
        {1, Qt::black, false, "fixed_light"}, {2, Qt::white, true, "fixed_dark"},
    }};
    const MatrixActions actions(c);
    for (const auto& mode : cases) {
        SCOPED_TRACE(purpose);
        SCOPED_TRACE(mode.label);
        const ControlState before(c);
        const auto initialActions = actions.values();
        if (mode.requested == 1) {
            // Finish a full round trip while the request is still follow-system.
            setActiveWindowColor(Qt::white);
            EXPECT_EQ(controller.current().effective, Theme::Light);
            EXPECT_EQ(controller.current().requestedMode, 0);
            before.expectPreserved(c);
            EXPECT_EQ(actions.values(), initialActions);
        }
        controller.applyMode(mode.requested);
        setActiveWindowColor(mode.system);
        before.expectPreserved(c);
        EXPECT_EQ(actions.values(), initialActions);
        EXPECT_EQ(controller.current().requestedMode, mode.requested);
        EXPECT_EQ(controller.current().effective, mode.dark ? Theme::Dark : Theme::Light);

        const ControlColors palette(mode.dark);
        RenderRecord record;
        record.add(QStringLiteral("%1 %2 requested=%3 system=%4 dark=%5 dpi=%6 dpr=%7 font=%8")
            .arg(QString::fromLatin1(MOTEDECK_TEST_LANGUAGE), QString::fromLatin1(MOTEDECK_TEST_CONFIGURATION))
            .arg(mode.requested).arg(mode.system.name()).arg(mode.dark).arg(host.logicalDpiX())
            .arg(host.devicePixelRatioF()).arg(QFontInfo(c.outlined.font()).family()));
        expectControlSizes(c);
        record.sample("window", host, QPoint(3, 3), palette.background);
        checkButtonStates(c, palette, record);
        checkLineEdit(c, palette, record);
        checkListAndCombo(c, palette, record);
        checkCheckBox(c, palette, record);
        c.horizontal.setValue(30);
        c.vertical.setValue(30);
        expectScrollHandleStates(c.horizontal, mode.dark, palette.inset, record.fields);
        expectScrollHandleStates(c.vertical, mode.dark, palette.inset, record.fields);
        key(c.horizontal, Qt::Key_PageDown);
        key(c.vertical, Qt::Key_PageDown);
        EXPECT_GT(c.horizontal.value(), 30);
        EXPECT_GT(c.vertical.value(), 30);

        c.field.setFocus(Qt::TabFocusReason);
        c.field.setSelection(1, 2);
        drainEvents();
        record.add(QStringLiteral("preserved field=%1 selection=%2 at=%3 focus=%4 list=%5 checked=%6 scroll=%7/%8")
            .arg(c.field.text(), c.field.selectedText()).arg(c.field.selectionStart()).arg(c.field.hasFocus())
            .arg(c.list.currentRow()).arg(c.check.isChecked()).arg(c.horizontal.value()).arg(c.vertical.value()));
        QStringList initialCounts, finalCounts;
        for (int count : initialActions) {
            initialCounts << QString::number(count);
        }
        for (int count : actions.values()) {
            finalCounts << QString::number(count);
        }
        record.add(QStringLiteral("action counts %1 -> %2")
            .arg(initialCounts.join(QLatin1Char(',')), finalCounts.join(QLatin1Char(','))));
        const QByteArray key = QByteArray(purpose) + '_' + mode.label;
        testing::Test::RecordProperty(key.toStdString(), record.fields.join(QStringLiteral("; ")).toStdString());
    }

    const ControlState after(c);
    const auto finalActions = actions.values();
    controller.applyMode(1);
    setActiveWindowColor(Qt::black);
    EXPECT_EQ(controller.current().effective, Theme::Light);
    after.expectPreserved(c);
    EXPECT_EQ(actions.values(), finalActions);
    EXPECT_EQ(controller.applyMode(0).effective, Theme::Dark);
    after.expectPreserved(c);
    EXPECT_EQ(actions.values(), finalActions);
}

TEST(Theme, SharedControls)
{
    ThemeEnvironment environment;
    TranslationSession translations(Audience::Widget, makeCatalogSource(), makeCatalogLoader(), makeTranslatorRegistry());
    ReadyLoop ready(translations);
    ASSERT_TRUE(translations.start());
    ASSERT_TRUE(ready.run());
    EXPECT_EQ(translations.outcome().language,
        chineseBuild ? TranslationLanguage::Chinese : TranslationLanguage::EnglishBuild);
    ThemeController controller(*qApp, makeStyleSource());

    QMainWindow main;
    auto* mainControls = new Controls;
    main.setCentralWidget(mainControls);
    runMatrix(controller, main, *mainControls, "main");

    const auto available = QFontDatabase().families();
    const auto variableText = QStringLiteral("Segoe UI Variable Text");
    const auto variableDisplay = QStringLiteral("Segoe UI Variable Display");
    const auto body = available.contains(variableText) ? variableText : QStringLiteral("Segoe UI");
    const auto title = available.contains(variableDisplay) ? variableDisplay : body;
    EXPECT_EQ(QFontInfo(mainControls->outlined.font()).family(), body);
    EXPECT_EQ(QFontInfo(mainControls->title.font()).family(), title);
    QTextLayout letters(mainControls->outlined.text(), mainControls->outlined.font());
    letters.beginLayout();
    EXPECT_TRUE(letters.createLine().isValid());
    letters.endLayout();
    const auto glyphs = letters.glyphRuns();
    ASSERT_FALSE(glyphs.isEmpty());
    for (const auto& run : glyphs) {
        ASSERT_TRUE(run.rawFont().isValid());
        EXPECT_FALSE(run.glyphIndexes().contains(0));
        if constexpr (chineseBuild) {
            if (available.contains(QStringLiteral("Microsoft YaHei UI"))) {
                EXPECT_EQ(run.rawFont().familyName(), QStringLiteral("Microsoft YaHei UI"));
            } else if (available.contains(QStringLiteral("Microsoft YaHei"))) {
                EXPECT_EQ(run.rawFont().familyName(), QStringLiteral("Microsoft YaHei"));
            }
        }
    }
    expectText({mainControls->navigation.text(), mainControls->flat.text(), mainControls->voice.text(),
        mainControls->outlined.text(), mainControls->title.text(), mainControls->check.text(), mainControls->chip.text()},
        0, chineseBuild);

    QDialog dialog(&main);
    auto* dialogLayout = new QVBoxLayout(&dialog);
    dialogLayout->setContentsMargins(0, 0, 0, 0);
    auto* dialogControls = new Controls;
    dialogLayout->addWidget(dialogControls);
    runMatrix(controller, dialog, *dialogControls, "dialog");
    EXPECT_NE(main.windowHandle(), dialog.windowHandle());
    EXPECT_EQ(main.logicalDpiX(), dialog.logicalDpiX());
    EXPECT_EQ(mainControls->outlined.font(), dialogControls->outlined.font());
    EXPECT_EQ(mainControls->title.font(), dialogControls->title.font());
}

void expectButtonRing(QPushButton& button, QColor ring, QColor surface)
{
    auto* host = button.window();
    const auto rect = QRect(button.mapTo(host, QPoint()), button.size());
    const int x = rect.center().x();
    const int y = rect.center().y();
    for (const auto& point : {QPoint(x, rect.top() - 3), QPoint(x, rect.bottom() + 3),
            QPoint(rect.left() - 3, y), QPoint(rect.right() + 3, y)}) {
        expectPixel(*host, point, ring);
    }
    for (const auto& point : {QPoint(x, rect.top() - 4), QPoint(x, rect.top() - 2), QPoint(x, rect.top() - 1),
            QPoint(rect.left() - 4, y), QPoint(rect.left() - 2, y), QPoint(rect.left() - 1, y),
            QPoint(rect.left() - 3, rect.top() - 3)}) {
        expectPixel(*host, point, surface);
    }
}

TEST(Theme, ButtonFocus)
{
    ThemeEnvironment environment;
    auto source = std::make_unique<ControlledSource>();
    auto& fixture = *source;
    fixture.fail = StyleId::Common;
    ThemeController controller(*qApp, std::move(source));

    QWidget host;
    host.setProperty("mdRole", "window");
    host.resize(390, 365);
    auto* layout = new QVBoxLayout(&host);
    layout->setSpacing(12);
    QLineEdit before;
    layout->addWidget(&before);
    const std::array<QByteArray, 5> roles{"", "outlined", "flat", "primary", "inverse"};
    const std::array<QFont::Weight, 5> weights{QFont::Medium, QFont::Medium, QFont::Normal,
        QFont::DemiBold, QFont::Medium};
    std::array<QPushButton*, 5> buttons{};
    for (std::size_t i = 0; i < roles.size(); ++i) {
        buttons[i] = new QPushButton(QStringLiteral("Sample button"), &host);
        if (!roles[i].isEmpty()) {
            buttons[i]->setProperty("mdRole", roles[i]);
        }
        if (roles[i] == "outlined") {
            auto* wrapper = new QWidget(&host);
            auto* inner = new QVBoxLayout(wrapper);
            inner->setContentsMargins(0, 0, 0, 0);
            inner->addWidget(buttons[i]);
            layout->addWidget(wrapper);
        } else {
            layout->addWidget(buttons[i]);
        }
    }
    QLineEdit after;
    layout->addWidget(&after);
    host.show();
    host.activateWindow();
    before.setFocus();
    drainEvents();

    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::KeptDefault);
    key(before, Qt::Key_Tab);
    EXPECT_TRUE(buttons.front()->hasFocus());
    for (const auto* frame : host.findChildren<QFrame*>()) {
        EXPECT_NE(frame->property("mdRole").toString(), QStringLiteral("buttonFocusRing"));
    }

    fixture.fail.reset();
    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::Applied);
    drainEvents();
    EXPECT_TRUE(buttons.front()->hasFocus());
    expectButtonRing(*buttons.front(), QColor("#141414"), QColor("#f5f5f5"));

    const auto surface = QColor("#f5f5f5");
    const auto ink = QColor("#141414");
    const QPoint sample(15, 6);
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        SCOPED_TRACE(i);
        auto& button = *buttons[i];
        auto& previous = i == 0 ? static_cast<QWidget&>(before) : static_cast<QWidget&>(*buttons[i - 1]);
        auto& following = i + 1 == buttons.size() ? static_cast<QWidget&>(after) : static_cast<QWidget&>(*buttons[i + 1]);
        previous.setFocus(Qt::OtherFocusReason);
        hover(button, QPoint(-1, -1));
        const auto position = button.geometry();
        const auto neighbor = following.geometry();
        const auto natural = button.grab().toImage();
        const auto font = button.font();
        const auto fontInfo = QFontInfo(font);
        EXPECT_EQ(font.pixelSize(), 13);
        EXPECT_EQ(font.weight(), weights[i]);
        EXPECT_FALSE(fontInfo.family().isEmpty());
        expectWordFits(button, button.text(), button.width() - 28, button.height() - 2);
        const auto property = QStringLiteral("role_%1_font").arg(i).toStdString();
        RecordProperty(property, QStringLiteral("%1, requested %2, actual %3")
            .arg(fontInfo.family()).arg(font.weight()).arg(fontInfo.weight()).toStdString());
        const auto interior = pixel(button, sample);

        key(previous, Qt::Key_Tab);
        ASSERT_TRUE(button.hasFocus());
        expectButtonRing(button, ink, surface);
        EXPECT_EQ(button.geometry(), position);
        EXPECT_EQ(following.geometry(), neighbor);
        EXPECT_TRUE(natural == button.grab().toImage());
        EXPECT_EQ(button.font().weight(), weights[i]);
        expectPixel(button, sample, interior);

        following.setFocus(Qt::OtherFocusReason);
        key(following, Qt::Key_Backtab, Qt::ShiftModifier);
        ASSERT_TRUE(button.hasFocus());
        expectButtonRing(button, ink, surface);
        button.setEnabled(false);
        drainEvents();
        EXPECT_FALSE(button.hasFocus());
        EXPECT_EQ(button.font().weight(), weights[i]);
        expectButtonRing(button, surface, surface);
        button.setEnabled(true);
    }

    auto& primary = *buttons[3];
    ClickCounter actions;
    QObject::connect(&primary, &QPushButton::clicked, &actions, &ClickCounter::increment);
    primary.setFocus(Qt::TabFocusReason);
    drainEvents();
    hover(primary, sample);
    expectPixel(primary, sample, QColor("#2b2b2b"));
    expectButtonRing(primary, ink, surface);
    hover(primary, QPoint(-1, -1));
    expectPixel(primary, sample, ink);
    QKeyEvent press(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
    QApplication::sendEvent(&primary, &press);
    expectPixel(primary, sample, QColor("#000000"));
    expectButtonRing(primary, ink, surface);
    QKeyEvent release(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
    QApplication::sendEvent(&primary, &release);
    EXPECT_EQ(actions.count, 1);

    ASSERT_EQ(controller.applyMode(2).outcome, ThemeOutcome::Applied);
    drainEvents();
    const QColor darkSurface("#0f0f0f");
    expectButtonRing(primary, QColor("#f2f2f2"), darkSurface);
    mouse(primary, QEvent::MouseButtonPress, primary.rect().center(), Qt::LeftButton, Qt::LeftButton);
    expectButtonRing(primary, darkSurface, darkSurface);
    expectPixel(primary, sample, QColor("#c9c9c9"));
    mouse(primary, QEvent::MouseButtonRelease, primary.rect().center(), Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(actions.count, 2);

    before.setFocus(Qt::OtherFocusReason);
    primary.setFocus(Qt::TabFocusReason);
    drainEvents();
    QDialog popup(&host);
    popup.setMinimumSize(200, 160);
    QPushButton peer(QStringLiteral("Peer"), &popup);
    peer.move(20, 20);
    QLineEdit peerBefore(&popup);
    peerBefore.move(20, 120);
    popup.show();
    popup.activateWindow();
    peerBefore.setFocus(Qt::OtherFocusReason);
    drainEvents();
    peer.setFocus(Qt::TabFocusReason);
    drainEvents();
    EXPECT_TRUE(peer.hasFocus());
    expectButtonRing(primary, darkSurface, darkSurface);
    expectButtonRing(peer, QColor("#f2f2f2"), darkSurface);
    const QPoint old = peer.mapTo(&popup, QPoint(peer.width() / 2, -3));
    peer.move(70, 74);
    drainEvents();
    expectPixel(popup, old, darkSurface);
    expectButtonRing(peer, QColor("#f2f2f2"), darkSurface);
    const QPoint moved = peer.mapTo(&popup, QPoint(peer.width() / 2, -3));
    peer.hide();
    drainEvents();
    expectPixel(popup, moved, darkSurface);
    auto* doomed = new QPushButton(QStringLiteral("Temporary"), &popup);
    doomed->move(50, 50);
    doomed->show();
    doomed->setFocus(Qt::TabFocusReason);
    drainEvents();
    const QPoint destroyed = doomed->mapTo(&popup, QPoint(doomed->width() / 2, -3));
    delete doomed;
    drainEvents();
    expectPixel(popup, destroyed, darkSurface);

    QScrollArea clip(&popup);
    clip.setGeometry(10, 10, 175, 96);
    auto* longPage = new QWidget;
    longPage->setFixedSize(140, 220);
    auto* scrolled = new QPushButton(QStringLiteral("Scrolled"), longPage);
    scrolled->move(18, 45);
    clip.setWidget(longPage);
    clip.show();
    peerBefore.setFocus(Qt::OtherFocusReason);
    drainEvents();
    scrolled->setFocus(Qt::TabFocusReason);
    drainEvents();
    const QPoint tip(scrolled->width() / 2, -3);
    const QPoint initialRing = scrolled->mapTo(&popup, tip);
    expectPixel(popup, initialRing, QColor("#f2f2f2"));
    clip.verticalScrollBar()->setValue(95);
    drainEvents();
    EXPECT_TRUE(scrolled->hasFocus());
    EXPECT_NE(pixel(popup, initialRing), QColor("#f2f2f2"));
    clip.verticalScrollBar()->setValue(20);
    drainEvents();
    const QPoint scrolledRing = scrolled->mapTo(&popup, tip);
    EXPECT_NE(scrolledRing, initialRing);
    expectPixel(popup, scrolledRing, QColor("#f2f2f2"));
}

TEST(Theme, ButtonFocusOcclusion)
{
    ThemeEnvironment environment;
    ThemeController controller(*qApp, makeStyleSource());
    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::Applied);

    QWidget host;
    host.setProperty("mdRole", "window");
    host.resize(310, 220);
    QWidget branch(&host);
    branch.setGeometry(20, 15, 235, 150);
    QPushButton button(QStringLiteral("Button"), &branch);
    button.setGeometry(20, 35, 120, 30);
    QFrame nestedCover(&branch);
    nestedCover.setProperty("mdRole", "panel");
    nestedCover.setGeometry(99, 22, 71, 57);
    nestedCover.setFocusPolicy(Qt::NoFocus);
    nestedCover.hide();
    QFrame cover(&host);
    cover.setProperty("mdRole", "panel");
    cover.setGeometry(121, 38, 84, 60);
    cover.setFocusPolicy(Qt::NoFocus);
    cover.hide();
    QLineEdit before(&host);
    before.move(25, 177);
    QWidget::setTabOrder(&before, &button);

    host.show();
    host.activateWindow();
    before.setFocus(Qt::OtherFocusReason);
    drainEvents();
    key(before, Qt::Key_Tab);
    ASSERT_TRUE(button.hasFocus());
    const QColor ink("#141414");
    const QColor surface("#f5f5f5");
    const QColor coverColor("#ffffff");
    const QPoint left(37, 65);
    const QPoint right(162, 65);
    const QPoint top(99, 47);
    expectButtonRing(button, ink, surface);

    cover.show();
    drainEvents();
    EXPECT_TRUE(button.hasFocus());
    expectPixel(host, right, coverColor);
    expectPixel(host, left, ink);
    expectPixel(host, top, ink);
    cover.move(195, 38);
    drainEvents();
    expectPixel(host, right, ink);

    cover.setGeometry(25, 32, 161, 78);
    drainEvents();
    expectPixel(host, left, coverColor);
    expectPixel(host, right, coverColor);
    expectPixel(host, top, coverColor);
    EXPECT_TRUE(button.hasFocus());
    cover.lower();
    drainEvents();
    expectPixel(host, left, ink);
    expectPixel(host, right, ink);
    cover.raise();
    drainEvents();
    expectPixel(host, left, coverColor);
    expectPixel(host, right, coverColor);
    cover.hide();
    drainEvents();
    expectButtonRing(button, ink, surface);

    nestedCover.show();
    drainEvents();
    EXPECT_TRUE(button.hasFocus());
    expectPixel(host, right, coverColor);
    expectPixel(host, left, ink);
    nestedCover.lower();
    drainEvents();
    expectPixel(host, right, ink);
    nestedCover.raise();
    drainEvents();
    expectPixel(host, right, coverColor);
    nestedCover.move(174, 22);
    drainEvents();
    expectButtonRing(button, ink, surface);
}

TEST(Theme, InteractionAndDisabledVoice)
{
    ThemeEnvironment environment;
    ThemeController controller(*qApp, makeStyleSource());
    ASSERT_EQ(controller.applyMode(1).outcome, ThemeOutcome::Applied);

    Controls controls;
    ClickCounter ordinary, disabled;
    QObject::connect(&controls.primary, &QPushButton::clicked, &ordinary, &ClickCounter::increment);
    QObject::connect(&controls.voice, &QPushButton::clicked, &disabled, &ClickCounter::increment);
    controls.show();
    controls.activateWindow();
    controls.navigation.setFocus(Qt::TabFocusReason);
    drainEvents();

    key(controls.navigation, Qt::Key_Tab);
    EXPECT_TRUE(controls.field.hasFocus());
    key(controls.field, Qt::Key_Backtab, Qt::ShiftModifier);
    EXPECT_TRUE(controls.navigation.hasFocus());
    EXPECT_TRUE(controls.navigation.property("mdKeyboardFocus").toBool());
    EXPECT_TRUE(controls.voice.isVisible());
    EXPECT_FALSE(controls.voice.isEnabled());
    EXPECT_EQ(controls.voice.focusPolicy(), Qt::NoFocus);
    const QPoint safe(12, 5);
    const QColor voiceFill = pixel(controls.voice, safe);
    hover(controls.voice, safe);
    click(controls.voice, controls.voice.rect().center());
    key(controls.voice, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
    key(controls.navigation, Qt::Key_V, Qt::AltModifier);
    expectPixel(controls.voice, safe, voiceFill);
    EXPECT_EQ(disabled.count, 0);

    hover(controls.primary, safe);
    expectPixel(controls.primary, safe, QColor("#2b2b2b"));
    mouse(controls.primary, QEvent::MouseButtonPress, controls.primary.rect().center(), Qt::LeftButton, Qt::LeftButton);
    EXPECT_TRUE(controls.primary.isDown());
    expectPixel(controls.primary, safe, QColor("#000000"));
    mouse(controls.primary, QEvent::MouseButtonRelease, controls.primary.rect().center(), Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(ordinary.count, 1);
    EXPECT_FALSE(controls.primary.property("mdKeyboardFocus").toBool());
    hover(controls.primary, QPoint(-1, -1));

    controls.primary.setFocus(Qt::ShortcutFocusReason);
    drainEvents();
    EXPECT_TRUE(controls.primary.property("mdKeyboardFocus").toBool());
    expectButtonRing(controls.primary, QColor("#141414"), QColor("#f5f5f5"));
    key(controls.primary, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
    EXPECT_EQ(ordinary.count, 2);

    controls.combo.setFocus(Qt::TabFocusReason);
    drainEvents();
    EXPECT_TRUE(controls.combo.property("mdKeyboardFocus").toBool());
    expectPixel(controls.combo, QPoint(12, 0), QColor("#141414"));
    key(controls.combo, Qt::Key_Down);
    EXPECT_EQ(controls.combo.currentIndex(), 1);
    hover(controls.combo, safe);
    expectPixel(controls.combo, safe, QColor("#f0f0f0"));
    hover(controls.combo, QPoint(-1, -1));

    click(*controls.list.viewport(), controls.list.visualItemRect(controls.list.item(2)).center());
    EXPECT_EQ(controls.list.currentRow(), 2);
    click(*controls.list.viewport(), controls.list.visualItemRect(controls.list.item(1)).center());
    EXPECT_EQ(controls.list.currentRow(), 2);
    click(controls.check, QPoint(7, controls.check.height() / 2));
    EXPECT_TRUE(controls.check.isChecked());
    const int start = controls.vertical.value();
    key(controls.vertical, Qt::Key_PageDown);
    EXPECT_GT(controls.vertical.value(), start);
    const int scrolled = controls.vertical.value();
    controls.field.setFocus(Qt::TabFocusReason);
    drainEvents();
    expectPixel(controls.field, QPoint(12, 0), QColor("#141414"));
    key(controls.field, Qt::Key_B, Qt::NoModifier, QStringLiteral("b"));
    key(controls.field, Qt::Key_Left, Qt::ShiftModifier);
    EXPECT_EQ(controls.field.selectedText(), QStringLiteral("b"));

    ASSERT_EQ(controller.applyMode(2).outcome, ThemeOutcome::Applied);
    drainEvents();
    EXPECT_TRUE(controls.field.hasFocus());
    EXPECT_EQ(controls.field.text(), QStringLiteral("b"));
    EXPECT_EQ(controls.field.selectedText(), QStringLiteral("b"));
    EXPECT_EQ(controls.combo.currentIndex(), 1);
    EXPECT_EQ(controls.list.currentRow(), 2);
    EXPECT_TRUE(controls.check.isChecked());
    EXPECT_EQ(controls.vertical.value(), scrolled);
    EXPECT_FALSE(controls.voice.isEnabled());
    EXPECT_FALSE(controls.voice.hasFocus());
    EXPECT_EQ(disabled.count, 0);
    EXPECT_EQ(ordinary.count, 2);

    controls.chip.setProperty("mdCurrent", false);
    expectPixel(controls.chip, safe, QColor("#0f0f0f"));
    controls.chip.setProperty("mdCurrent", true);
    expectPixel(controls.chip, safe, QColor("#181818"));
}

} // namespace

int runThemeArgumentsChild(int argc, char** argv)
{
    WidgetArguments arguments(argc, argv);
    const std::array<const char*, 5> expected{
        argv[0], "--theme-arguments-child", "plain argument", "-Stylesheet", "--stylesheet-other",
    };
    if (arguments.argc() != static_cast<int>(expected.size()) || arguments.argv()[expected.size()] != nullptr) {
        return 1;
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (std::strcmp(arguments.argv()[i], expected[i]) != 0 || arguments.argv()[i] == argv[0]) {
            return 2;
        }
    }

    QApplication app(arguments.argc(), arguments.argv());
    if (!app.styleSheet().isEmpty()) {
        return 3;
    }
    auto source = std::make_unique<ControlledSource>();
    auto& fixture = *source;
    fixture.fail = StyleId::Common;
    ThemeController controller(app, std::move(source));
    if (controller.applyMode(1).outcome != ThemeOutcome::KeptDefault || !app.styleSheet().isEmpty()) {
        return 4;
    }
    fixture.fail.reset();
    if (controller.applyMode(1).outcome != ThemeOutcome::Applied || app.styleSheet().isEmpty()
        || app.styleSheet().contains(QLatin1String("#ff00ff"))) {
        return 5;
    }
    return EXIT_SUCCESS;
}

} // namespace motedeck::ui::test
