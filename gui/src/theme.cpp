#include "theme.hpp"

#include <QApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleFactory>
#include <QStyleHints>

namespace husmo::gui {

namespace {

// Only structure and accents: neutral colors are palette() references, so
// the same sheet works in light and dark mode. @muted@ stands for the
// palette's placeholder text color, which style sheets cannot name.
constexpr auto style_sheet = R"(
QWidget#startPage {
    background: palette(window);
}
QLabel#pageTitle {
    font-size: 18pt;
    font-weight: 600;
}
QLabel#sectionTitle {
    font-size: 10pt;
    font-weight: 600;
}
QFrame#interfaceCard {
    background: palette(base);
    border: 1px solid palette(mid);
    border-radius: 8px;
}
QFrame#interfaceCard:hover {
    border-color: palette(highlight);
}
QFrame#interfaceCard[checked="true"] {
    border: 2px solid palette(highlight);
}
QCheckBox::indicator {
    width: 16px;
    height: 16px;
    border: 1px solid @muted@;
    border-radius: 4px;
    background: palette(base);
}
QCheckBox::indicator:hover {
    border-color: palette(highlight);
}
QCheckBox::indicator:checked {
    background: palette(highlight);
    border-color: palette(highlight);
    image: url(:/icons/check.svg);
}
QLabel#cardTitle {
    font-size: 11pt;
    font-weight: 600;
}
QLabel#tag {
    background: palette(button);
    border: 1px solid palette(mid);
    border-radius: 4px;
    padding: 1px 6px;
}
QPushButton#primaryButton {
    background: #2e9e57;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    padding: 9px 28px;
    font-size: 11pt;
    font-weight: 600;
}
QPushButton#primaryButton:hover {
    background: #34b062;
}
QPushButton#primaryButton:pressed {
    background: #26864a;
}
QPushButton#primaryButton:disabled {
    background: palette(mid);
    color: palette(window);
}
QWidget#filterBar {
    background: palette(window);
    border-bottom: 1px solid palette(mid);
}
QLineEdit#filterEdit {
    background: palette(base);
    border: 1px solid palette(mid);
    border-radius: 5px;
    padding: 4px 6px;
}
QLineEdit#filterEdit:focus {
    border-color: palette(highlight);
}
QLineEdit#filterEdit[filterState="valid"] {
    border: 1px solid #2e9e57;
}
QLineEdit#filterEdit[filterState="invalid"] {
    border: 1px solid #d63c3c;
}
QLabel#paneTitle {
    font-weight: 600;
    padding: 4px 6px 2px 6px;
}
QStatusBar QLabel {
    padding: 0px 8px;
}
)";

}  // namespace

void applyTheme(QApplication& app) {
    // Fusion draws the same everywhere and follows the palette fully, which
    // the native Windows styles do not do for dark mode.
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    refreshStyleSheet();
}

void refreshStyleSheet() {
    const QColor muted = QGuiApplication::palette().color(QPalette::PlaceholderText);
    QString sheet = QString::fromUtf8(style_sheet);
    sheet.replace(QStringLiteral("@muted@"), muted.name());
    if (auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
        app != nullptr && app->styleSheet() != sheet) {
        app->setStyleSheet(sheet);
    }
}

ColorScheme currentColorScheme() {
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme == Qt::ColorScheme::Dark) {
        return ColorScheme::Dark;
    }
    if (scheme == Qt::ColorScheme::Light) {
        return ColorScheme::Light;
    }
    // Unknown: judge by the palette itself.
    const QColor window = QGuiApplication::palette().color(QPalette::Window);
    return window.lightness() < 128 ? ColorScheme::Dark : ColorScheme::Light;
}

}  // namespace husmo::gui
