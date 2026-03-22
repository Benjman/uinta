#include "uinta/text/utf8.h"

#include <cassert>
#include <cstddef>

#include "uinta/types.h"

namespace uinta {

char32_t PopCodepoint(std::string_view& text) noexcept {
  assert(!text.empty() && "There is no code point to read.");
  const auto lead = static_cast<u8>(text.front());

  size_t length = 0;
  char32_t codepoint = 0;
  char32_t smallest = 0;  // Anything below this should have used a shorter encoding.
  if (lead < 0x80) {
    text.remove_prefix(1);
    return lead;
  }
  if ((lead & 0xE0) == 0xC0) {
    length = 2;
    codepoint = lead & 0x1F;
    smallest = 0x80;
  } else if ((lead & 0xF0) == 0xE0) {
    length = 3;
    codepoint = lead & 0x0F;
    smallest = 0x800;
  } else if ((lead & 0xF8) == 0xF0) {
    length = 4;
    codepoint = lead & 0x07;
    smallest = 0x10000;
  }

  bool isValid = length != 0 && length <= text.size();
  for (size_t i = 1; isValid && i < length; ++i) {
    const auto next = static_cast<u8>(text[i]);
    isValid = (next & 0xC0) == 0x80;
    codepoint = (codepoint << 6) | (next & 0x3F);
  }
  const bool isSurrogate = codepoint >= 0xD800 && codepoint <= 0xDFFF;
  if (!isValid || codepoint < smallest || codepoint > 0x10FFFF || isSurrogate) {
    text.remove_prefix(1);
    return ReplacementCharacter;
  }

  text.remove_prefix(length);
  return codepoint;
}

}  // namespace uinta
