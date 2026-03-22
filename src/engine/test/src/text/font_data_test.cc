#include "uinta/text/font_data.h"

#include <absl/strings/str_replace.h>
#include <gtest/gtest.h>

#include "uinta/file.h"
#include "uinta/mock/mock_font.h"

namespace uinta {

TEST(FontDataTest, ParsesAtlasAndMetrics) {
  const auto font = FontData::Parse(MockFontJson());
  ASSERT_TRUE(font.ok()) << font.status();
  EXPECT_EQ(100, font->atlasWidth());
  EXPECT_EQ(200, font->atlasHeight());
  EXPECT_FLOAT_EQ(4, font->distanceRange());
  EXPECT_FLOAT_EQ(1, font->metrics().ascender);
  EXPECT_FLOAT_EQ(0.25, font->metrics().descender);
  EXPECT_FLOAT_EQ(1.5, font->metrics().lineHeight);
}

TEST(FontDataTest, GlyphsAreConvertedToYDown) {
  const auto font = FontData::Parse(MockFontJson());
  ASSERT_TRUE(font.ok()) << font.status();
  const auto* glyph = font->glyph(U'a');
  ASSERT_NE(nullptr, glyph);
  ASSERT_TRUE(glyph->quad.has_value());
  EXPECT_FLOAT_EQ(0.5, glyph->advance);
  EXPECT_EQ(glm::vec2(0.1, -0.8), glyph->quad->bounds.min);
  EXPECT_EQ(glm::vec2(0.4, 0.2), glyph->quad->bounds.max);
  EXPECT_EQ(glm::vec2(0.1, 0), glyph->quad->uv.min);
  EXPECT_EQ(glm::vec2(0.2, 0.25), glyph->quad->uv.max);
}

TEST(FontDataTest, SpaceHasNoQuad) {
  const auto font = FontData::Parse(MockFontJson());
  ASSERT_TRUE(font.ok()) << font.status();
  ASSERT_NE(nullptr, font->glyph(U' '));
  EXPECT_FALSE(font->glyph(U' ')->quad.has_value());
}

TEST(FontDataTest, MissingGlyphFallsBack) {
  const auto font = FontData::Parse(MockFontJson());
  ASSERT_TRUE(font.ok()) << font.status();
  EXPECT_EQ(font->glyph(U'?'), font->glyph(U'\x4E16'));
}

TEST(FontDataTest, Kerning) {
  const auto font = FontData::Parse(MockFontJson());
  ASSERT_TRUE(font.ok()) << font.status();
  EXPECT_FLOAT_EQ(-0.1, font->kerning(U'a', U'b'));
  EXPECT_FLOAT_EQ(0, font->kerning(U'b', U'a'));
}

TEST(FontDataTest, RejectsInvalidData) {
  const auto json = MockFontJson();
  EXPECT_TRUE(IsInvalidArgument(FontData::Parse("").status()));
  EXPECT_TRUE(IsInvalidArgument(FontData::Parse("{").status()));
  EXPECT_TRUE(IsInvalidArgument(FontData::Parse("[1, 2]").status()));
  EXPECT_TRUE(IsInvalidArgument(FontData::Parse(absl::StrReplaceAll(json, {{"msdf", "sdf"}})).status()));
  EXPECT_TRUE(IsInvalidArgument(FontData::Parse(absl::StrReplaceAll(json, {{"bottom\"}", "top\"}"}})).status()));
  EXPECT_TRUE(
      IsInvalidArgument(FontData::Parse(absl::StrReplaceAll(json, {{"\"width\": 100", "\"width\": 0"}})).status()));
  EXPECT_TRUE(IsInvalidArgument(FontData::Parse(absl::StrReplaceAll(json, {{"0.5", "\"x\""}})).status()));
}

}  // namespace uinta
