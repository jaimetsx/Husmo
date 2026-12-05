#pragma once

#include "husmo/capture.hpp"

#include <QFrame>
#include <QStringList>
#include <QWidget>

#include <vector>

class QCheckBox;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace husmo::gui {

// One network interface on the start page. Clicking anywhere on it toggles
// whether it is selected for the next capture.
class InterfaceCard : public QFrame {
    Q_OBJECT

public:
    InterfaceCard(const capture::InterfaceInfo& info, QWidget* parent = nullptr);

    [[nodiscard]] QString device() const { return device_; }
    [[nodiscard]] QString displayName() const { return displayName_; }
    [[nodiscard]] bool isChecked() const;
    void setChecked(bool checked);
    void retranslateUi();

signals:
    void toggled();

protected:
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    void updateLook();

    QString device_;
    QString displayName_;
    bool loopback_ = false;
    QCheckBox* check_ = nullptr;
    QLabel* addresses_ = nullptr;
    QLabel* loopbackTag_ = nullptr;
    std::vector<QString> ipv4_;
};

// What husmo shows before the first capture: the interfaces to choose from
// and a big Start button.
class StartPage : public QWidget {
    Q_OBJECT

public:
    explicit StartPage(QWidget* parent = nullptr);

    // Replaces the cards, keeping the selection of devices still present.
    void setInterfaces(const std::vector<capture::InterfaceInfo>& interfaces);
    // Shown instead of the cards when the interfaces cannot be listed.
    void setProblem(const QString& problem);

    [[nodiscard]] QStringList selectedDevices() const;
    // Display names, in the same order as selectedDevices().
    [[nodiscard]] QStringList selectedNames() const;
    void setSelectedDevices(const QStringList& devices);

    void setStartEnabled(bool enabled);

signals:
    void selectionChanged();
    void startRequested();
    void refreshRequested();

protected:
    void changeEvent(QEvent* event) override;

private:
    void clearCards();
    void retranslateUi();
    void updateSummary();

    QLabel* title_ = nullptr;
    QLabel* subtitle_ = nullptr;
    QLabel* listTitle_ = nullptr;
    QPushButton* refresh_ = nullptr;
    QLabel* problem_ = nullptr;
    QVBoxLayout* cardsLayout_ = nullptr;
    QLabel* summary_ = nullptr;
    QPushButton* start_ = nullptr;
    std::vector<InterfaceCard*> cards_;  // owned by Qt through their parent
    bool startEnabled_ = true;
};

}  // namespace husmo::gui
