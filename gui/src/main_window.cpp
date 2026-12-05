#include "main_window.hpp"

#include "capture_worker.hpp"
#include "detail_delegate.hpp"
#include "elapsed_time.hpp"
#include "filter_bar.hpp"
#include "hex_view.hpp"
#include "icons.hpp"
#include "language.hpp"
#include "packet_detail_model.hpp"
#include "packet_table_model.hpp"
#include "start_page.hpp"
#include "theme.hpp"

#include "husmo/version.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QEvent>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyleHints>
#include <QTableView>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>
#include <QVBoxLayout>

#include <chrono>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace husmo::gui {

namespace {

const QString interfaces_setting = QStringLiteral("capture/interfaces");
const QString legacy_interface_setting = QStringLiteral("capture/interface");  // v0.2-v0.3
const QString filter_setting = QStringLiteral("capture/filter");
const QString geometry_setting = QStringLiteral("window/geometry");
const QString main_splitter_setting = QStringLiteral("window/mainSplitter");
const QString detail_splitter_setting = QStringLiteral("window/detailSplitter");

[[nodiscard]] QString to_qstring(const std::string& text) {
    return QString::fromStdString(text);
}

// A colored dot followed by `text`, for the status bar.
[[nodiscard]] QString status_with_dot(unsigned color, const QString& text) {
    return QStringLiteral("<span style=\"color:#%1\">●</span>&nbsp;%2")
        .arg(color, 6, 16, QLatin1Char('0'))
        .arg(text.toHtmlEscaped());
}

// The interfaces worth preselecting on a first start: real adapters with an
// IPv4 address, which is where a beginner's traffic is.
[[nodiscard]] QStringList default_selection(const std::vector<capture::InterfaceInfo>& interfaces) {
    QStringList devices;
    for (const capture::InterfaceInfo& info : interfaces) {
        if (!info.loopback && !info.ipv4_addresses.empty()) {
            devices.append(to_qstring(info.name));
        }
    }
    return devices;
}

}  // namespace

MainWindow::MainWindow(LanguageSwitcher& languages, QWidget* parent)
    : QMainWindow(parent), languages_(languages) {
    resize(1200, 760);
    model_ = new PacketTableModel(this);
    model_->setLanguage(languages_.current());
    model_->setColorScheme(currentColorScheme());
    detail_ = new PacketDetailModel(this);

    createActions();
    createMenus();
    createToolBar();
    createViews();
    createStatusBar();

    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
            &MainWindow::updateColorScheme);

    retranslateUi();
    updateColorScheme();
    refreshInterfaces();
    restoreSettings();
    setState(State::Idle);
}

MainWindow::~MainWindow() {
    stopAndWait();
}

void MainWindow::createActions() {
    quitAction_ = new QAction(this);
    quitAction_->setShortcut(QKeySequence::Quit);
    connect(quitAction_, &QAction::triggered, this, &QWidget::close);

    interfacesAction_ = new QAction(icon(IconName::Interfaces), {}, this);
    interfacesAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    connect(interfacesAction_, &QAction::triggered, this, &MainWindow::showStartPage);

    refreshAction_ = new QAction(icon(IconName::Refresh), {}, this);
    connect(refreshAction_, &QAction::triggered, this, &MainWindow::refreshInterfaces);

    startAction_ = new QAction(icon(IconName::Start), {}, this);
    startAction_->setShortcut(Qt::Key_F5);
    connect(startAction_, &QAction::triggered, this, &MainWindow::startCapture);

    stopAction_ = new QAction(icon(IconName::Stop), {}, this);
    stopAction_->setShortcut(Qt::Key_F6);
    connect(stopAction_, &QAction::triggered, this, &MainWindow::stopCapture);

    clearAction_ = new QAction(icon(IconName::Clear), {}, this);
    connect(clearAction_, &QAction::triggered, this, &MainWindow::clearPackets);

    filterAction_ = new QAction(icon(IconName::Filter), {}, this);
    filterAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L));
    connect(filterAction_, &QAction::triggered, this, [this] { filterBar_->focusEditor(); });

    aboutAction_ = new QAction(icon(IconName::App), {}, this);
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

    viewMenu_ = menuBar()->addMenu(QString());
    viewMenu_->addAction(interfacesAction_);
    viewMenu_->addAction(filterAction_);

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
    toolBar_->setIconSize({20, 20});
    toolBar_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    toolBar_->addAction(interfacesAction_);
    toolBar_->addSeparator();
    toolBar_->addAction(startAction_);
    toolBar_->addAction(stopAction_);
    toolBar_->addSeparator();
    toolBar_->addAction(clearAction_);
}

QWidget* MainWindow::createPane(QLabel*& title, QWidget* content) {
    title = new QLabel(this);
    title->setObjectName(QStringLiteral("paneTitle"));
    title->setForegroundRole(QPalette::PlaceholderText);

    auto* pane = new QWidget(this);
    auto* layout = new QVBoxLayout(pane);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(title);
    layout->addWidget(content, 1);
    return pane;
}

void MainWindow::createViews() {
    filterBar_ = new FilterBar(this);
    connect(filterBar_, &FilterBar::submitted, this, &MainWindow::startCapture);

    startPage_ = new StartPage(this);
    connect(startPage_, &StartPage::startRequested, this, &MainWindow::startCapture);
    connect(startPage_, &StartPage::refreshRequested, this, &MainWindow::refreshInterfaces);
    connect(startPage_, &StartPage::selectionChanged, this, [this] { setState(state_); });

    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setShowGrid(false);
    table_->setWordWrap(false);
    table_->setFrameShape(QFrame::NoFrame);
    // Also the size of the protocol color swatch.
    table_->setIconSize({9, 9});
    table_->verticalHeader()->hide();
    // Fixed row height lets the view skip measuring every row.
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table_->verticalHeader()->setDefaultSectionSize(table_->fontMetrics().height() + 8);

    QHeaderView* header = table_->horizontalHeader();
    header->setHighlightSections(false);
    header->setStretchLastSection(true);
    header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    const int character = table_->fontMetrics().horizontalAdvance(QLatin1Char('0'));
    const std::pair<int, int> widths[] = {
        {PacketTableModel::Number, 8},       {PacketTableModel::Time, 17},
        {PacketTableModel::Interface, 16},   {PacketTableModel::Protocol, 11},
        {PacketTableModel::Source, 23},      {PacketTableModel::Destination, 23},
        {PacketTableModel::Length, 8},
    };
    for (const auto& [column, characters] : widths) {
        header->resizeSection(column, characters * character);
    }
    table_->setColumnHidden(PacketTableModel::Interface, true);

    // Per-layer tree of the selected packet.
    detailView_ = new QTreeView(this);
    detailView_->setModel(detail_);
    detailView_->setItemDelegate(new DetailDelegate(detailView_));
    detailView_->setHeaderHidden(true);
    detailView_->setUniformRowHeights(true);
    detailView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    detailView_->setFrameShape(QFrame::NoFrame);

    hexView_ = new HexView(this);
    hexView_->setFrameShape(QFrame::NoFrame);

    // Layers on the left, bytes on the right: both get the full height of
    // the lower half, which suits wide screens.
    detailSplitter_ = new QSplitter(Qt::Horizontal, this);
    detailSplitter_->addWidget(createPane(detailTitle_, detailView_));
    detailSplitter_->addWidget(createPane(bytesTitle_, hexView_));
    detailSplitter_->setChildrenCollapsible(false);
    detailSplitter_->setStretchFactor(0, 1);
    detailSplitter_->setStretchFactor(1, 1);

    mainSplitter_ = new QSplitter(Qt::Vertical, this);
    mainSplitter_->addWidget(createPane(packetsTitle_, table_));
    mainSplitter_->addWidget(detailSplitter_);
    mainSplitter_->setChildrenCollapsible(false);
    mainSplitter_->setStretchFactor(0, 3);
    mainSplitter_->setStretchFactor(1, 2);
    packetPage_ = mainSplitter_;

    pages_ = new QStackedWidget(this);
    pages_->addWidget(startPage_);
    pages_->addWidget(packetPage_);

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(filterBar_);
    layout->addWidget(pages_, 1);
    setCentralWidget(central);

    connect(table_->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            &MainWindow::showPacket);
    connect(detailView_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            &MainWindow::highlightField);
    // Clearing the table (or starting a new capture) leaves nothing to show.
    connect(model_, &QAbstractItemModel::modelReset, this, &MainWindow::clearDetail);
}

void MainWindow::createStatusBar() {
    stateLabel_ = new QLabel(this);
    stateLabel_->setTextFormat(Qt::RichText);
    interfacesLabel_ = new QLabel(this);
    packetsLabel_ = new QLabel(this);
    elapsedLabel_ = new QLabel(this);
    elapsedLabel_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    statusBar()->addWidget(stateLabel_);
    statusBar()->addWidget(interfacesLabel_, 1);
    statusBar()->addPermanentWidget(packetsLabel_);
    statusBar()->addPermanentWidget(elapsedLabel_);

    clock_ = new QTimer(this);
    clock_->setInterval(1000);
    connect(clock_, &QTimer::timeout, this, &MainWindow::updateStatus);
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

void MainWindow::updateColorScheme() {
    model_->setColorScheme(currentColorScheme());
    refreshStyleSheet();
    // Keep the selected packet and field as visible when the view loses
    // focus: by default an inactive selection is barely distinguishable from
    // the row tints, especially in dark mode.
    for (QAbstractItemView* view : {static_cast<QAbstractItemView*>(table_),
                                    static_cast<QAbstractItemView*>(detailView_)}) {
        QPalette palette = QGuiApplication::palette();
        for (const QPalette::ColorRole role : {QPalette::Highlight, QPalette::HighlightedText}) {
            palette.setColor(QPalette::Inactive, role, palette.color(QPalette::Active, role));
        }
        view->setPalette(palette);
    }
}

void MainWindow::retranslateUi() {
    setWindowTitle(tr("husmo - packet analyzer"));
    fileMenu_->setTitle(tr("&File"));
    captureMenu_->setTitle(tr("&Capture"));
    viewMenu_->setTitle(tr("&View"));
    languageMenu_->setTitle(tr("&Language"));
    helpMenu_->setTitle(tr("&Help"));
    toolBar_->setWindowTitle(tr("Capture"));

    quitAction_->setText(tr("&Quit"));
    interfacesAction_->setText(tr("&Interfaces"));
    interfacesAction_->setToolTip(tr("Choose the interfaces to capture on (Ctrl+I)"));
    refreshAction_->setText(tr("&Refresh interfaces"));
    refreshAction_->setToolTip(tr("Refresh the list of network interfaces"));
    startAction_->setText(tr("&Start"));
    startAction_->setToolTip(tr("Start capturing on the selected interfaces (F5)"));
    stopAction_->setText(tr("S&top"));
    stopAction_->setToolTip(tr("Stop the capture (F6)"));
    clearAction_->setText(tr("C&lear"));
    clearAction_->setToolTip(tr("Remove all packets from the table"));
    filterAction_->setText(tr("Capture &filter"));
    filterAction_->setToolTip(tr("Edit the capture filter (Ctrl+L)"));
    aboutAction_->setText(tr("&About husmo"));

    packetsTitle_->setText(tr("Packets"));
    detailTitle_->setText(tr("Layers"));
    bytesTitle_->setText(tr("Bytes"));

    if (interfacesProblem_) {
        startPage_->setProblem(errorMessage(*interfacesProblem_, {}));
    }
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
    } else if (event->type() == QEvent::PaletteChange) {
        updateColorScheme();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveSettings();
    stopAndWait();
    event->accept();
}

void MainWindow::restoreSettings() {
    const QSettings settings;
    restoreGeometry(settings.value(geometry_setting).toByteArray());
    mainSplitter_->restoreState(settings.value(main_splitter_setting).toByteArray());
    detailSplitter_->restoreState(settings.value(detail_splitter_setting).toByteArray());
    filterBar_->setText(settings.value(filter_setting).toString());

    if (settings.contains(interfaces_setting)) {
        startPage_->setSelectedDevices(settings.value(interfaces_setting).toStringList());
    } else if (settings.contains(legacy_interface_setting)) {
        startPage_->setSelectedDevices({settings.value(legacy_interface_setting).toString()});
    } else if (const auto list = capture::list_interfaces()) {
        startPage_->setSelectedDevices(default_selection(*list));
    }
}

void MainWindow::saveSettings() const {
    QSettings settings;
    settings.setValue(geometry_setting, saveGeometry());
    settings.setValue(main_splitter_setting, mainSplitter_->saveState());
    settings.setValue(detail_splitter_setting, detailSplitter_->saveState());
    settings.setValue(filter_setting, filterBar_->text());
    settings.setValue(interfaces_setting, startPage_->selectedDevices());
    settings.remove(legacy_interface_setting);
}

void MainWindow::refreshInterfaces() {
    if (state_ != State::Idle) {
        return;
    }
    interfacesProblem_.reset();
    const auto list = capture::list_interfaces();
    if (list) {
        startPage_->setInterfaces(*list);
    } else {
        interfacesProblem_ = list.error();
        startPage_->setProblem(errorMessage(list.error(), {}));
    }
    setState(state_);
}

void MainWindow::showStartPage() {
    if (state_ == State::Idle) {
        pages_->setCurrentWidget(startPage_);
    }
}

void MainWindow::startCapture() {
    if (state_ != State::Idle) {
        return;
    }
    const QStringList devices = startPage_->selectedDevices();
    if (devices.isEmpty()) {
        showStartPage();
        return;
    }
    if (filterBar_->validateNow() == FilterBar::State::Invalid) {
        QMessageBox::warning(this, tr("Capture filter"),
                             tr("The capture filter is not valid:\n%1")
                                 .arg(filterBar_->errorText()));
        filterBar_->focusEditor();
        return;
    }
    saveSettings();

    captureNames_ = startPage_->selectedNames();
    captureFailed_.assign(static_cast<std::size_t>(captureNames_.size()), false);
    model_->clear();
    model_->setInterfaceNames(captureNames_);
    // The Interface column only says something when there is a choice.
    table_->setColumnHidden(PacketTableModel::Interface, captureNames_.size() < 2);
    pages_->setCurrentWidget(packetPage_);

    std::vector<std::string> deviceNames;
    for (const QString& device : devices) {
        deviceNames.push_back(device.toStdString());
    }
    captureThread_ = new QThread(this);
    auto* worker = new CaptureWorker(std::move(deviceNames), filterBar_->text().toStdString());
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
    connect(worker, &CaptureWorker::interfaceFailed, this, &MainWindow::onInterfaceFailed);

    clock_->stop();
    elapsed_.invalidate();
    finalElapsedMs_ = 0;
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
    QMessageBox about(this);
    about.setWindowTitle(tr("About husmo"));
    about.setIconPixmap(icon(IconName::App).pixmap(64, 64));
    about.setText(
        tr("<h3>husmo %1</h3><p>A simple packet analyzer.</p>"
           "<p>Captures with Npcap on one or more interfaces, with BPF capture filters, "
           "and decodes Ethernet, IPv4, TCP, UDP and ICMP.</p>"
           "<p>MIT License.</p>")
            .arg(QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size()))));
    about.exec();
}

void MainWindow::onCaptureStarted() {
    if (state_ == State::Starting) {
        elapsed_.start();
        clock_->start();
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

void MainWindow::onInterfaceFailed(std::size_t index,
                                   const husmo::capture::CaptureError& error) {
    if (index < captureFailed_.size()) {
        captureFailed_[index] = true;
    }
    updateStatus();
    QMessageBox::warning(this, tr("Capture"),
                         errorMessage(error, captureNames_.value(static_cast<qsizetype>(index))));
}

void MainWindow::onCaptureFinished() {
    captureThread_ = nullptr;
    if (clock_->isActive()) {
        finalElapsedMs_ = elapsed_.elapsed();
        clock_->stop();
    }
    setState(State::Idle);
}

void MainWindow::setState(State state) {
    state_ = state;
    const bool idle = state == State::Idle;
    const bool running = state == State::Starting || state == State::Capturing;
    const bool selection = !startPage_->selectedDevices().isEmpty();
    startAction_->setEnabled(idle && selection);
    stopAction_->setEnabled(running);
    refreshAction_->setEnabled(idle);
    interfacesAction_->setEnabled(idle);
    startPage_->setStartEnabled(idle);
    filterBar_->setEditable(idle);
    updateStatus();
}

void MainWindow::updateStatus() {
    QStringList active;
    for (qsizetype i = 0; i < captureNames_.size(); ++i) {
        const auto index = static_cast<std::size_t>(i);
        if (index >= captureFailed_.size() || !captureFailed_[index]) {
            active.append(captureNames_[i]);
        }
    }
    const QString names = active.join(QStringLiteral(", "));

    switch (state_) {
    case State::Idle:
        if (interfacesProblem_) {
            stateLabel_->setText(status_with_dot(error_color, tr("Npcap problem")));
        } else if (model_->rowCount() > 0 || elapsed_.isValid()) {
            stateLabel_->setText(status_with_dot(0x8a8f98, tr("Stopped")));
        } else {
            stateLabel_->setText(status_with_dot(0x8a8f98, tr("Ready")));
        }
        break;
    case State::Starting:
        stateLabel_->setText(status_with_dot(busy_color, tr("Opening...")));
        break;
    case State::Capturing:
        stateLabel_->setText(status_with_dot(ok_color, tr("Capturing")));
        break;
    case State::Stopping:
        stateLabel_->setText(status_with_dot(busy_color, tr("Stopping...")));
        break;
    }

    const bool showInterfaces = state_ != State::Idle || elapsed_.isValid();
    interfacesLabel_->setText(showInterfaces && !names.isEmpty()
                                  ? tr("Interfaces: %1").arg(names)
                                  : QString());
    packetsLabel_->setText(tr("Packets: %1  ·  Malformed: %2")
                               .arg(QLocale().toString(model_->rowCount()))
                               .arg(QLocale().toString(model_->malformedCount())));
    if (elapsed_.isValid()) {
        const qint64 ms = clock_->isActive() ? elapsed_.elapsed() : finalElapsedMs_;
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::milliseconds(ms));
        elapsedLabel_->setText(QStringLiteral("⏱ %1").arg(formatElapsed(seconds)));
        elapsedLabel_->setVisible(true);
    } else {
        elapsedLabel_->setVisible(false);
    }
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

QString MainWindow::errorMessage(const capture::CaptureError& error,
                                 const QString& interface) const {
    const QString detail = to_qstring(error.detail);
    switch (error.kind) {
    case capture::CaptureErrorKind::NpcapNotFound:
        return tr("Npcap is not installed. Install it from https://npcap.com to capture traffic.");
    case capture::CaptureErrorKind::ListFailed:
        return tr("Cannot list the network interfaces: %1").arg(detail);
    case capture::CaptureErrorKind::OpenFailed:
        return tr("Cannot capture on %1: %2").arg(interface, detail);
    case capture::CaptureErrorKind::NotEthernet:
        return tr("%1 is not an Ethernet interface. It is not supported yet.").arg(interface);
    case capture::CaptureErrorKind::ReadFailed:
        return tr("Capture error on %1: %2").arg(interface, detail);
    case capture::CaptureErrorKind::InvalidFilter:
        return tr("The capture filter is not valid:\n%1").arg(detail);
    }
    return detail;
}

}  // namespace husmo::gui
