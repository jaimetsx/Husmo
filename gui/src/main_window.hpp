#pragma once

#include "husmo/capture.hpp"
#include "husmo/i18n.hpp"
#include "husmo/packet.hpp"

#include <QMainWindow>
#include <QPointer>

#include <optional>
#include <vector>

class QAction;
class QComboBox;
class QLabel;
class QMenu;
class QTableView;
class QThread;
class QToolBar;
class QTreeView;

namespace husmo::gui {

class CaptureWorker;
class HexView;
class LanguageSwitcher;
class PacketDetailModel;
class PacketTableModel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    // `languages` must outlive the window.
    explicit MainWindow(LanguageSwitcher& languages, QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private slots:
    void refreshInterfaces();
    void startCapture();
    void stopCapture();
    void clearPackets();
    void showAbout();
    void showPacket(const QModelIndex& current);
    void highlightField(const QModelIndex& current);

    void onCaptureStarted();
    void onPacketsCaptured(std::vector<husmo::PacketRecord> packets);
    void onCaptureFailed(const husmo::capture::CaptureError& error);
    void onCaptureFinished();

private:
    enum class State { Idle, Starting, Capturing, Stopping };

    void createActions();
    void createMenus();
    void createToolBar();
    void createViews();
    void clearDetail();
    void retranslateUi();
    void setLanguage(Language language);
    void setState(State state);
    void updateStatus();
    void stopAndWait();
    [[nodiscard]] QString errorMessage(const capture::CaptureError& error) const;

    LanguageSwitcher& languages_;
    PacketTableModel* model_ = nullptr;
    QTableView* table_ = nullptr;
    PacketDetailModel* detail_ = nullptr;
    QTreeView* detailView_ = nullptr;
    HexView* hexView_ = nullptr;
    QComboBox* interfaces_ = nullptr;
    QLabel* interfaceLabel_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QToolBar* toolBar_ = nullptr;

    QMenu* fileMenu_ = nullptr;
    QMenu* captureMenu_ = nullptr;
    QMenu* languageMenu_ = nullptr;
    QMenu* helpMenu_ = nullptr;
    QAction* englishAction_ = nullptr;
    QAction* spanishAction_ = nullptr;
    QAction* quitAction_ = nullptr;
    QAction* refreshAction_ = nullptr;
    QAction* startAction_ = nullptr;
    QAction* stopAction_ = nullptr;
    QAction* clearAction_ = nullptr;
    QAction* aboutAction_ = nullptr;

    // QPointer: both objects delete themselves when the capture thread ends.
    QPointer<QThread> captureThread_;
    QPointer<CaptureWorker> worker_;
    QString captureInterface_;  // display name of the interface being captured
    // Why the interface list could not be loaded. Kept untranslated so the
    // message follows language changes.
    std::optional<capture::CaptureError> interfacesProblem_;
    State state_ = State::Idle;
};

}  // namespace husmo::gui
