#include "language.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QString>

namespace husmo::gui {

namespace {

const QString language_setting = QStringLiteral("ui/language");

[[nodiscard]] QString to_qstring(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

// Qt's own catalogs: next to the executable after windeployqt, or in the Qt
// installation when running against it directly.
[[nodiscard]] bool load_qt_catalog(QTranslator& translator, const QString& code) {
    const QString name = QStringLiteral("qt_") + code;
    return translator.load(name, QLibraryInfo::path(QLibraryInfo::TranslationsPath)) ||
           translator.load(name, QDir(QCoreApplication::applicationDirPath())
                                     .filePath(QStringLiteral("translations")));
}

}  // namespace

Language LanguageSwitcher::initialLanguage() {
    const QString saved = QSettings().value(language_setting).toString();
    if (const auto language = parse_language(saved.toStdString())) {
        return *language;
    }
    return QLocale::system().language() == QLocale::Spanish ? Language::Spanish
                                                            : Language::English;
}

void LanguageSwitcher::apply(Language language) {
    QCoreApplication::removeTranslator(&husmo_);
    QCoreApplication::removeTranslator(&qt_);
    current_ = language;

    // English is the source language: it needs no catalog.
    if (language == Language::Spanish) {
        if (husmo_.load(QStringLiteral(":/i18n/husmo_es.qm"))) {
            QCoreApplication::installTranslator(&husmo_);
        }
        if (load_qt_catalog(qt_, QStringLiteral("es"))) {
            QCoreApplication::installTranslator(&qt_);
        }
        QLocale::setDefault(QLocale(QLocale::Spanish, QLocale::Spain));
    } else {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }
    QSettings().setValue(language_setting, to_qstring(language_code(language)));
}

}  // namespace husmo::gui
