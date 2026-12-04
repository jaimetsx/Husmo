#include "husmo/i18n.hpp"

#include <gtest/gtest.h>

using namespace husmo;

TEST(I18n, EveryTextIsTranslated) {
    for (int i = 0; i < static_cast<int>(Text::Count_); ++i) {
        const auto id = static_cast<Text>(i);
        EXPECT_FALSE(text(id, Language::English).empty()) << "text " << i;
        EXPECT_FALSE(text(id, Language::Spanish).empty()) << "text " << i;
    }
}

TEST(I18n, ParsesLanguageNames) {
    EXPECT_EQ(parse_language("en"), Language::English);
    EXPECT_EQ(parse_language("English"), Language::English);
    EXPECT_EQ(parse_language("ES"), Language::Spanish);
    EXPECT_EQ(parse_language("spanish"), Language::Spanish);
    EXPECT_EQ(parse_language("español"), Language::Spanish);
    EXPECT_FALSE(parse_language(""));
    EXPECT_FALSE(parse_language("fr"));
    EXPECT_FALSE(parse_language("e"));
}

TEST(I18n, LanguageCodes) {
    EXPECT_EQ(language_code(Language::English), "en");
    EXPECT_EQ(language_code(Language::Spanish), "es");
}
