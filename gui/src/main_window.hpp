#pragma once

#include "husmo/capture.hpp"
#include "husmo/i18n.hpp"
#include "husmo/packet.hpp"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointer>
#include <QStringList>

#include <cstddef>
#include <optional>
#include <vector>

class QAction;
class QLabel;
class QMenu;
class QSplitter;
class QStackedWidget;
class QTableView;
class QThread;
class QTimer;
class QToolBar;
class QTreeView;

namespace husmo::gui {

class CaptureWorker;
class FilterBar;
class HexView;
class LanguageSwitcher;
class PacketDetailModel;
class PacketTableModel;
class StartPage;

// The main window has two pages: the start page, where interfaces are chosen,
// and the packet view, shown from the first capture on. A filter bar above
// both holds the BPF capture filter.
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
    void showStartPage();
    void showAbout();
    void showPacket(const QModelIndex& current);
    void highlightField(const QModelIndex& current);
    void updateColorScheme();

    void onCaptureStarted();
    void onPacketsCaptured(std::vector<husmo::PacketRecord> packets);
    void onInterfaceFailed(std::size_t index, const husmo::capture::CaptureError& error);
    void onCaptureFinished();

private:
    enum class State { Idle, Starting, Capturing, Stopping };

    void createActions();
    void createMenus();
    void createToolBar();
    void createViews();
    void createStatusBar();
    [[nodiscard]] QWidget* createPane(QLabel*& title, QWidget* content);
    void clearDetail();
    void retranslateUi();
    void setLanguage(Language language);
    void setState(State state);
    void updateStatus();
    void stopAndWait();
    void restoreSettings();
    void saveSettings() const;
    [[nodiscard]] QString errorMessage(const capture::CaptureError& error,
                                       const QString& interface) const;

    LanguageSwitcher& languages_;
    PacketTableModel* model_ = nullptr;
    PacketDetailModel* detail_ = nullptr;

    FilterBar* filterBar_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    StartPage* startPage_ = nullptr;
    QWidget* packetPage_ = nullptr;
    QSplitter* mainSplitter_ = nullptr;    // packet table above, details below
    QSplitter* detailSplitter_ = nullptr;  // layers left, bytes right
    QTableView* table_ = nullptr;
    QTreeView* detailView_ = nullptr;
    HexView* hexView_ = nullptr;
    QLabel* packetsTitle_ = nullptr;
    QLabel* detailTitle_ = nullptr;
    QLabel* bytesTitle_ = nullptr;
    QToolBar* toolBar_ = nullptr;

    QLabel* stateLabel_ = nullptr;
    QLabel* interfacesLabel_ = nullptr;
    QLabel* packetsLabel_ = nullptr;
    QLabel* elapsedLabel_ = nullptr;
    QTimer* clock_ = nullptr;
    QElapsedTimer elapsed_;     // valid from the first capture on
    qint64 finalElapsedMs_ = 0;  // duration of the last finished capture

    QMenu* fileMenu_ = nullptr;
    QMenu* captureMenu_ = nullptr;
    QMenu* viewMenu_ = nullptr;
    QMenu* languageMenu_ = nullptr;
    QMenu* helpMenu_ = nullptr;
    QAction* englishAction_ = nullptr;
    QAction* spanishAction_ = nullptr;
    QAction* quitAction_ = nullptr;
    QAction* interfacesAction_ = nullptr;
    QAction* refreshAction_ = nullptr;
    QAction* startAction_ = nullptr;
    QAction* stopAction_ = nullptr;
    QAction* clearAction_ = nullptr;
    QAction* filterAction_ = nullptr;
    QAction* aboutAction_ = nullptr;

    // QPointer: both objects delete themselves when the capture thread ends.
    QPointer<QThread> captureThread_;
    QPointer<CaptureWorker> worker_;
    // Display names of the interfaces of the current or last capture, indexed
    // like the worker's device list.
    QStringList captureNames_;
    std::vector<bool> captureFailed_;  // per interface of the capture
    // Why the interface list could not be loaded. Kept untranslated so the
    // message follows language changes.
    std::optional<capture::CaptureError> interfacesProblem_;
    State state_ = State::Idle;
};

}  // namespace husmo::gui
