#include "start_page.hpp"

#include "icons.hpp"

#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QStyle>
#include <QVBoxLayout>

namespace husmo::gui {

namespace {

[[nodiscard]] QString to_qstring(const std::string& text) {
    return QString::fromStdString(text);
}

[[nodiscard]] QString display_name(const capture::InterfaceInfo& info) {
    if (!info.friendly_name.empty()) {
        return to_qstring(info.friendly_name);
    }
    return to_qstring(info.description.empty() ? info.name : info.description);
}

// Secondary text: the palette's placeholder color, dimmer than normal text in
// both light and dark mode.
void mute(QLabel* label) {
    label->setForegroundRole(QPalette::PlaceholderText);
}

[[nodiscard]] QLabel* make_tag(QWidget* parent) {
    auto* tag = new QLabel(parent);
    tag->setObjectName(QStringLiteral("tag"));
    return tag;
}

}  // namespace

InterfaceCard::InterfaceCard(const capture::InterfaceInfo& info, QWidget* parent)
    : QFrame(parent),
      device_(to_qstring(info.name)),
      displayName_(display_name(info)),
      loopback_(info.loopback) {
    setObjectName(QStringLiteral("interfaceCard"));
    setCursor(Qt::PointingHandCursor);
    for (const std::string& address : info.ipv4_addresses) {
        ipv4_.push_back(to_qstring(address));
    }

    check_ = new QCheckBox(this);
    check_->setCursor(Qt::PointingHandCursor);

    auto* iconLabel = new QLabel(this);
    iconLabel->setPixmap(icon(IconName::Interfaces).pixmap(28, 28));

    auto* name = new QLabel(displayName_, this);
    name->setObjectName(QStringLiteral("cardTitle"));
    name->setTextFormat(Qt::PlainText);

    // The adapter model; skipped when it is all there is to show.
    auto* description = new QLabel(this);
    description->setTextFormat(Qt::PlainText);
    if (!info.friendly_name.empty() && !info.description.empty()) {
        description->setText(to_qstring(info.description));
    } else {
        description->hide();
    }
    mute(description);

    addresses_ = new QLabel(this);
    addresses_->setTextFormat(Qt::PlainText);
    loopbackTag_ = make_tag(this);
    loopbackTag_->setVisible(loopback_);

    auto* tags = new QHBoxLayout;
    tags->setSpacing(6);
    tags->addWidget(addresses_);
    tags->addWidget(loopbackTag_);
    tags->addStretch();

    auto* text = new QVBoxLayout;
    text->setSpacing(2);
    text->addWidget(name);
    text->addWidget(description);
    text->addLayout(tags);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(12);
    layout->addWidget(check_);
    layout->addWidget(iconLabel);
    layout->addLayout(text, 1);

    setToolTip(device_);
    connect(check_, &QCheckBox::toggled, this, [this] {
        updateLook();
        emit toggled();
    });
    retranslateUi();
    updateLook();
}

bool InterfaceCard::isChecked() const {
    return check_->isChecked();
}

void InterfaceCard::setChecked(bool checked) {
    check_->setChecked(checked);
}

void InterfaceCard::retranslateUi() {
    if (ipv4_.empty()) {
        addresses_->setText(tr("No IPv4 address"));
        mute(addresses_);
    } else {
        QStringList addresses(ipv4_.begin(), ipv4_.end());
        addresses_->setText(addresses.join(QStringLiteral(", ")));
        addresses_->setForegroundRole(QPalette::WindowText);
    }
    loopbackTag_->setText(tr("loopback"));
}

void InterfaceCard::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        check_->toggle();
    }
    QFrame::mouseReleaseEvent(event);
}

void InterfaceCard::updateLook() {
    // The style sheet draws a thicker border around selected cards.
    setProperty("checked", isChecked());
    style()->unpolish(this);
    style()->polish(this);
}

StartPage::StartPage(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("startPage"));
    setAttribute(Qt::WA_StyledBackground);

    auto* logo = new QLabel(this);
    logo->setPixmap(icon(IconName::App).pixmap(56, 56));
    title_ = new QLabel(this);
    title_->setObjectName(QStringLiteral("pageTitle"));
    subtitle_ = new QLabel(this);
    subtitle_->setWordWrap(true);
    mute(subtitle_);

    auto* heading = new QVBoxLayout;
    heading->setSpacing(2);
    heading->addWidget(title_);
    heading->addWidget(subtitle_);
    auto* header = new QHBoxLayout;
    header->setSpacing(14);
    header->addWidget(logo, 0, Qt::AlignTop);
    header->addLayout(heading, 1);

    listTitle_ = new QLabel(this);
    listTitle_->setObjectName(QStringLiteral("sectionTitle"));
    refresh_ = new QPushButton(icon(IconName::Refresh), QString(), this);
    refresh_->setFlat(true);
    refresh_->setCursor(Qt::PointingHandCursor);
    auto* listHeader = new QHBoxLayout;
    listHeader->addWidget(listTitle_);
    listHeader->addStretch();
    listHeader->addWidget(refresh_);

    problem_ = new QLabel(this);
    problem_->setWordWrap(true);
    problem_->setTextFormat(Qt::PlainText);
    problem_->hide();

    auto* cards = new QWidget;
    cards->setObjectName(QStringLiteral("startPage"));  // same background
    cards->setAttribute(Qt::WA_StyledBackground);
    cardsLayout_ = new QVBoxLayout(cards);
    cardsLayout_->setContentsMargins(0, 0, 6, 0);
    cardsLayout_->setSpacing(8);
    cardsLayout_->addStretch();
    auto* scroll = new QScrollArea(this);
    scroll->setWidget(cards);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    summary_ = new QLabel(this);
    mute(summary_);
    start_ = new QPushButton(icon(IconName::Start), QString(), this);
    start_->setObjectName(QStringLiteral("primaryButton"));
    start_->setIconSize({20, 20});
    start_->setCursor(Qt::PointingHandCursor);
    auto* footer = new QHBoxLayout;
    footer->addWidget(summary_, 1);
    footer->addWidget(start_);

    // A centered column of readable width, however wide the window is.
    auto* column = new QVBoxLayout;
    column->setSpacing(12);
    column->addLayout(header);
    column->addSpacing(10);
    column->addLayout(listHeader);
    column->addWidget(problem_);
    column->addWidget(scroll, 1);
    column->addLayout(footer);
    auto* columnWidget = new QWidget(this);
    columnWidget->setLayout(column);
    columnWidget->setMaximumWidth(760);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(24, 28, 24, 24);
    layout->addStretch();
    layout->addWidget(columnWidget, 10);
    layout->addStretch();

    connect(refresh_, &QPushButton::clicked, this, &StartPage::refreshRequested);
    connect(start_, &QPushButton::clicked, this, &StartPage::startRequested);
    retranslateUi();
}

void StartPage::setInterfaces(const std::vector<capture::InterfaceInfo>& interfaces) {
    const QStringList selected = selectedDevices();
    clearCards();
    problem_->hide();
    for (const capture::InterfaceInfo& info : interfaces) {
        auto* card = new InterfaceCard(info);
        // Before the stretch that keeps the cards at the top.
        cardsLayout_->insertWidget(cardsLayout_->count() - 1, card);
        cards_.push_back(card);
        connect(card, &InterfaceCard::toggled, this, [this] {
            updateSummary();
            emit selectionChanged();
        });
    }
    setSelectedDevices(selected);
}

void StartPage::setProblem(const QString& problem) {
    clearCards();
    problem_->setText(problem);
    problem_->setVisible(!problem.isEmpty());
    updateSummary();
}

QStringList StartPage::selectedDevices() const {
    QStringList devices;
    for (const InterfaceCard* card : cards_) {
        if (card->isChecked()) {
            devices.append(card->device());
        }
    }
    return devices;
}

QStringList StartPage::selectedNames() const {
    QStringList names;
    for (const InterfaceCard* card : cards_) {
        if (card->isChecked()) {
            names.append(card->displayName());
        }
    }
    return names;
}

void StartPage::setSelectedDevices(const QStringList& devices) {
    for (InterfaceCard* card : cards_) {
        const QSignalBlocker blocker(card);
        card->setChecked(devices.contains(card->device()));
    }
    updateSummary();
    emit selectionChanged();
}

void StartPage::setStartEnabled(bool enabled) {
    startEnabled_ = enabled;
    updateSummary();
}

void StartPage::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void StartPage::clearCards() {
    for (InterfaceCard* card : cards_) {
        card->hide();
        card->deleteLater();  // may be called from one of the card's own signals
    }
    cards_.clear();
}

void StartPage::retranslateUi() {
    title_->setText(tr("Start a capture"));
    subtitle_->setText(tr("Choose one or more network interfaces, optionally type a capture "
                          "filter above, and press Start."));
    listTitle_->setText(tr("Network interfaces"));
    refresh_->setText(tr("Refresh"));
    refresh_->setToolTip(tr("Look for network interfaces again"));
    start_->setText(tr("Start capture"));
    start_->setToolTip(tr("Start capturing on the selected interfaces (F5)"));
    for (InterfaceCard* card : cards_) {
        card->retranslateUi();
    }
    updateSummary();
}

void StartPage::updateSummary() {
    const auto count = selectedDevices().size();
    if (cards_.empty()) {
        summary_->setText(problem_->isVisible() ? QString() : tr("No interfaces found."));
    } else if (count == 0) {
        summary_->setText(tr("Select at least one interface."));
    } else {
        summary_->setText(tr("Selected interfaces: %1").arg(count));
    }
    start_->setEnabled(startEnabled_ && count > 0);
}

}  // namespace husmo::gui
