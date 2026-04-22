#ifndef SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALE_H_
#define SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALE_H_

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace uinta {

// A normalized locale tag, such as `en-us`. A default-constructed `Locale` is `en-us`.
class Locale {
 public:
  Locale() noexcept = default;

  // Lowercases `tag` and replaces `_` with `-`. Returns nullopt unless the result is letters and digits, with single
  // hyphens between them. Tags are used in file names, so this must never let a path separator or `.` through.
  static std::optional<Locale> Parse(std::string_view tag) noexcept {
    std::string normalized;
    normalized.reserve(tag.size());
    for (char c : tag) {
      if (c >= 'A' && c <= 'Z') {
        c = static_cast<char>(c - 'A' + 'a');
      } else if (c == '_') {
        c = '-';
      }
      const bool isHyphen = c == '-';
      const bool isAlphanumeric = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
      if (!isHyphen && !isAlphanumeric) {
        return std::nullopt;
      }
      if (isHyphen && (normalized.empty() || normalized.back() == '-')) {
        return std::nullopt;
      }
      normalized.push_back(c);
    }
    if (normalized.empty() || normalized.back() == '-') {
      return std::nullopt;
    }
    return Locale(std::move(normalized));
  }

  [[nodiscard]] const std::string& tag() const noexcept { return tag_; }

  bool operator==(const Locale&) const noexcept = default;

 private:
  explicit Locale(std::string tag) noexcept : tag_(std::move(tag)) {}

  std::string tag_ = "en-us";
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALE_H_
