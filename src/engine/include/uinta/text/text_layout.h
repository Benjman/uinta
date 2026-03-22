#ifndef SRC_ENGINE_INCLUDE_UINTA_TEXT_TEXT_LAYOUT_H_
#define SRC_ENGINE_INCLUDE_UINTA_TEXT_TEXT_LAYOUT_H_

#include <glm/ext/vector_float2.hpp>
#include <string_view>
#include <vector>

#include "uinta/text/font_data.h"
#include "uinta/types.h"

namespace uinta {

enum class HorizontalAlign : u8 { Left, Center, Right };
enum class VerticalAlign : u8 { Top, Middle, Bottom };

struct TextStyle {
  // The font size, in the units being drawn in: pixels for UI, world units for text in the world.
  f32 size = 16;

  // The area to align within. Lines wrap at its width.
  //
  // Zero means unlimited. Text is then aligned to the origin instead, e.g. `HorizontalAlign::Center` puts the origin in
  // the middle of each line. Text is never clipped, so it can overflow the height.
  glm::vec2 box = glm::vec2(0);

  HorizontalAlign horizontal = HorizontalAlign::Left;
  VerticalAlign vertical = VerticalAlign::Top;

  f32 lineSpacing = 1;    // Multiplies the font's own line height.
  f32 letterSpacing = 0;  // Added between characters, as a fraction of `size`.
};

struct TextLayout {
  std::vector<Glyph::Quad> quads;  // Only visible characters have one.
  Rect bounds;                     // The area taken up by every line, from ascender to descender.
  u32 lineCount = 0;
};

// Arranges UTF-8 `text` around the origin, with +y down. Lines break at '\n', and at spaces to fit `style.box`. A word
// that's too long for a line of its own is split.
//
// The result can be kept and redrawn for as long as the text and style stay the same.
[[nodiscard]] TextLayout LayoutText(const FontData& font, std::string_view text, const TextStyle& style = {}) noexcept;

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_TEXT_TEXT_LAYOUT_H_
