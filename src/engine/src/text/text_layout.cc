#include "uinta/text/text_layout.h"

#include <algorithm>
#include <cstddef>
#include <limits>

#include "uinta/text/utf8.h"

namespace uinta {

namespace {

constexpr f32 SpacesPerTab = 4;

struct PlacedGlyph {
  const Glyph* glyph;
  f32 x;
};

struct Line {
  std::vector<PlacedGlyph> glyphs;
  f32 width = 0;  // Excludes trailing spaces.
};

// Splits text into lines. Works in ems.
class LineBreaker {
 public:
  LineBreaker(const FontData& font, f32 maxWidth, f32 letterSpacing) noexcept
      : font_(font), maxWidth_(maxWidth), letterSpacing_(letterSpacing) {}

  [[nodiscard]] std::vector<Line> run(std::string_view text) noexcept {
    while (!text.empty()) {
      const auto codepoint = PopCodepoint(text);
      if (codepoint == U'\n') {
        startLine();
      } else if (codepoint == U' ' || codepoint == U'\t') {
        addSpace(codepoint);
      } else if (codepoint != U'\r') {
        addVisible(codepoint);
      }
    }
    return std::move(lines_);
  }

 private:
  const FontData& font_;
  const f32 maxWidth_;
  const f32 letterSpacing_;

  std::vector<Line> lines_ = std::vector<Line>(1);
  f32 pen_ = 0;
  char32_t previous_ = 0;

  // The start of the current word, which moves to the next line if it doesn't fit.
  size_t wordStart_ = 0;
  f32 wordX_ = 0;
  f32 widthBeforeWord_ = 0;

  void startLine() noexcept {
    lines_.emplace_back();
    pen_ = 0;
    previous_ = 0;
    startWord();
  }

  void startWord() noexcept {
    wordStart_ = lines_.back().glyphs.size();
    wordX_ = pen_;
    widthBeforeWord_ = lines_.back().width;
  }

  void addSpace(char32_t codepoint) noexcept {
    if (const auto* glyph = font_.glyph(U' '); glyph != nullptr) {
      pen_ += (glyph->advance + letterSpacing_) * (codepoint == U'\t' ? SpacesPerTab : 1);
    }
    previous_ = U' ';
    startWord();
  }

  void addVisible(char32_t codepoint) noexcept {
    const auto* glyph = font_.glyph(codepoint);
    if (glyph == nullptr) {
      return;
    }
    pen_ += font_.kerning(previous_, codepoint);
    if (pen_ + glyph->advance > maxWidth_ && wordStart_ > 0) {
      wrapWord();
    }
    if (pen_ + glyph->advance > maxWidth_ && !lines_.back().glyphs.empty()) {
      startLine();
    }
    auto& line = lines_.back();
    line.glyphs.push_back({.glyph = glyph, .x = pen_});
    line.width = pen_ + glyph->advance;
    pen_ += glyph->advance + letterSpacing_;
    previous_ = codepoint;
  }

  void wrapWord() noexcept {
    auto& line = lines_.back();
    const auto start = line.glyphs.begin() + static_cast<std::ptrdiff_t>(wordStart_);
    Line next{.glyphs = {start, line.glyphs.end()}, .width = std::max(line.width - wordX_, 0.0f)};
    for (auto& placed : next.glyphs) {
      placed.x -= wordX_;
    }
    line.glyphs.erase(start, line.glyphs.end());
    line.width = widthBeforeWord_;
    pen_ -= wordX_;
    lines_.push_back(std::move(next));
    wordStart_ = 0;
    wordX_ = 0;
    widthBeforeWord_ = 0;
  }
};

// How much of the spare space goes before the text.
f32 AlignFactor(HorizontalAlign align) noexcept { return static_cast<f32>(align) / 2; }
f32 AlignFactor(VerticalAlign align) noexcept { return static_cast<f32>(align) / 2; }

}  // namespace

TextLayout LayoutText(const FontData& font, std::string_view text, const TextStyle& style) noexcept {
  TextLayout layout;
  if (text.empty() || style.size <= 0) {
    return layout;
  }

  // The tolerance stops text from wrapping when its box is exactly as wide as it is.
  constexpr f32 Tolerance = 1e-3f;
  const auto maxWidth = style.box.x > 0 ? (style.box.x / style.size) + Tolerance : std::numeric_limits<f32>::max();
  const auto lines = LineBreaker(font, maxWidth, style.letterSpacing).run(text);

  const auto& metrics = font.metrics();
  const auto lineHeight = metrics.lineHeight * style.lineSpacing * style.size;
  const auto height =
      (static_cast<f32>(lines.size() - 1) * lineHeight) + ((metrics.ascender + metrics.descender) * style.size);
  const auto top = (style.box.y - height) * AlignFactor(style.vertical);

  layout.lineCount = static_cast<u32>(lines.size());
  layout.bounds = {.min = {std::numeric_limits<f32>::max(), top},
                   .max = {std::numeric_limits<f32>::lowest(), top + height}};

  auto baseline = top + (metrics.ascender * style.size);
  for (const auto& line : lines) {
    const auto width = line.width * style.size;
    const auto left = (style.box.x - width) * AlignFactor(style.horizontal);
    layout.bounds.min.x = std::min(layout.bounds.min.x, left);
    layout.bounds.max.x = std::max(layout.bounds.max.x, left + width);

    for (const auto& [glyph, x] : line.glyphs) {
      if (glyph->quad.has_value()) {
        const glm::vec2 pen(left + (x * style.size), baseline);
        const auto& [bounds, uv] = *glyph->quad;
        layout.quads.push_back(
            {.bounds = {.min = pen + (bounds.min * style.size), .max = pen + (bounds.max * style.size)}, .uv = uv});
      }
    }
    baseline += lineHeight;
  }
  return layout;
}

}  // namespace uinta
