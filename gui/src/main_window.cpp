#include "main_window.hpp"

#include "capture_worker.hpp"
#include "hex_view.hpp"
#include "language.hpp"
#include "packet_detail_model.hpp"
#include "packet_table_model.hpp"

#include "husmo/version.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QEvent>
#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTableView>
#include <QThread>
#include <QToolBar>
#include <QTreeView>

#include <string_view>
#include <utility>
#include <vector>

namespace husmo::gui {

namespace {

const QString interface_setting = QStringLiteral("capture/interface");

[[nodiscard]] QString to_qstring(const std::string& text) {
    return QString::fromStdString(text);
}

[[nodiscard]] QString display_name(const capture::InterfaceInfo& info) {
    if (!info.friendly_name.empty()) {
        return to_qstring(info.friendly_name);
    }
    return to_qstring(info.description.empty() ? info.name : info.description);
}

}  // namespace

MainWindow::MainWindow(LanguageSwitcher& languages, QWidget* parent)
    : QMainWindow(parent), languages_(languages) {
    resize(1150, 680);
    model_ = new PacketTableModel(this);
    model_->setLanguage(languages_.current());
    detail_ = new PacketDetailModel(this);

    createActions();
    createMenus();
    createToolBar();
    createViews();
    statusLabel_ = new QLabel(this);
    statusBar()->addWidget(statusLabel_, 1);

    retranslateUi();
    refreshInterfaces();
    setState(State::Idle);
}

MainWindow::~MainWindow() {
    stopAndWait();
}

void MainWindow::createActions() {
    const QStyle* style = this->style();

    quitAction_ = new QAction(this);
    quitAction_->setShortcut(QKeySequence::Quit);
    connect(quitAction_, &QAction::triggered, this, &QWidget::close);

    refreshAction_ = new QAction(style->standardIcon(QStyle::SP_BrowserReload), {}, this);
    connect(refreshAction_, &QAction::triggered, this, &MainWindow::refreshInterfaces);

    startAction_ = new QAction(style->standardIcon(QStyle::SP_MediaPlay), {}, this);
    startAction_->setShortcut(Qt::Key_F5);
    connect(startAction_, &QAction::triggered, this, &MainWindow::startCapture);

    stopAction_ = new QAction(style->standardIcon(QStyle::SP_MediaStop), {}, this);
    stopAction_->setShortcut(Qt::Key_F6);
    connect(stopAction_, &QAction::triggered, this, &MainWindow::stopCapture);

    clearAction_ = new QAction(style->standardIcon(QStyle::SP_DialogResetButton), {}, this);
    connect(clearAction_, &QAction::triggered, this, &MainWindow::clearPackets);

    aboutAction_ = new QAction(this);
    connect(aboutAction_, &QAction::triggered, this, &MainWindow::showAbout);

    // Each language is named in itself, so it is recognizable whatever the
    // current language is; these texts are deliberately not translated.
    auto* languageGroup = new QActionGroup(this);
    englishAction_ = new QAction(QStringLiteral("English"), languageGroup);
    spanishAction_ = new QAction(QStringLiteral("Español"), languageGroup);
    for (QAction* action : {englishAction_, spanishAction_}) {
        action->setCheckable(true);
    }
    (languages_.current() == Language::Spanish ? spanishAction_ : englishAction_)->setChecked(true);
    connect(englishAction_, &QAction::triggered, this, [this] { setLanguage(Language::English); });
    connect(spanishAction_, &QAction::triggered, this, [this] { setLanguage(Language::Spanish); });
}

void MainWindow::createMenus() {
    fileMenu_ = menuBar()->addMenu(QString());
    fileMenu_->addAction(quitAction_);

    captureMenu_ = menuBar()->addMenu(QString());
    captureMenu_->addAction(startAction_);
    captureMenu_->addAction(stopAction_);
    captureMenu_->addSeparator();
    captureMenu_->addAction(clearAction_);
    captureMenu_->addAction(refreshAction_);

    languageMenu_ = menuBar()->addMenu(QString());
    languageMenu_->addAction(englishAction_);
    languageMenu_->addAction(spanishAction_);

    helpMenu_ = menuBar()->addMenu(QString());
    helpMenu_->addAction(aboutAction_);
}

void MainWindow::createToolBar() {
    toolBar_ = addToolBar(QString());
    toolBar_->setObjectName(QStringLiteral("mainToolBar"));
    toolBar_->setMovable(false);
    toolBar_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    interfaceLabel_ = new QLabel(this);
    interfaces_ = new QComboBox(this);
    interfaces_->setMinimumContentsLength(40);
    interfaces_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    interfaceLabel_->setBuddy(interfaces_);

    toolBar_->addWidget(interfaceLabel_);
    toolBar_->addWidget(interfaces_);
    toolBar_->addAction(refreshAction_);
    toolBar_->addSeparator();
    toolBar_->addAction(startAction_);
    toolBar_->addAction(stopAction_);
    toolBar_->addAction(clearAction_);
}

void MainWindow::createViews() {
    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->setWordWrap(false);
    table_->verticalHeader()->hide();
    // Fixed row height lets the view skip measuring every row.
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table_->verticalHeader()->setDefaultSectionSize(table_->fontMetrics().height() + 6);

    QHeaderView* header = table_->horizontalHeader();
    header->setHighlightSections(false);
    header->setStretchLastSection(true);
    const int character = table_->fontMetrics().horizontalAdvance(QLatin1Char('0'));
    const std::pair<int, int> widths[] = {
        {PacketTableModel::Number, 8},   {PacketTableModel::Time, 17},
        {PacketTableModel::Protocol, 10}, {PacketTableModel::Source, 23},
        {PacketTableModel::Destination, 23}, {PacketTableModel::Length, 8},
    };
    for (const auto& [column, characters] : widths) {
        header->resizeSection(column, characters * character);
    }

    // Per-layer tree of the selected packet.
    detailView_ = new QTreeView(this);
    detailView_->setModel(detail_);
    detailView_->setHeaderHidden(true);
    detailView_->setUniformRowHeights(true);
    detailView_->setEditTriggers(QAbstractItemView::NoEditTriggers);

    hexView_ = new HexView(this);

    // Packets on top, then the selected packet's layers, then its bytes.
    auto* splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(table_);
    splitter->addWidget(detailView_);
    splitter->addWidget(hexView_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setStretchFactor(2, 2);
    splitter->setChildrenCollapsible(false);
    setCentralWidget(splitter);

    connect(table_->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            &MainWindow::showPacket);
    connect(detailView_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            &MainWindow::highlightField);
    // Clearing the table (or starting a new capture) leaves nothing to show.
    connect(model_, &QAbstractItemModel::modelReset, this, &MainWindow::clearDetail);
}

void MainWindow::showPacket(const QModelIndex& current) {
    const PacketRecord* record = current.isValid() ? model_->record(current.row()) : nullptr;
    if (record == nullptr) {
        clearDetail();
        return;
    }
    detail_->setPacket(record->data, languages_.current());
    hexView_->setData(record->data);
}

void MainWindow::highlightField(const QModelIndex& current) {
    if (!current.isValid()) {
        hexView_->highlight(0, 0);
        return;
    }
    hexView_->highlight(current.data(PacketDetailModel::ByteOffsetRole).toULongLong(),
                        current.data(PacketDetailModel::ByteLengthRole).toULongLong());
}

void MainWindow::clearDetail() {
    detail_->clearPacket();
    hexView_->clearData();
}

void MainWindow::retranslateUi() {
    setWindowTitle(tr("husmo - packet analyzer"));
    fileMenu_->setTitle(tr("&File"));
    captureMenu_->setTitle(tr("&Capture"));
    languageMenu_->setTitle(tr("&Language"));
    helpMenu_->setTitle(tr("&Help"));
    toolBar_->setWindowTitle(tr("Capture"));

    quitAction_->setText(tr("&Quit"));
    refreshAction_->setText(tr("&Refresh interfaces"));
    refreshAction_->setToolTip(tr("Refresh the list of network interfaces"));
    startAction_->setText(tr("&Start"));
    startAction_->setToolTip(tr("Start capturing on the selected interface (F5)"));
    stopAction_->setText(tr("S&top"));
    stopAction_->setToolTip(tr("Stop the capture (F6)"));
    clearAction_->setText(tr("C&lear"));
    clearAction_->setToolTip(tr("Remove all packets from the table"));
    aboutAction_->setText(tr("&About husmo"));
    interfaceLabel_->setText(tr("&Interface:"));

    // Shown only while the interface list is empty.
    interfaces_->setPlaceholderText(tr("No interfaces available"));
    updateStatus();
}

void MainWindow::setLanguage(Language language) {
    if (language == languages_.current()) {
        return;
    }
    // Qt-side texts retranslate through QEvent::LanguageChange; packet texts
    // come from husmo's core and are rebuilt by the model.
    languages_.apply(language);
    model_->setLanguage(language);

    // Rebuilding the tree collapses it; reopen the layers that were open.
    std::vector<int> expanded;
    for (int row = 0; row < detail_->rowCount(); ++row) {
        if (detailView_->isExpanded(detail_->index(row, 0))) {
            expanded.push_back(row);
        }
    }
    detail_->setLanguage(language);
    for (const int row : expanded) {
        detailView_->expand(detail_->index(row, 0));
    }
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    stopAndWait();
    event->accept();
}

void MainWindow::refreshInterfaces() {
    const QString previous = interfaces_->currentData().toString();
    const QString saved = QSettings().value(interface_setting).toString();
    interfaces_->clear();
    interfacesProblem_.reset();

    const auto list = capture::list_interfaces();
    if (!list) {
        interfacesProblem_ = list.error();
    } else {
        for (const capture::InterfaceInfo& info : *list) {
            QString label = display_name(info);
            if (!info.ipv4_addresses.empty()) {
                label += QStringLiteral("  (%1)").arg(to_qstring(info.ipv4_addresses.front()));
            }
            const QString device = to_qstring(info.name);
            interfaces_->addItem(label, device);
            interfaces_->setItemData(interfaces_->count() - 1,
                                     QStringLiteral("%1\n%2").arg(to_qstring(info.description), device),
                                     Qt::ToolTipRole);
        }
    }

    // Keep the current choice, else the one used last time.
    for (const QString& wanted : {previous, saved}) {
        if (const int index = interfaces_->findData(wanted); !wanted.isEmpty() && index >= 0) {
            interfaces_->setCurrentIndex(index);
            break;
        }
    }
    retranslateUi();
    setState(state_);
}

void MainWindow::startCapture() {
    if (state_ != State::Idle || interfaces_->currentIndex() < 0) {
        return;
    }
    const QString device = interfaces_->currentData().toString();
    QSettings().setValue(interface_setting, device);
    captureInterface_ = interfaces_->currentText();
    model_->clear();

    captureThread_ = new QThread(this);
    auto* worker = new CaptureWorker(device.toStdString());
    worker->moveToThread(captureThread_);
    worker_ = worker;

    connect(captureThread_, &QThread::started, worker, &CaptureWorker::run);
    // Direct: QThread::quit is thread-safe, and a queued call would deadlock
    // when the GUI thread is blocked in stopAndWait().
    connect(worker, &CaptureWorker::finished, captureThread_, &QThread::quit,
            Qt::DirectConnection);
    connect(captureThread_, &QThread::finished, worker, &QObject::deleteLater);
    connect(captureThread_, &QThread::finished, captureThread_, &QObject::deleteLater);
    connect(captureThread_, &QThread::finished, this, &MainWindow::onCaptureFinished);

    connect(worker, &CaptureWorker::started, this, &MainWindow::onCaptureStarted);
    connect(worker, &CaptureWorker::packetsCaptured, this, &MainWindow::onPacketsCaptured);
    connect(worker, &CaptureWorker::failed, this, &MainWindow::onCaptureFailed);

    setState(State::Starting);
    captureThread_->start();
}

void MainWindow::stopCapture() {
    if (worker_ && (state_ == State::Starting || state_ == State::Capturing)) {
        worker_->requestStop();
        setState(State::Stopping);
    }
}

void MainWindow::clearPackets() {
    model_->clear();
    updateStatus();
}

void MainWindow::showAbout() {
    const std::string_view version = husmo::version();
    QMessageBox::about(
        this, tr("About husmo"),
        tr("<h3>husmo %1</h3><p>A simple packet analyzer.</p>"
           "<p>Captures with Npcap and decodes Ethernet, IPv4, TCP, UDP and ICMP.</p>"
           "<p>MIT License.</p>")
            .arg(QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size()))));
}

void MainWindow::onCaptureStarted() {
    if (state_ == State::Starting) {
        setState(State::Capturing);
    }
}

void MainWindow::onPacketsCaptured(std::vector<husmo::PacketRecord> packets) {
    // Follow new packets only if the user is looking at the end of the table.
    const QScrollBar* scroll = table_->verticalScrollBar();
    const bool follow = scroll->value() == scroll->maximum();
    model_->append(std::move(packets));
    if (follow) {
        table_->scrollToBottom();
    }
    updateStatus();
}

void MainWindow::onCaptureFailed(const husmo::capture::CaptureError& error) {
    QMessageBox::warning(this, tr("Capture"), errorMessage(error));
}

void MainWindow::onCaptureFinished() {
    captureThread_ = nullptr;
    setState(State::Idle);
}

void MainWindow::setState(State state) {
    state_ = state;
    const bool idle = state == State::Idle;
    const bool running = state == State::Starting || state == State::Capturing;
    startAction_->setEnabled(idle && interfaces_->count() > 0);
    stopAction_->setEnabled(running);
    refreshAction_->setEnabled(idle);
    interfaces_->setEnabled(idle && interfaces_->count() > 0);
    updateStatus();
}

void MainWindow::updateStatus() {
    QString state;
    switch (state_) {
    case State::Idle:
        state = interfacesProblem_ ? errorMessage(*interfacesProblem_) : tr("Ready");
        break;
    case State::Starting: state = tr("Opening %1...").arg(captureInterface_); break;
    case State::Capturing: state = tr("Capturing on %1").arg(captureInterface_); break;
    case State::Stopping: state = tr("Stopping..."); break;
    }
    statusLabel_->setText(tr("%1  ·  Packets: %2  ·  Malformed: %3")
                              .arg(state)
                              .arg(model_->rowCount())
                              .arg(model_->malformedCount()));
}

void MainWindow::stopAndWait() {
    if (!captureThread_) {
        return;
    }
    if (worker_) {
        worker_->requestStop();
    }
    captureThread_->wait();
}

QString MainWindow::errorMessage(const capture::CaptureError& error) const {
    const QString detail = to_qstring(error.detail);
    switch (error.kind) {
    case capture::CaptureErrorKind::NpcapNotFound:
        return tr("Npcap is not installed. Install it from https://npcap.com to capture traffic.");
    case capture::CaptureErrorKind::ListFailed:
        return tr("Cannot list the network interfaces: %1").arg(detail);
    case capture::CaptureErrorKind::OpenFailed:
        return tr("Cannot capture on %1: %2").arg(captureInterface_, detail);
    case capture::CaptureErrorKind::NotEthernet:
        return tr("%1 is not an Ethernet interface. It is not supported yet.")
            .arg(captureInterface_);
    case capture::CaptureErrorKind::ReadFailed:
        return tr("Capture error: %1").arg(detail);
    }
    return detail;
}

}  // namespace husmo::gui
