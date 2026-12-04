#pragma once

#include "husmo/i18n.hpp"

#include <QTranslator>

namespace husmo::gui {

// Owns the translators for husmo's own texts and for Qt's standard dialogs.
// Installing them makes Qt send QEvent::LanguageChange to every widget, which
// is how open windows retranslate without a restart.
class LanguageSwitcher {
public:
    LanguageSwitcher() = default;
    LanguageSwitcher(const LanguageSwitcher&) = delete;
    LanguageSwitcher& operator=(const LanguageSwitcher&) = delete;

    // The language saved by the user, else the system language.
    [[nodiscard]] static Language initialLanguage();

    // Installs `language` and saves it for the next start.
    void apply(Language language);

    [[nodiscard]] Language current() const noexcept { return current_; }

private:
    QTranslator husmo_;
    QTranslator qt_;
    Language current_ = Language::English;
};

}  // namespace husmo::gui
