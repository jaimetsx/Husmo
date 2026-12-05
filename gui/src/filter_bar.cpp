#include "filter_bar.hpp"

#include "icons.hpp"
#include "theme.hpp"

#include "husmo/capture.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStyle>
#include <QTimer>

namespace husmo::gui {

namespace {

// Long enough to skip compiling on every keystroke, short enough to feel live.
constexpr int typing_pause_ms = 250;

[[nodiscard]] QString property_value(FilterBar::State state) {
    switch (state) {
    case FilterBar::State::Valid: return QStringLiteral("valid");
    case FilterBar::State::Invalid: return QStringLiteral("invalid");
    case FilterBar::State::Empty:
    case FilterBar::State::Unchecked: return QStringLiteral("neutral");
    }
    return {};
}

}  // namespace

FilterBar::FilterBar(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("filterBar"));
    // Style sheets only paint the background of plain QWidgets with this set.
    setAttribute(Qt::WA_StyledBackground);

    icon_ = new QLabel(this);
    icon_->setPixmap(icon(IconName::Filter).pixmap(18, 18));

    edit_ = new QLineEdit(this);
    edit_->setObjectName(QStringLiteral("filterEdit"));
    edit_->setClearButtonEnabled(true);
    edit_->setFont(QFont(QStringLiteral("Consolas"), edit_->font().pointSize()));

    message_ = new QLabel(this);
    message_->setTextFormat(Qt::PlainText);

    pause_ = new QTimer(this);
    pause_->setSingleShot(true);
    pause_->setInterval(typing_pause_ms);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 6, 10, 6);
    layout->setSpacing(8);
    layout->addWidget(icon_);
    layout->addWidget(edit_, 1);
    layout->addWidget(message_);

    connect(edit_, &QLineEdit::textChanged, pause_, qOverload<>(&QTimer::start));
    connect(pause_, &QTimer::timeout, this, &FilterBar::validate);
    connect(edit_, &QLineEdit::returnPressed, this, [this] {
        validateNow();
        emit submitted();
    });

    retranslateUi();
    showState();
}

QString FilterBar::text() const {
    return edit_->text().trimmed();
}

void FilterBar::setText(const QString& text) {
    edit_->setText(text);
    validateNow();
}

FilterBar::State FilterBar::validateNow() {
    pause_->stop();
    validate();
    return state_;
}

void FilterBar::setEditable(bool editable) {
    edit_->setReadOnly(!editable);
    edit_->setClearButtonEnabled(editable);
}

void FilterBar::focusEditor() {
    edit_->setFocus();
    edit_->selectAll();
}

void FilterBar::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}

void FilterBar::validate() {
    const QString expression = text();
    error_.clear();
    if (expression.isEmpty()) {
        state_ = State::Empty;
    } else {
        const auto compiled = capture::PacketFilter::compile(expression.toStdString());
        if (compiled) {
            state_ = State::Valid;
        } else if (compiled.error().kind == capture::CaptureErrorKind::NpcapNotFound) {
            state_ = State::Unchecked;
        } else {
            state_ = State::Invalid;
            error_ = QString::fromStdString(compiled.error().detail);
        }
    }
    showState();
}

void FilterBar::showState() {
    // Changing a property used by the style sheet needs a re-polish to show.
    edit_->setProperty("filterState", property_value(state_));
    edit_->style()->unpolish(edit_);
    edit_->style()->polish(edit_);

    QPalette palette = message_->palette();
    switch (state_) {
    case State::Empty:
        message_->setText(tr("Capturing everything"));
        palette.setColor(QPalette::WindowText, palette.color(QPalette::PlaceholderText));
        break;
    case State::Valid:
        message_->setText(tr("✓ Valid filter"));
        palette.setColor(QPalette::WindowText, QColor::fromRgb(ok_color));
        break;
    case State::Invalid:
        message_->setText(tr("✗ Invalid filter"));
        palette.setColor(QPalette::WindowText, QColor::fromRgb(error_color));
        break;
    case State::Unchecked:
        message_->setText(tr("Cannot check without Npcap"));
        palette.setColor(QPalette::WindowText, palette.color(QPalette::PlaceholderText));
        break;
    }
    message_->setPalette(palette);
    edit_->setToolTip(state_ == State::Invalid ? error_ : tr(
        "BPF capture filter, applied by the driver. Examples:\n"
        "  tcp port 443\n"
        "  udp and not port 53\n"
        "  host 192.168.1.1\n"
        "  icmp or arp"));
    message_->setToolTip(error_);
}

void FilterBar::retranslateUi() {
    edit_->setPlaceholderText(
        tr("Capture filter (BPF), e.g. tcp port 443 — leave empty to capture everything"));
    showState();
}

}  // namespace husmo::gui
