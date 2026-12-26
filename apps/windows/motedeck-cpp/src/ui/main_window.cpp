#include "ui/main_window.h"

namespace motedeck::ui {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent, Qt::Window | Qt::FramelessWindowHint)
{
    setFixedSize(880, 660);
}

} // namespace motedeck::ui
