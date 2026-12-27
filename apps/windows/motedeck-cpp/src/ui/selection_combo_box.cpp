#include "ui/selection_combo_box.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QElapsedTimer>
#include <QInputMethodEvent>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLayout>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QStyleOptionComboBox>
#include <QTimer>
#include <QWheelEvent>

namespace motedeck::ui {
namespace {

constexpr int rowHeight = 28;
constexpr int popupVerticalInsets = 10;
constexpr int windowInset = 8;
constexpr int legacyPopupBackgroundHeight = 106;

bool canChoose(const QModelIndex& index)
{
    return index.isValid() && index.flags().testFlag(Qt::ItemIsEnabled)
        && index.flags().testFlag(Qt::ItemIsSelectable);
}

class OptionList final : public QListView
{
public:
    explicit OptionList(const SelectionComboBox& combo)
        : combo_(combo)
    {
    }

    void keyboardSearch(const QString& text) override
    {
        if (!combo_.chevronColor().isValid() || combo_.isEditable()) {
            QListView::keyboardSearch(text);
            return;
        }
        if (text.isEmpty()) {
            search_.clear();
            searchTimer_.invalidate();
            return;
        }
        const int rows = model()->rowCount(rootIndex());
        if (rows == 0) {
            return;
        }

        const bool fresh = !searchTimer_.isValid() || searchTimer_.elapsed() > QApplication::keyboardInputInterval();
        searchTimer_.start();
        if (fresh) {
            search_ = text;
        } else {
            search_ += text;
        }

        const auto current = currentIndex();
        const bool repeated = search_.size() > 1 && search_.count(search_.back()) == search_.size();
        const int start = current.isValid() ? (current.row() + (fresh || repeated ? 1 : 0)) % rows : 0;
        const auto matches = model()->match(model()->index(start, modelColumn(), rootIndex()), Qt::DisplayRole,
            search_, -1, Qt::MatchStartsWith | Qt::MatchWrap);
        for (const auto& index : matches) {
            if (canChoose(index) && !isRowHidden(index.row())
                && index.parent() == rootIndex() && index.column() == modelColumn()) {
                setCurrentIndex(index);
                return;
            }
        }
    }

protected:
    QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override
    {
        const auto candidate = QListView::moveCursor(action, modifiers);
        if (!candidate.isValid() || canChoose(candidate)) {
            return candidate;
        }

        const bool backwards = action == MoveUp || action == MovePrevious || action == MoveLeft
            || action == MovePageUp || action == MoveEnd;
        const int step = backwards ? -1 : 1;
        const int count = model()->rowCount(rootIndex());
        for (int row = candidate.row() + step; row >= 0 && row < count; row += step) {
            const auto index = model()->index(row, modelColumn(), rootIndex());
            if (!isRowHidden(row) && canChoose(index)) {
                return index;
            }
        }
        return canChoose(currentIndex()) ? currentIndex() : QModelIndex();
    }

private:
    const SelectionComboBox& combo_;
    QElapsedTimer searchTimer_;
    QString search_;
};

class OptionDelegate final : public QStyledItemDelegate
{
public:
    explicit OptionDelegate(QListView& view, const SelectionComboBox& combo)
        : QStyledItemDelegate(&view), view_(view), combo_(combo)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QFont font = option.font;
        font.setPixelSize(12);
        font.setWeight(index.row() == combo_.currentIndex() ? QFont::DemiBold : QFont::Normal);
        return {QFontMetrics(font).horizontalAdvance(index.data().toString()) + 14, rowHeight};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem background(option);
        initStyleOption(&background, index);
        const bool enabled = canChoose(index);
        const bool browsing = enabled && index == view_.currentIndex();
        background.text.clear();
        background.icon = QIcon();
        background.state.setFlag(QStyle::State_MouseOver, false);
        background.state.setFlag(QStyle::State_HasFocus, false);
        background.state.setFlag(QStyle::State_Selected, browsing);
        background.state.setFlag(QStyle::State_Enabled, enabled);
        view_.style()->drawControl(QStyle::CE_ItemViewItem, &background, painter, &view_);

        QFont font = background.font;
        font.setPixelSize(12);
        font.setWeight(index.row() == combo_.currentIndex() ? QFont::DemiBold : QFont::Normal);
        const QRect textRect = option.rect.adjusted(7, 0, -7, 0);
        const auto group = enabled ? QPalette::Active : QPalette::Disabled;
        const auto textRole = browsing ? QPalette::HighlightedText : QPalette::Text;
        const auto label = QFontMetrics(font).elidedText(index.data().toString(), Qt::ElideRight, textRect.width());
        painter->save();
        painter->setClipRect(textRect, Qt::IntersectClip);
        painter->setFont(font);
        painter->setPen(background.palette.color(group, textRole));
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, label);
        painter->restore();
    }

private:
    const QListView& view_;
    const SelectionComboBox& combo_;
};

} // namespace

SelectionComboBox::SelectionComboBox(QWidget* parent)
    : QComboBox(parent)
{
    setMaxVisibleItems(QWIDGETSIZE_MAX);
}

SelectionComboBox::~SelectionComboBox()
{
    if (listPrepared_) {
        view()->removeEventFilter(this);
        view()->viewport()->removeEventFilter(this);
        view()->window()->removeEventFilter(this);
        QComboBox::hidePopup();
    }
}

bool SelectionComboBox::usesSharedStyle() const
{
    return chevronColor_.isValid() && !isEditable();
}

void SelectionComboBox::setChevronColor(const QColor& color)
{
    chevronColor_ = color;
    update();
}

void SelectionComboBox::prepareList()
{
    if (listPrepared_) {
        return;
    }

    auto* previous = view();
    auto* options = new OptionList(*this);
    options->setModel(model());
    options->setRootIndex(rootModelIndex());
    options->setModelColumn(modelColumn());

    // The existing selection model is already wired to QComboBox::highlighted.
    auto* selection = previous->selectionModel();
    if (selection->parent() == previous) {
        selection->setParent(options);
    }
    auto* unusedSelection = options->selectionModel();
    options->setSelectionModel(selection);
    delete unusedSelection;

    options->setProperty("mdRole", "comboOptions");
    options->setSelectionMode(QAbstractItemView::SingleSelection);
    options->setEditTriggers(QAbstractItemView::NoEditTriggers);
    options->setSpacing(0);
    options->setUniformItemSizes(true);
    options->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    options->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setView(options);
    options->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setItemDelegate(new OptionDelegate(*options, *this));

    auto* panel = options->window();
    panel->setProperty("mdRole", "comboPopup");
    panel->layout()->setContentsMargins(1, 5, 1, 5);
    panel->layout()->setSizeConstraint(QLayout::SetNoConstraint);
    options->installEventFilter(this);
    options->viewport()->installEventFilter(this);
    panel->installEventFilter(this);
    listPrepared_ = true;
}

QRect SelectionComboBox::popupGeometry() const
{
    const auto* host = window();
    const int panelWidth = qMin(host->width(), width());
    const qint64 fullHeight = qint64(rowHeight) * count() + popupVerticalInsets;
    const qint64 limit = qint64(rowHeight) * maxVisibleItems() + popupVerticalInsets;
    const int panelHeight = int(qMin(qMin(fullHeight, limit), qint64(host->height() - 2 * windowInset)));
    if (panelWidth <= 2 || panelHeight <= popupVerticalInsets) {
        return {};
    }

    const auto control = mapTo(host, QPoint());
    const int left = qBound(0, control.x(), host->width() - panelWidth);
    const auto preferred = control.y() - qMax(qint64(legacyPopupBackgroundHeight), fullHeight) / 4.0;
    const int top = qRound(qBound(double(windowInset), preferred, double(host->height() - windowInset - panelHeight)));
    return {host->mapToGlobal(QPoint(left, top)), QSize(panelWidth, panelHeight)};
}

void SelectionComboBox::showPopup()
{
    ensurePolished();
    if (!usesSharedStyle()) {
        const bool unlimited = maxVisibleItems() == QWIDGETSIZE_MAX;
        if (unlimited) {
            setMaxVisibleItems(10);
        }
        QComboBox::showPopup();
        if (unlimited) {
            setMaxVisibleItems(QWIDGETSIZE_MAX);
        }
        return;
    }

    if (!isEnabled() || !popupGeometry().isValid()) {
        return;
    }
    prepareList();
    ++popupSequence_;
    auto* selection = view()->selectionModel();
    if (canChoose(model()->index(currentIndex(), modelColumn(), rootModelIndex()))) {
        QComboBox::showPopup();
    } else {
        const QSignalBlocker suppressInvalidHighlight(selection);
        QComboBox::showPopup();
        selection->clear();
        view()->viewport()->update();
    }
    positionPopup(true);
    queuePopupPosition();
}

void SelectionComboBox::hidePopup()
{
    ++popupSequence_;
    QComboBox::hidePopup();
}

void SelectionComboBox::positionPopup(bool revealCurrent)
{
    if (!listPrepared_ || !usesSharedStyle() || !view()->isVisible()) {
        return;
    }
    const QRect geometry = popupGeometry();
    if (!geometry.isValid()) {
        hidePopup();
        return;
    }

    auto* panel = view()->window();
    panel->setGeometry(geometry);
    panel->layout()->activate();
    if (revealCurrent) {
        view()->scrollTo(view()->currentIndex(), QAbstractItemView::EnsureVisible);
    }
}

void SelectionComboBox::queuePopupPosition()
{
    const auto sequence = popupSequence_;
    QTimer::singleShot(0, this, [this, sequence] {
        if (sequence == popupSequence_) {
            positionPopup(false);
        }
    });
}

void SelectionComboBox::selectFrom(int row, int step)
{
    const int end = count();
    const auto root = rootModelIndex();
    const int column = modelColumn();
    for (; row >= 0 && row < end; row += step) {
        if (canChoose(model()->index(row, column, root))) {
            commitChoice(row);
            return;
        }
    }
}

void SelectionComboBox::selectByText(const QString& text)
{
    if (count() == 0) {
        return;
    }

    prepareList();
    QPointer<QAbstractItemView> options = view();
    QPointer<QItemSelectionModel> selection = options->selectionModel();
    const auto committed = model()->index(currentIndex(), modelColumn(), rootModelIndex());
    {
        // Reset the search anchor without publishing a browse event.
        const QSignalBlocker quiet(selection);
        selection->setCurrentIndex(canChoose(committed) ? committed : QModelIndex(), QItemSelectionModel::NoUpdate);
    }

    QPointer<SelectionComboBox> alive(this);
    options->keyboardSearch(text);
    if (alive && options && selection && view() == options && options->selectionModel() == selection) {
        const auto match = options->currentIndex();
        if (match.isValid() && match.parent() == rootModelIndex() && match.column() == modelColumn()) {
            commitChoice(match.row());
        }
    }
}

void SelectionComboBox::commitChoice(int row)
{
    if (row == currentIndex() || !canChoose(model()->index(row, modelColumn(), rootModelIndex()))) {
        return;
    }

    QPointer<SelectionComboBox> alive(this);
    setCurrentIndex(row);
    if (!alive || currentIndex() != row || !canChoose(model()->index(row, modelColumn(), rootModelIndex()))) {
        return;
    }
    const auto text = currentText();
    emit activated(row);
    if (alive) {
        emit activated(text);
    }
}

void SelectionComboBox::keyPressEvent(QKeyEvent* event)
{
    if (!usesSharedStyle()) {
        QComboBox::keyPressEvent(event);
        return;
    }
    if (!isEnabled() || view()->isVisible()) {
        event->ignore();
        return;
    }

    int row = currentIndex();
    int step = 0;
    switch (event->key()) {
    case Qt::Key_Up:
        if (event->modifiers().testFlag(Qt::ControlModifier)) {
            break;
        }
        [[fallthrough]];
    case Qt::Key_PageUp:
        --row;
        step = -1;
        break;
    case Qt::Key_Down:
        if (event->modifiers() & (Qt::AltModifier | Qt::ControlModifier)) {
            break;
        }
        [[fallthrough]];
    case Qt::Key_PageDown:
        ++row;
        step = 1;
        break;
    case Qt::Key_Home:
        row = 0;
        step = 1;
        break;
    case Qt::Key_End:
        row = count() - 1;
        step = -1;
        break;
    case Qt::Key_F4:
    case Qt::Key_Space:
    case Qt::Key_Enter:
    case Qt::Key_Return:
    case Qt::Key_Escape:
        break;
    default:
        if (!event->text().isEmpty()) {
            event->accept();
            selectByText(event->text());
            return;
        }
        break;
    }

    if (step != 0) {
        event->accept();
        selectFrom(row, step);
        return;
    }
    QComboBox::keyPressEvent(event);
}

void SelectionComboBox::wheelEvent(QWheelEvent* event)
{
    QStyleOptionComboBox option;
    initStyleOption(&option);
    if (!usesSharedStyle() || !style()->styleHint(QStyle::SH_ComboBox_AllowWheelScrolling, &option, this)) {
        QComboBox::wheelEvent(event);
        return;
    }
    if (!isEnabled() || view()->isVisible()) {
        event->ignore();
        return;
    }

    const auto angle = event->angleDelta();
    const int delta = qAbs(angle.x()) > qAbs(angle.y()) ? angle.x() : angle.y();
    event->accept();
    if (delta != 0) {
        const int step = delta > 0 ? -1 : 1;
        selectFrom(currentIndex() + step, step);
    }
}

void SelectionComboBox::inputMethodEvent(QInputMethodEvent* event)
{
    if (!usesSharedStyle()) {
        QComboBox::inputMethodEvent(event);
    } else if (!isEnabled() || event->commitString().isEmpty()) {
        event->ignore();
    } else if (view()->isVisible()) {
        event->accept();
        view()->keyboardSearch(event->commitString());
    } else {
        event->accept();
        selectByText(event->commitString());
    }
}

void SelectionComboBox::changeEvent(QEvent* event)
{
    QComboBox::changeEvent(event);
    if (event->type() == QEvent::StyleChange && listPrepared_ && view()->isVisible()) {
        queuePopupPosition();
    }
}

bool SelectionComboBox::eventFilter(QObject* watched, QEvent* event)
{
    if (!listPrepared_) {
        return QComboBox::eventFilter(watched, event);
    }
    if (watched == view()->window() && event->type() == QEvent::Hide) {
        ++popupSequence_;
    }

    auto* options = view();
    if (!usesSharedStyle() || (watched != options && watched != options->viewport())) {
        return QComboBox::eventFilter(watched, event);
    }

    const auto type = event->type();
    if (type == QEvent::ShortcutOverride || type == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if ((key == Qt::Key_Return || key == Qt::Key_Enter) && !canChoose(options->currentIndex())) {
            event->accept();
            return true;
        }
    }

    // The Qt container highlights on move and commits the current row on release.
    if (type == QEvent::MouseMove || type == QEvent::MouseButtonPress
        || type == QEvent::MouseButtonRelease || type == QEvent::MouseButtonDblClick) {
        auto point = static_cast<QMouseEvent*>(event)->pos();
        if (watched == options) {
            point = options->viewport()->mapFrom(options, point);
        }
        if (options->viewport()->rect().contains(point) && !canChoose(options->indexAt(point))) {
            return true;
        }
    }
    return QComboBox::eventFilter(watched, event);
}

void SelectionComboBox::paintEvent(QPaintEvent* event)
{
    if (!usesSharedStyle()) {
        QComboBox::paintEvent(event);
        return;
    }

    QStyleOptionComboBox option;
    initStyleOption(&option);
    option.subControls &= ~QStyle::SC_ComboBoxArrow;
    QPainter painter(this);
    style()->drawComplexControl(QStyle::CC_ComboBox, &option, &painter, this);

    const auto textRect = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this);
    auto textFont = font();
    textFont.setWeight(QFont::Normal);
    painter.save();
    painter.setClipRect(textRect);
    painter.setFont(textFont);
    painter.setPen(option.palette.color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
    painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
        QFontMetrics(textFont).elidedText(option.currentText, Qt::ElideRight, textRect.width()));
    painter.restore();

    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(width() - 26, (height() - 16) / 2.0);
    QPainterPath chevron;
    chevron.moveTo(4.8, 6.4);
    chevron.lineTo(8, 9.6);
    chevron.lineTo(11.2, 6.4);
    painter.setPen(QPen(chevronColor_, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(chevron);
}

} // namespace motedeck::ui
