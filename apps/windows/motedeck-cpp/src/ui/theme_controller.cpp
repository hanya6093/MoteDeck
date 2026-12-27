#include "ui/theme_controller.h"

#include <utility>

#include <QAbstractScrollArea>
#include <QApplication>
#include <QCryptographicHash>
#include <QDynamicPropertyChangeEvent>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QFrame>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QRegion>
#include <QScopedValueRollback>
#include <QStyle>
#include <QTextCodec>
#include <QThread>
#include <QTimer>
#include <QVariant>
#include <QWidget>

#include "style_digests.h"

namespace motedeck::ui {
namespace {

using resources::ResourceError;
using resources::ResourceKind;
using resources::ResourceResult;

constexpr auto roleProperty = "mdRole";
constexpr auto currentProperty = "mdCurrent";
constexpr auto keyboardFocusProperty = "mdKeyboardFocus";
constexpr auto titleBaseFontProperty = "_mdTitleBaseFont";

ResourceKind resourceKind(StyleId id)
{
    switch (id) {
    case StyleId::Common:
        return ResourceKind::Common;
    case StyleId::Light:
        return ResourceKind::Light;
    case StyleId::Dark:
        return ResourceKind::Dark;
    }
    Q_UNREACHABLE();
}

const char* styleDigest(StyleId id)
{
    switch (id) {
    case StyleId::Common:
        return commonStyleDigest;
    case StyleId::Light:
        return lightStyleDigest;
    case StyleId::Dark:
        return darkStyleDigest;
    }
    Q_UNREACHABLE();
}

std::optional<ResourceError> decodeStyle(const StyleRead& read, StyleId id, QString& text)
{
    if (read.error) {
        return read.error;
    }

    const auto digest = QCryptographicHash::hash(read.bytes, QCryptographicHash::Sha256).toHex();
    if (digest != styleDigest(id)) {
        return ResourceError::Format;
    }
    QTextCodec::ConverterState state;
    text = QTextCodec::codecForName("UTF-8")->toUnicode(read.bytes.constData(), read.bytes.size(), &state);
    if (state.invalidChars != 0 || state.remainingChars != 0 || text.trimmed().isEmpty()) {
        return ResourceError::Format;
    }
    return std::nullopt;
}

int normalizeMode(std::optional<int> mode)
{
    const int value = mode.value_or(0);
    return value == 1 || value == 2 ? value : 0;
}

Theme requestedTheme(int mode, const QColor& systemWindow)
{
    if (mode != 0) {
        return mode == 2 ? Theme::Dark : Theme::Light;
    }
    return systemWindow.isValid() && isDarkWindow(systemWindow.redF(), systemWindow.greenF(), systemWindow.blueF())
        ? Theme::Dark : Theme::Light;
}

void repolish(QWidget& widget)
{
    widget.style()->unpolish(&widget);
    widget.style()->polish(&widget);
    widget.update();
}

bool isKeyboardFocus(Qt::FocusReason reason)
{
    return reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::ShortcutFocusReason;
}

void markKeyboardFocus(QWidget& widget, bool keyboardFocus)
{
    if (widget.property(keyboardFocusProperty).toBool() != keyboardFocus) {
        widget.setProperty(keyboardFocusProperty, keyboardFocus);
    }
}

bool isFocusControl(const QWidget& widget)
{
    return widget.inherits("QPushButton") || widget.inherits("QComboBox");
}

bool usesOuterFocusRing(const QPushButton& button)
{
    const auto role = button.property(roleProperty).toString();
    return role != QLatin1String("nav") && role != QLatin1String("chip");
}

QList<QWidget*> siblingsAbove(const QWidget& widget, const QWidget* except = nullptr)
{
    QList<QWidget*> siblings;
    bool above = false;
    // QWidget keeps sibling children in stacking order, from bottom to top.
    for (auto* child : widget.parentWidget()->children()) {
        if (child == &widget) {
            above = true;
        } else if (above) {
            auto* sibling = qobject_cast<QWidget*>(child);
            if (sibling && sibling != except && !sibling->isWindow()) {
                siblings.append(sibling);
            }
        }
    }
    return siblings;
}

QRegion boundsInHost(const QWidget& widget, const QWidget& host)
{
    QRegion region(widget.rect());
    if (!widget.mask().isEmpty()) {
        region &= widget.mask();
    }
    return region.translated(&widget == &host ? QPoint() : widget.mapTo(&host, QPoint()));
}

QRegion nestedCoverage(const QWidget& branch, const QWidget& host)
{
    QRegion coverage;
    for (const auto* sibling : siblingsAbove(branch)) {
        if (!sibling->isVisible()) {
            continue;
        }
        auto visible = boundsInHost(*sibling, host);
        for (const auto* parent = sibling->parentWidget(); parent != &host; parent = parent->parentWidget()) {
            visible &= boundsInHost(*parent, host);
        }
        coverage |= visible;
    }
    return coverage;
}

QRegion visibleRingRegion(const QPushButton& button, const QWidget& host, const QRect& bounds)
{
    QRegion region = QRegion(bounds) & boundsInHost(host, host);
    for (const QWidget* branch = &button; branch != &host && !region.isEmpty(); branch = branch->parentWidget()) {
        const auto* parent = branch->parentWidget();
        if (parent == &host) {
            break;
        }

        const auto* scrollArea = qobject_cast<const QAbstractScrollArea*>(parent->parentWidget());
        if (scrollArea && scrollArea->viewport() == parent) {
            region &= boundsInHost(*parent, host);
        } else if (!parent->mask().isEmpty()) {
            region &= parent->mask().translated(parent->mapTo(&host, QPoint()));
        }
        region -= nestedCoverage(*branch, host);
    }
    return region.translated(-bounds.topLeft());
}

void stackRing(QFrame& ring, const QPushButton& button, const QWidget& host)
{
    if (&button == &host) {
        ring.raise();
        return;
    }
    const QWidget* branch = &button;
    while (branch->parentWidget() != &host) {
        branch = branch->parentWidget();
    }
    const auto above = siblingsAbove(*branch, &ring);
    if (above.isEmpty()) {
        ring.raise();
    } else {
        // Let the window paint higher branches over the ring in their normal order.
        ring.stackUnder(above.front());
    }
}

} // namespace

bool isDarkWindow(double r, double g, double b)
{
    return 299 * r + 587 * g + 114 * b < 500;
}

ThemeController::ThemeController(QApplication& app, std::unique_ptr<StyleSource> source,
    resources::ResourceObserver* observer)
    : app_(app), source_(std::move(source)), observer_(observer),
      systemWindow_(app.palette().color(QPalette::Active, QPalette::Window))
{
    Q_ASSERT(QThread::currentThread() == app_.thread());
    Q_ASSERT(source_);
    connect(&app_, &QGuiApplication::paletteChanged, this, &ThemeController::applicationPaletteChanged);
    connect(&app_, &QApplication::focusChanged, this, &ThemeController::queueFocusRingUpdate);
    app_.installEventFilter(this);
}

ThemeController::~ThemeController()
{
    app_.removeEventFilter(this);
    disconnect(&app_, &QGuiApplication::paletteChanged, this, &ThemeController::applicationPaletteChanged);
    disconnect(&app_, &QApplication::focusChanged, this, &ThemeController::queueFocusRingUpdate);
    delete focusRing_.data();
}

ThemeResult ThemeController::applyMode(std::optional<int> mode)
{
    Q_ASSERT(QThread::currentThread() == app_.thread());
    result_.requestedMode = normalizeMode(mode);

    const auto target = requestedTheme(result_.requestedMode, systemWindow_);
    const bool recovering = result_.failedStyle.has_value();
    if (!recovering && result_.effective == target) {
        result_.outcome = ThemeOutcome::Unchanged;
        return result_;
    }

    const auto themeStyle = target == Theme::Light ? StyleId::Light : StyleId::Dark;
    QString common, theme;
    if (!readStyle(StyleId::Common, common) || !readStyle(themeStyle, theme)) {
        return result_;
    }

    const QScopedValueRollback<bool> committing(applying_, true);
    const bool first = result_.effective == Theme::QtDefault;
    result_.effective = target;
    result_.outcome = ThemeOutcome::Applied;
    result_.failedStyle.reset();
    result_.error.reset();
    if (first) {
        initializeFonts();
    }
    app_.setStyleSheet(common + QLatin1Char('\n') + theme);

    for (auto* widget : app_.allWidgets()) {
        syncTitleFont(*widget);
        if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
            syncPlaceholder(*edit);
        }
    }
    refreshFocusRing();
    report(themeStyle, recovering ? ResourceResult::Recovered : ResourceResult::Ok);
    return result_;
}

void ThemeController::systemWindowChanged(QColor color)
{
    Q_ASSERT(QThread::currentThread() == app_.thread());
    if (applying_) {
        return;
    }
    if (color.isValid()) {
        systemWindow_ = color;
    }
    if (result_.requestedMode == 0 && (result_.effective != Theme::QtDefault || result_.failedStyle)) {
        applyMode(0);
    }
}

void ThemeController::applicationPaletteChanged(const QPalette& palette)
{
    systemWindowChanged(palette.color(QPalette::Active, QPalette::Window));
}

bool ThemeController::readStyle(StyleId id, QString& text)
{
    report(id, ResourceResult::Begin);
    std::optional<ResourceError> error;
    try {
        error = decodeStyle(source_->read(id), id, text);
    } catch (...) {
        error = ResourceError::ReadException;
    }

    if (error) {
        result_.outcome = result_.effective == Theme::QtDefault ? ThemeOutcome::KeptDefault : ThemeOutcome::KeptPrevious;
        result_.failedStyle = id;
        result_.error = error;
        report(id, ResourceResult::Degraded, error);
        return false;
    }
    if (id == StyleId::Common) {
        report(id, ResourceResult::Ok);
    }
    return true;
}

void ThemeController::report(StyleId id, ResourceResult result, std::optional<ResourceError> error) const
{
    if (observer_) {
        observer_->report({resourceKind(id), result, error});
    }
}

void ThemeController::initializeFonts()
{
    const auto available = QFontDatabase().families();
    const auto variableText = QStringLiteral("Segoe UI Variable Text");
    const auto variableDisplay = QStringLiteral("Segoe UI Variable Display");
    const auto body = available.contains(variableText) ? variableText : QStringLiteral("Segoe UI");
    const auto title = available.contains(variableDisplay) ? variableDisplay : body;

    QStringList cjk;
    for (const auto* family : {"Microsoft YaHei UI", "Microsoft YaHei"}) {
        if (available.contains(QString::fromLatin1(family))) {
            cjk.append(QString::fromLatin1(family));
        }
    }

    QFont font = app_.font();
    font.setFamilies(QStringList{body} + cjk);
    font.setPixelSize(13);
    QApplication::setFont(font);
    titleFamilies_ = QStringList{title} + cjk;
}

void ThemeController::syncTitleFont(QWidget& widget)
{
    const auto base = widget.property(titleBaseFontProperty);
    if (widget.property(roleProperty).toString() == QLatin1String("title")) {
        if (!base.isValid()) {
            QFont font = widget.font();
            widget.setProperty(titleBaseFontProperty, font);
            font.setFamilies(titleFamilies_);
            widget.setFont(font);
        }
    } else if (base.isValid()) {
        widget.setProperty(titleBaseFontProperty, QVariant());
        widget.setFont(qvariant_cast<QFont>(base));
    }
}

void ThemeController::syncPlaceholder(QLineEdit& edit)
{
    auto palette = edit.palette();
    const QColor color(result_.effective == Theme::Dark ? 0x949494 : 0x6b6b6b);
    if (palette.color(QPalette::Active, QPalette::PlaceholderText) != color
        || palette.color(QPalette::Inactive, QPalette::PlaceholderText) != color
        || palette.color(QPalette::Disabled, QPalette::PlaceholderText) != color) {
        const QScopedValueRollback<bool> syncing(syncingPlaceholder_, true);
        palette.setColor(QPalette::PlaceholderText, color);
        edit.setPalette(palette);
    }
}

void ThemeController::queuePlaceholder(QLineEdit& edit)
{
    if (applying_ || syncingPlaceholder_) {
        return;
    }
    const QPointer<QLineEdit> guarded(&edit);
    if (queuedPlaceholders_.contains(guarded)) {
        return;
    }
    if (queuedPlaceholders_.isEmpty()) {
        QTimer::singleShot(0, this, &ThemeController::syncQueuedPlaceholders);
    }
    queuedPlaceholders_.append(guarded);
}

void ThemeController::syncQueuedPlaceholders()
{
    const auto pending = std::exchange(queuedPlaceholders_, {});
    for (const auto& edit : pending) {
        if (edit) {
            syncPlaceholder(*edit);
        }
    }
}

void ThemeController::clearFocusRing()
{
    ringButton_.clear();
    if (focusRing_) {
        focusRing_->hide();
    }
}

void ThemeController::queueFocusRingUpdate()
{
    if (result_.effective == Theme::QtDefault || updatingRing_ || ringUpdatePending_) {
        return;
    }
    ringUpdatePending_ = true;
    QTimer::singleShot(0, this, &ThemeController::refreshFocusRing);
}

void ThemeController::refreshFocusRing()
{
    ringUpdatePending_ = false;
    if (result_.effective == Theme::QtDefault) {
        return;
    }

    const QScopedValueRollback<bool> updating(updatingRing_, true);
    auto* button = qobject_cast<QPushButton*>(app_.focusWidget());
    if (!button || !button->property(keyboardFocusProperty).toBool() || !usesOuterFocusRing(*button)
        || !button->isEnabled() || !button->isVisible() || !button->isActiveWindow()) {
        clearFocusRing();
        return;
    }

    auto* host = button->window();
    const QRect bounds(button->mapTo(host, QPoint(-3, -3)), button->size() + QSize(6, 6));
    const QRegion clipped = visibleRingRegion(*button, *host, bounds);
    ringButton_ = button;
    if (clipped.isEmpty() || button->visibleRegion().isEmpty()) {
        if (focusRing_) {
            focusRing_->hide();
        }
        return;
    }

    if (!focusRing_ || focusRing_->parentWidget() != host) {
        delete focusRing_.data();
        focusRing_ = new QFrame(host);
        focusRing_->setFocusPolicy(Qt::NoFocus);
        focusRing_->setAttribute(Qt::WA_TransparentForMouseEvents);
        focusRing_->setProperty(roleProperty, "buttonFocusRing");
    }

    focusRing_->setGeometry(bounds);
    focusRing_->setMask(clipped);
    stackRing(*focusRing_, *button, *host);
    focusRing_->show();
    focusRing_->update();
}

bool ThemeController::eventFilter(QObject* watched, QEvent* event)
{
    auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget) {
        return false;
    }

    const auto type = event->type();
    if (isFocusControl(*widget)) {
        if (type == QEvent::FocusIn) {
            markKeyboardFocus(*widget, isKeyboardFocus(static_cast<QFocusEvent*>(event)->reason()));
        } else if (type == QEvent::FocusOut || type == QEvent::MouseButtonPress || type == QEvent::Hide
                   || (type == QEvent::EnabledChange && !widget->isEnabled())) {
            markKeyboardFocus(*widget, false);
            if (ringButton_ == widget) {
                clearFocusRing();
            }
        }
    }

    if (result_.effective == Theme::QtDefault) {
        return false;
    }
    if (type == QEvent::DynamicPropertyChange) {
        const auto& name = static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName();
        if (name == roleProperty || name == currentProperty || name == keyboardFocusProperty) {
            if (name == roleProperty) {
                syncTitleFont(*widget);
            }
            repolish(*widget);
            if (isFocusControl(*widget)) {
                queueFocusRingUpdate();
            }
        }
    } else if (type == QEvent::Show || type == QEvent::StyleChange || type == QEvent::PaletteChange) {
        if (type == QEvent::Show) {
            syncTitleFont(*widget);
        }
        if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
            if (type == QEvent::Show && !applying_ && !syncingPlaceholder_) {
                syncPlaceholder(*edit);
            } else {
                queuePlaceholder(*edit);
            }
        }
    }
    // Changes in siblings of the focused branch can expose or cover the ring.
    auto* parent = widget->parentWidget();
    if (ringButton_ && (widget == ringButton_->window()
        || (parent && parent->isAncestorOf(ringButton_)))) {
        switch (type) {
        case QEvent::Move:
        case QEvent::Resize:
        case QEvent::ParentAboutToChange:
        case QEvent::ParentChange:
        case QEvent::ChildRemoved:
        case QEvent::Hide:
        case QEvent::Show:
        case QEvent::WindowDeactivate:
        case QEvent::ZOrderChange:
        case QEvent::LayoutRequest:
            queueFocusRingUpdate();
            break;
        default:
            break;
        }
    }
    return false;
}

} // namespace motedeck::ui
