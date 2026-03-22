#ifndef SRC_ENGINE_INCLUDE_UINTA_TEXT_FONT_DATA_H_
#define SRC_ENGINE_INCLUDE_UINTA_TEXT_FONT_DATA_H_

#include <glm/ext/vector_float2.hpp>
#include <optional>
#include <string>
#include <unordered_map>

#include "uinta/status.h"
#include "uinta/types.h"

namespace uinta {

struct Rect {
  glm::vec2 min = glm::vec2(0);
  glm::vec2 max = glm::vec2(0);
};

// Lengths are in ems: multiply by the text size to use them.
struct Glyph {
  // The part that's drawn. Characters such as spaces have none.
  struct Quad {
    Rect bounds;  // Relative to the pen, which sits on the baseline. +y is down.
    Rect uv;      // (0, 0) is the first texel in the atlas image, which is its top left.
  };

  f32 advance = 0;  // From this pen position to the next.
  std::optional<Quad> quad;
};

struct FontMetrics {
  f32 ascender = 0;   // From the baseline up to the top of the line.
  f32 descender = 0;  // From the baseline down to the bottom of the line. Positive.
  f32 lineHeight = 0;
};

// Everything needed to lay out text, with no dependency on OpenGL.
class FontData {
 public:
  // Reads the JSON written by msdf-atlas-gen. See `scripts/font_atlas.sh`.
  [[nodiscard]] static StatusOr<FontData> Parse(const std::string& json) noexcept;

  // Characters missing from the font get a stand-in. Null if the font doesn't have that either.
  [[nodiscard]] const Glyph* glyph(char32_t codepoint) const noexcept;

  // The adjustment to make to the space between two characters.
  [[nodiscard]] f32 kerning(char32_t left, char32_t right) const noexcept;

  [[nodiscard]] const FontMetrics& metrics() const noexcept { return metrics_; }

  [[nodiscard]] i32 atlasWidth() const noexcept { return atlasWidth_; }

  [[nodiscard]] i32 atlasHeight() const noexcept { return atlasHeight_; }

  // How many texels the distance field spans.
  [[nodiscard]] f32 distanceRange() const noexcept { return distanceRange_; }

 private:
  FontMetrics metrics_;
  std::unordered_map<char32_t, Glyph> glyphs_;
  std::unordered_map<u64, f32> kerning_;
  i32 atlasWidth_ = 0;
  i32 atlasHeight_ = 0;
  f32 distanceRange_ = 0;

  FontData() noexcept = default;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_TEXT_FONT_DATA_H_
