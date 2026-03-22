#ifndef SRC_ENGINE_TEST_INCLUDE_UINTA_MOCK_MOCK_FONT_H_
#define SRC_ENGINE_TEST_INCLUDE_UINTA_MOCK_MOCK_FONT_H_

#include <string>

namespace uinta {

// Every character is half an em wide. Lines are 1.5 em apart, and reach 1 em above the baseline and 0.25 em below it.
inline std::string MockFontJson() noexcept {
  return R"({
    "atlas": {"type": "msdf", "distanceRange": 4, "size": 32, "width": 100, "height": 200, "yOrigin": "bottom"},
    "metrics": {"emSize": 1, "lineHeight": 1.5, "ascender": 1, "descender": -0.25},
    "glyphs": [
      {"unicode": 32, "advance": 0.5},
      {"unicode": 63, "advance": 0.5, "planeBounds": {"left": 0, "bottom": 0, "right": 0.5, "top": 1},
       "atlasBounds": {"left": 90, "bottom": 0, "right": 100, "top": 20}},
      {"unicode": 97, "advance": 0.5, "planeBounds": {"left": 0.1, "bottom": -0.2, "right": 0.4, "top": 0.8},
       "atlasBounds": {"left": 10, "bottom": 150, "right": 20, "top": 200}},
      {"unicode": 98, "advance": 0.5, "planeBounds": {"left": 0, "bottom": 0, "right": 0.5, "top": 1},
       "atlasBounds": {"left": 0, "bottom": 0, "right": 10, "top": 20}},
      {"unicode": 233, "advance": 0.5, "planeBounds": {"left": 0, "bottom": 0, "right": 0.5, "top": 1},
       "atlasBounds": {"left": 50, "bottom": 0, "right": 60, "top": 20}}
    ],
    "kerning": [{"unicode1": 97, "unicode2": 98, "advance": -0.1}]
  })";
}

}  // namespace uinta

#endif  // SRC_ENGINE_TEST_INCLUDE_UINTA_MOCK_MOCK_FONT_H_
