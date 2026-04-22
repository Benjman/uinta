#include "./text_pattern.h"

#include <absl/strings/str_cat.h>
#include <absl/strings/str_format.h>

#include <algorithm>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "uinta/status.h"

namespace uinta {

namespace {

// At most two decimals, without trailing zeros.
std::string formatFloat(f64 value) noexcept {
  auto text = absl::StrFormat("%.2f", value);
  if (text.find('.') != std::string::npos) {  // Not infinity or NaN
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') {
      text.pop_back();
    }
  }
  return text == "-0" ? "0" : text;
}

void appendValue(std::string* out, const TextArg& arg) noexcept {
  std::visit(
      [out](const auto& value) {
        if constexpr (std::is_same_v<std::decay_t<decltype(value)>, f64>) {
          absl::StrAppend(out, formatFloat(value));
        } else {
          absl::StrAppend(out, value);
        }
      },
      arg.value);
}

}  // namespace

StatusOr<TextPattern> TextPattern::Parse(std::string_view text) noexcept {
  TextPattern pattern;
  std::string literal;
  const auto flushLiteral = [&] {
    if (!literal.empty()) {
      pattern.pieces_.push_back({.text = std::exchange(literal, {}), .isPlaceholder = false});
    }
  };

  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c != '{' && c != '}') {
      literal.push_back(c);
      continue;
    }
    if (i + 1 < text.size() && text[i + 1] == c) {
      literal.push_back(c);
      ++i;
      continue;
    }
    if (c == '}') {
      return InvalidArgumentError("'}' without a matching '{'; write '}}' for a literal brace");
    }
    const auto end = text.find('}', i);
    if (end == std::string_view::npos) {
      return InvalidArgumentError("'{' without a matching '}'; write '{{' for a literal brace");
    }
    const auto name = text.substr(i + 1, end - i - 1);
    if (name.find(':') != std::string_view::npos) {
      return InvalidArgumentError(absl::StrFormat("format specifiers aren't supported, in '{%s}'", name));
    }
    if (!isValidPlaceholderName(name)) {
      return InvalidArgumentError(absl::StrFormat("invalid placeholder name '{%s}'", name));
    }
    flushLiteral();
    pattern.pieces_.push_back({.text = std::string(name), .isPlaceholder = true});
    pattern.placeholders_.emplace_back(name);
    i = end;
  }
  flushLiteral();

  auto& names = pattern.placeholders_;
  std::ranges::sort(names);
  names.erase(std::ranges::unique(names).begin(), names.end());
  return pattern;
}

std::string TextPattern::format(std::span<const TextArg> args, std::vector<std::string_view>* missing) const noexcept {
  std::string out;
  for (const auto& piece : pieces_) {
    if (!piece.isPlaceholder) {
      out += piece.text;
      continue;
    }
    if (const auto arg = std::ranges::find(args, piece.text, &TextArg::name); arg != args.end()) {
      appendValue(&out, *arg);
    } else {
      absl::StrAppend(&out, "{", piece.text, "}");
      missing->push_back(piece.text);
    }
  }
  return out;
}

}  // namespace uinta
