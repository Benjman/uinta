#ifndef SRC_ENGINE_SRC_LOCALIZATION_TEXT_PATTERN_H_
#define SRC_ENGINE_SRC_LOCALIZATION_TEXT_PATTERN_H_

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "uinta/localization/message.h"
#include "uinta/status.h"

namespace uinta {

// Localized text, split into literals and `{name}` placeholders. `{{` and `}}` are literal braces.
class TextPattern {
 public:
  static StatusOr<TextPattern> Parse(std::string_view text) noexcept;

  // A placeholder without an argument is written as `{name}`, and its name is appended to `missing`. Those names point
  // into this pattern. Values are never scanned for placeholders.
  [[nodiscard]] std::string format(std::span<const TextArg> args,
                                   std::vector<std::string_view>* missing) const noexcept;

  // Sorted, without duplicates.
  [[nodiscard]] const std::vector<std::string>& placeholders() const noexcept { return placeholders_; }

 private:
  struct Piece {
    std::string text;  // The name, for a placeholder
    bool isPlaceholder;
  };

  std::vector<Piece> pieces_;
  std::vector<std::string> placeholders_;
};

}  // namespace uinta

#endif  // SRC_ENGINE_SRC_LOCALIZATION_TEXT_PATTERN_H_
