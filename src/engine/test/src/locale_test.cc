#include "uinta/localization/locale.h"

#include <gtest/gtest.h>

#include <string_view>

namespace uinta {

TEST(LocaleTest, DefaultsToEnUs) { EXPECT_EQ("en-us", Locale().tag()); }

TEST(LocaleTest, ParseNormalizes) {
  for (const std::string_view tag : {"fr-fr", "fr-FR", "FR_fr"}) {
    const auto locale = Locale::Parse(tag);
    ASSERT_TRUE(locale.has_value()) << tag;
    EXPECT_EQ("fr-fr", locale->tag());
  }
  EXPECT_EQ("es-419", Locale::Parse("es-419")->tag());
  EXPECT_EQ("de", Locale::Parse("de")->tag());
  EXPECT_EQ(Locale(), Locale::Parse("en_US"));
}

TEST(LocaleTest, ParseRejectsInvalidTags) {
  using std::string_view_literals::operator""sv;
  for (const auto tag : {""sv, "-"sv, "-en"sv, "en-"sv, "en--us"sv, "en-_us"sv, "en us"sv, "en.us"sv, "../en-us"sv,
                         "/etc/passwd"sv, "en\\us"sv, "en\0us"sv, "fr\xC3\xA9"sv}) {
    EXPECT_FALSE(Locale::Parse(tag).has_value()) << tag;
  }
}

}  // namespace uinta
