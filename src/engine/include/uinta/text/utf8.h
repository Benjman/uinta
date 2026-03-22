#ifndef SRC_ENGINE_INCLUDE_UINTA_TEXT_UTF8_H_
#define SRC_ENGINE_INCLUDE_UINTA_TEXT_UTF8_H_

#include <string_view>

namespace uinta {

// Stands in for anything that can't be decoded or displayed.
constexpr char32_t ReplacementCharacter = 0xFFFD;

// Removes the first code point from `text` and returns it. Invalid bytes are consumed one at a time, each as a
// `ReplacementCharacter`. `text` must not be empty.
[[nodiscard]] char32_t PopCodepoint(std::string_view& text) noexcept;

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_TEXT_UTF8_H_
