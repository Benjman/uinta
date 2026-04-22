#include "../../src/localization/text_pattern.h"

#include <gtest/gtest.h>

#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace uinta {

namespace {

std::string format(std::string_view text, std::initializer_list<TextArg> args = {}) {
  const auto pattern = TextPattern::Parse(text);
  if (!pattern.ok()) {
    ADD_FAILURE() << pattern.status();
    return "";
  }
  std::vector<std::string_view> missing;
  auto result = pattern->format(args, &missing);
  EXPECT_TRUE(missing.empty());
  return result;
}

std::string formatFloat(f64 value) { return format("{x}", {{"x", value}}); }

}  // namespace

TEST(TextPatternTest, LiteralText) {
  EXPECT_EQ("", format(""));
  EXPECT_EQ("Inventory", format("Inventory"));
}

TEST(TextPatternTest, Placeholders) {
  EXPECT_EQ("Ann joined (3 online)",
            format("{player} joined ({count} online)", {{"count", i64{3}}, {"player", "Ann"}}));
  EXPECT_EQ("abab", format("{x}{x}", {{"x", "ab"}}));
}

TEST(TextPatternTest, EscapedBraces) {
  EXPECT_EQ("{}", format("{{}}"));
  EXPECT_EQ("{count}", format("{{count}}", {{"count", i64{3}}}));
  EXPECT_EQ("{3}", format("{{{count}}}", {{"count", i64{3}}}));
}

TEST(TextPatternTest, ValuesAreNotScannedForPlaceholders) {
  EXPECT_EQ("{count} 3 }}",
            format("{player} {count} {other}", {{"player", "{count}"}, {"count", i64{3}}, {"other", "}}"}}));
}

TEST(TextPatternTest, MalformedText) {
  for (const auto* text : {"{", "}", "{name", "name}", "{}", "{Name}", "{1st}", "{_a}", "{a b}", "{ a }", "{a{b}",
                           "{weight:.1}", "{{a}", "{a}}"}) {
    EXPECT_TRUE(IsInvalidArgument(TextPattern::Parse(text).status())) << text;
  }
}

TEST(TextPatternTest, PlaceholdersAreSortedAndUnique) {
  EXPECT_EQ((std::vector<std::string>{"a", "b_2"}), TextPattern::Parse("{b_2} {a} {b_2} {{c}}")->placeholders());
}

TEST(TextPatternTest, MissingArguments) {
  const auto pattern = TextPattern::Parse("{a} and {b}");
  std::vector<std::string_view> missing;
  EXPECT_EQ("{a} and {b}", pattern->format({}, &missing));
  EXPECT_EQ((std::vector<std::string_view>{"a", "b"}), missing);
}

TEST(TextPatternTest, Integers) {
  EXPECT_EQ("-9223372036854775808", format("{x}", {{"x", std::numeric_limits<i64>::min()}}));
  EXPECT_EQ("9223372036854775807", format("{x}", {{"x", std::numeric_limits<i64>::max()}}));
}

TEST(TextPatternTest, FloatsHaveAtMostTwoDecimals) {
  EXPECT_EQ("1.5", formatFloat(1.5));
  EXPECT_EQ("1.25", formatFloat(1.25));
  EXPECT_EQ("3.14", formatFloat(3.14159));
  EXPECT_EQ("2", formatFloat(1.999));
  EXPECT_EQ("100", formatFloat(100));
  EXPECT_EQ("0", formatFloat(0));
  EXPECT_EQ("0", formatFloat(-0.001));
  EXPECT_EQ("-0.5", formatFloat(-0.5));
  EXPECT_EQ("inf", formatFloat(std::numeric_limits<f64>::infinity()));
}

}  // namespace uinta
