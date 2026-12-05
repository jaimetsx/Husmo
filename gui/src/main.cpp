#include "elevation.hpp"
#include "icons.hpp"
#include "language.hpp"
#include "main_window.hpp"
#include "theme.hpp"

#include "husmo/version.hpp"

#include <QApplication>
#include <QMessageBox>

#include <string_view>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("husmo"));
    QApplication::setApplicationName(QStringLiteral("husmo"));
    const std::string_view version = husmo::version();
    QApplication::setApplicationVersion(
        QString::fromUtf8(version.data(), static_cast<qsizetype>(version.size())));
    husmo::gui::applyTheme(app);
    QApplication::setWindowIcon(husmo::gui::icon(husmo::gui::IconName::App));

    husmo::gui::LanguageSwitcher languages;
    languages.apply(husmo::gui::LanguageSwitcher::initialLanguage());

    // A packet analyzer parses hostile input; it must never run elevated.
    if (husmo::gui::is_elevated()) {
        QMessageBox::critical(nullptr, QStringLiteral("husmo"),
                              QObject::tr("husmo must not run as administrator.\n"
                                          "Start it as a normal user: Npcap allows capturing "
                                          "without administrator rights."));
        return 1;
    }

    husmo::gui::MainWindow window(languages);
    window.show();
    return QApplication::exec();
}
