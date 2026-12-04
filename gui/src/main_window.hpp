#pragma once

#include <QMainWindow>

namespace husmo::gui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
};

}  // namespace husmo::gui
