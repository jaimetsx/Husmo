#include "main_window.hpp"

namespace husmo::gui {

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("husmo"));
    resize(1100, 650);
}

}  // namespace husmo::gui
