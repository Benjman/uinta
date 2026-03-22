#include "uinta/text/utf8.h"

#include <gtest/gtest.h>

#include <string>

namespace uinta {

std::u32string Decode(std::string_view text) {
  std::u32string result;
  while (!text.empty()) {
    result += PopCodepoint(text);
  }
  return result;
}

TEST(Utf8Test, DecodesEveryLength) { EXPECT_EQ(U"aé€😀z", Decode("a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80z")); }

TEST(Utf8Test, InvalidBytesAreReplacedOneAtATime) {
  EXPECT_EQ(
      U"a\xFFFD\xFFFD"
      U"b",
      Decode("a\xFF\x80"
             "b"));
}

TEST(Utf8Test, TruncatedSequenceIsReplaced) { EXPECT_EQ(U"\xFFFD\xFFFD", Decode("\xE2\x82")); }

TEST(Utf8Test, InterruptedSequenceKeepsTheNextCharacter) {
  EXPECT_EQ(
      U"\xFFFD"
      U"a",
      Decode("\xC3"
             "a"));
}

TEST(Utf8Test, OverlongSurrogateAndOutOfRangeAreRejected) {
  EXPECT_EQ(ReplacementCharacter, Decode("\xC0\xAF").front());
  EXPECT_EQ(ReplacementCharacter, Decode("\xED\xA0\x80").front());
  EXPECT_EQ(ReplacementCharacter, Decode("\xF4\x90\x80\x80").front());
}

}  // namespace uinta
