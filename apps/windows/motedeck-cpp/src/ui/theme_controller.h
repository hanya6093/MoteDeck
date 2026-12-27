#pragma once

#include <memory>
#include <optional>

#include <QColor>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QStringList>

#include "ui/style_source.h"

class QApplication;
class QFrame;
class QLineEdit;
class QPalette;
class QPushButton;
class QWidget;

namespace motedeck::ui {

enum class Theme { QtDefault, Light, Dark };
enum class ThemeOutcome { Applied, Unchanged, KeptPrevious, KeptDefault };

struct ThemeResult
{
    int requestedMode = 0;
    Theme effective = Theme::QtDefault;
    ThemeOutcome outcome = ThemeOutcome::Unchanged;
    std::optional<StyleId> failedStyle;
    std::optional<resources::ResourceError> error;
};

bool isDarkWindow(double r, double g, double b);

class ThemeController final : public QObject
{
public:
    ThemeController(QApplication& app, std::unique_ptr<StyleSource> source,
        resources::ResourceObserver* observer = nullptr);
    ~ThemeController() override;

    ThemeResult applyMode(std::optional<int> mode);
    ThemeResult current() const { return result_; }
    void systemWindowChanged(QColor color);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool readStyle(StyleId id, QString& text);
    void report(StyleId id, resources::ResourceResult result,
        std::optional<resources::ResourceError> error = std::nullopt) const;
    void applicationPaletteChanged(const QPalette& palette);
    void initializeFonts();
    void syncTitleFont(QWidget& widget);
    void syncPlaceholder(QLineEdit& edit);
    void queuePlaceholder(QLineEdit& edit);
    void syncQueuedPlaceholders();
    void clearFocusRing();
    void queueFocusRingUpdate();
    void refreshFocusRing();

    QApplication& app_;
    std::unique_ptr<StyleSource> source_;
    resources::ResourceObserver* observer_;
    QColor systemWindow_;
    ThemeResult result_;
    QStringList titleFamilies_;
    QList<QPointer<QLineEdit>> queuedPlaceholders_;
    QPointer<QPushButton> ringButton_;
    QPointer<QFrame> focusRing_;
    bool ringUpdatePending_ = false;
    bool updatingRing_ = false;
    bool applying_ = false;
    bool syncingPlaceholder_ = false;
};

} // namespace motedeck::ui
