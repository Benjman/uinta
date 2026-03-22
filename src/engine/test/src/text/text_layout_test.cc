#include "uinta/text/text_layout.h"

#include <gtest/gtest.h>

#include <vector>

#include "uinta/mock/mock_font.h"

namespace uinta {

// At size 10, characters are 5 wide and lines are 15 apart. 'b' fills its cell, so its quad starts at the pen, and its
// top is 10 above the baseline: exactly at the top of the line.
class TextLayoutTest : public ::testing::Test {
 protected:
  FontData font = *FontData::Parse(MockFontJson());

  // The top left of each quad.
  static std::vector<glm::vec2> positions(const TextLayout& layout) {
    std::vector<glm::vec2> result;
    for (const auto& quad : layout.quads) {
      result.push_back(quad.bounds.min);
    }
    return result;
  }

  static void expectNear(const std::vector<glm::vec2>& expected, const TextLayout& layout) {
    const auto actual = positions(layout);
    ASSERT_EQ(expected.size(), actual.size());
    for (size_t i = 0; i < expected.size(); ++i) {
      EXPECT_NEAR(expected[i].x, actual[i].x, 1e-3) << "Quad " << i;
      EXPECT_NEAR(expected[i].y, actual[i].y, 1e-3) << "Quad " << i;
    }
  }
};

TEST_F(TextLayoutTest, EmptyText) {
  const auto layout = LayoutText(font, "");
  EXPECT_TRUE(layout.quads.empty());
  EXPECT_EQ(0, layout.lineCount);
  EXPECT_EQ(glm::vec2(0), layout.bounds.max);
}

TEST_F(TextLayoutTest, StartsAtTheOrigin) {
  const auto layout = LayoutText(font, "bb", {.size = 10});
  expectNear({{0, 0}, {5, 0}}, layout);
  EXPECT_EQ(glm::vec2(0), layout.bounds.min);
  EXPECT_EQ(glm::vec2(10, 12.5), layout.bounds.max);
  EXPECT_EQ(glm::vec2(5, 10), layout.quads[0].bounds.max);
}

TEST_F(TextLayoutTest, WhitespaceTakesSpaceButHasNoQuad) {
  expectNear({{0, 0}, {10, 0}, {35, 0}}, LayoutText(font, "b b\tb", {.size = 10}));
}

TEST_F(TextLayoutTest, Newlines) {
  const auto layout = LayoutText(font, "b\r\n\nb\n", {.size = 10});
  expectNear({{0, 0}, {0, 30}}, layout);
  EXPECT_EQ(4, layout.lineCount);
  EXPECT_FLOAT_EQ(57.5, layout.bounds.max.y);
}

TEST_F(TextLayoutTest, KerningAndSpacing) {
  // 'a' has a left bearing of 1 and its top is 2 lower.
  expectNear({{1, 2}, {4, 0}}, LayoutText(font, "ab", {.size = 10}));
  const auto layout = LayoutText(font, "bb\nb", {.size = 10, .lineSpacing = 2, .letterSpacing = 0.1});
  expectNear({{0, 0}, {6, 0}, {0, 30}}, layout);
  EXPECT_FLOAT_EQ(11, layout.bounds.max.x);  // Not spaced after the last character.
}

TEST_F(TextLayoutTest, WrapsWholeWords) {
  const auto layout = LayoutText(font, "bb bb b", {.size = 10, .box = {20, 0}});
  expectNear({{0, 0}, {5, 0}, {0, 15}, {5, 15}, {15, 15}}, layout);
  EXPECT_EQ(2, layout.lineCount);
}

TEST_F(TextLayoutTest, TextAsWideAsItsBoxDoesNotWrap) {
  for (const f32 size : {7.0f, 10.0f, 13.3f, 24.0f}) {
    const auto width = LayoutText(font, "bb bab ab", {.size = size}).bounds.max.x;
    EXPECT_EQ(1, LayoutText(font, "bb bab ab", {.size = size, .box = {width, 0}}).lineCount) << size;
  }
}

TEST_F(TextLayoutTest, SplitsWordsThatCannotFit) {
  expectNear({{0, 0}, {0, 15}, {5, 15}, {0, 30}}, LayoutText(font, "b bbb", {.size = 10, .box = {10, 0}}));
}

TEST_F(TextLayoutTest, BoxNarrowerThanACharacterStillTerminates) {
  expectNear({{0, 0}, {0, 15}}, LayoutText(font, "bb", {.size = 10, .box = {1, 0}}));
}

TEST_F(TextLayoutTest, TrailingSpacesDoNotAffectAlignment) {
  expectNear({{15, 0}}, LayoutText(font, "b  ", {.size = 10, .box = {20, 0}, .horizontal = HorizontalAlign::Right}));
}

TEST_F(TextLayoutTest, EveryAlignmentInABox) {
  // Two lines, 10 and 5 wide and 27.5 tall, in a box of 100x100.
  for (const auto& [horizontal, x0, x1] :
       {std::tuple(HorizontalAlign::Left, 0.0f, 0.0f), std::tuple(HorizontalAlign::Center, 45.0f, 47.5f),
        std::tuple(HorizontalAlign::Right, 90.0f, 95.0f)}) {
    for (const auto& [vertical, y] : {std::pair(VerticalAlign::Top, 0.0f), std::pair(VerticalAlign::Middle, 36.25f),
                                      std::pair(VerticalAlign::Bottom, 72.5f)}) {
      const auto layout =
          LayoutText(font, "bb\nb", {.size = 10, .box = {100, 100}, .horizontal = horizontal, .vertical = vertical});
      expectNear({{x0, y}, {x0 + 5, y}, {x1, y + 15}}, layout);
      EXPECT_NEAR(x0, layout.bounds.min.x, 1e-3);
      EXPECT_NEAR(y + 27.5, layout.bounds.max.y, 1e-3);
    }
  }
}

TEST_F(TextLayoutTest, WithoutABoxTextIsAlignedToTheOrigin) {
  expectNear(
      {{-5, -12.5}, {0, -12.5}},
      LayoutText(font, "bb", {.size = 10, .horizontal = HorizontalAlign::Center, .vertical = VerticalAlign::Bottom}));
}

TEST_F(TextLayoutTest, Utf8) {
  const auto layout = LayoutText(font, "\xC3\xA9", {.size = 10});
  ASSERT_EQ(1, layout.quads.size());
  EXPECT_FLOAT_EQ(0.5, layout.quads[0].uv.min.x);
}

}  // namespace uinta
