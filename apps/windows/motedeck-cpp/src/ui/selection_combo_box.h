#pragma once

#include <QColor>
#include <QComboBox>

class QInputMethodEvent;
class QKeyEvent;
class QPaintEvent;
class QWheelEvent;

namespace motedeck::ui {

class SelectionComboBox final : public QComboBox
{
    Q_OBJECT
    Q_PROPERTY(QColor chevronColor READ chevronColor WRITE setChevronColor)

public:
    explicit SelectionComboBox(QWidget* parent = nullptr);
    ~SelectionComboBox() override;

    QColor chevronColor() const { return chevronColor_; }
    void setChevronColor(const QColor& color);

    void showPopup() override;
    void hidePopup() override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void inputMethodEvent(QInputMethodEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool usesSharedStyle() const;
    void prepareList();
    void selectFrom(int row, int step);
    void selectByText(const QString& text);
    void commitChoice(int row);
    QRect popupGeometry() const;
    void positionPopup(bool revealCurrent);
    void queuePopupPosition();

    QColor chevronColor_;
    quint64 popupSequence_ = 0;
    bool listPrepared_ = false;
};

} // namespace motedeck::ui
