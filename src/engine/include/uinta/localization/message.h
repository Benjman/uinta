#ifndef SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_MESSAGE_H_
#define SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_MESSAGE_H_

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <limits>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include "uinta/types.h"

namespace uinta {

// Keys are `namespace:name`.
constexpr bool isValidMessageKey(std::string_view key) noexcept {
  const auto separator = key.find(':');
  return separator != std::string_view::npos && separator > 0 && separator + 1 < key.size();
}

// Lowercase letters, digits, and underscores, starting with a letter.
constexpr bool isValidPlaceholderName(std::string_view name) noexcept {
  constexpr auto isLetter = [](char c) { return c >= 'a' && c <= 'z'; };
  if (name.empty() || !isLetter(name.front())) {
    return false;
  }
  return std::ranges::all_of(name, [&](char c) { return isLetter(c) || (c >= '0' && c <= '9') || c == '_'; });
}

// A string literal that can be used as a template argument.
template <size_t N>
struct FixedString {
  char data[N]{};  // NOLINT(modernize-avoid-c-arrays)

  consteval FixedString(const char (&value)[N]) noexcept {  // NOLINT
    std::copy_n(value, N, data);
  }

  [[nodiscard]] constexpr std::string_view view() const noexcept { return {data, N - 1}; }
};

// An argument whose name is only checked at runtime. See `LocalizationSystem::getDynamicString()`.
struct TextArg {
  std::string_view name;
  std::variant<i64, f64, std::string_view> value;
};

namespace _ {

struct UnsupportedArgType {};

template <typename T>
inline constexpr bool IsParamType = std::same_as<T, i64> || std::same_as<T, f64> || std::same_as<T, std::string_view>;

// `i8` and `u8` are numbers here, so only the dedicated character types are excluded.
template <typename T>
inline constexpr bool IsCharacter = std::same_as<T, char> || std::same_as<T, wchar_t> || std::same_as<T, char8_t> ||
                                    std::same_as<T, char16_t> || std::same_as<T, char32_t>;

template <typename T>
consteval auto argType() noexcept {
  if constexpr (std::integral<T> && !std::same_as<T, bool> && !IsCharacter<T> && sizeof(T) <= sizeof(i64)) {
    return std::type_identity<i64>{};
  } else if constexpr (std::same_as<T, f32> || std::same_as<T, f64>) {
    return std::type_identity<f64>{};
  } else if constexpr (std::is_convertible_v<const T&, std::string_view> && !std::is_null_pointer_v<T>) {
    return std::type_identity<std::string_view>{};
  } else {
    return std::type_identity<UnsupportedArgType>{};
  }
}

template <typename T>
using ArgType = decltype(argType<std::remove_cv_t<T>>())::type;

void warnClamped(std::string_view argName) noexcept;

}  // namespace _

// Declares one placeholder of a `Message`.
template <FixedString ParamName, typename T>
struct Param {
  static_assert(isValidPlaceholderName(ParamName.view()),
                "Param names use lowercase letters, digits, and underscores, and start with a letter");
  static_assert(_::IsParamType<T>, "Param types must be i64, f64, or std::string_view");

  static constexpr std::string_view Name = ParamName.view();
  using Type = T;
};

// A value for one placeholder, created with `arg<"name">(value)`.
template <FixedString ArgName, typename T>
struct Arg {
  static constexpr std::string_view Name = ArgName.view();
  using Type = T;

  T value;
};

// Strings aren't copied, so pass the result directly to `getString()` rather than storing it.
template <FixedString Name, typename T>
[[nodiscard]] constexpr auto arg(const T& value) noexcept {
  using Type = _::ArgType<T>;
  if constexpr (std::same_as<Type, i64>) {
    if (std::cmp_greater(value, std::numeric_limits<i64>::max())) {
      _::warnClamped(Name.view());
      return Arg<Name, i64>{std::numeric_limits<i64>::max()};
    }
    return Arg<Name, i64>{static_cast<i64>(value)};
  } else if constexpr (std::same_as<Type, _::UnsupportedArgType>) {
    return Arg<Name, Type>{};  // Rejected by `getString()`, which can give a better error.
  } else {
    if constexpr (std::is_pointer_v<T>) {
      if (value == nullptr) {
        return Arg<Name, Type>{};
      }
    }
    return Arg<Name, Type>{static_cast<Type>(value)};
  }
}

namespace _ {

template <typename T>
inline constexpr bool IsParam = false;
template <FixedString Name, typename T>
inline constexpr bool IsParam<Param<Name, T>> = true;

template <typename T>
inline constexpr bool IsArg = false;
template <FixedString Name, typename T>
inline constexpr bool IsArg<Arg<Name, T>> = true;

template <size_t N>
constexpr bool hasDuplicates(const std::array<std::string_view, N>& names) noexcept {
  for (size_t i = 0; i < N; ++i) {
    for (size_t j = i + 1; j < N; ++j) {
      if (names[i] == names[j]) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace _

// Text with named placeholders. The key and the arguments are checked at compile time. The text itself can't be, so
// list each message in a test that calls `LocalizationSystem::validate()`.
template <typename... Params>
class Message {
  static_assert((_::IsParam<Params> && ...), "Message<...> only takes Param<\"name\", Type>");
  static_assert(!_::hasDuplicates(std::array<std::string_view, sizeof...(Params)>{Params::Name...}),
                "Message has two Params with the same name");

 public:
  static constexpr std::array<std::string_view, sizeof...(Params)> ParamNames{Params::Name...};

  consteval explicit Message(const char* key) : key_(key) {
    if (!isValidMessageKey(key_)) {
      throw "Message keys must have a namespace, such as \"game:item.name\"";
    }
  }

  [[nodiscard]] constexpr std::string_view key() const noexcept { return key_; }

 private:
  std::string_view key_;
};

enum class ArgsError : u8 {
  None,
  NotAnArg,
  Duplicate,
  Unknown,
  Missing,
  WrongType,
};

namespace _ {

template <typename MessageT, typename... Args>
struct ArgsCheck;

template <typename... Params, typename... Args>
struct ArgsCheck<Message<Params...>, Args...> {
  template <typename ArgT>
  static constexpr bool IsKnown = ((Params::Name == ArgT::Name) || ...);

  template <typename ParamT>
  static constexpr bool IsGiven = ((ParamT::Name == Args::Name) || ...);

  // True when the names differ, because only the parameter with the argument's name matters.
  template <typename ParamT, typename ArgT>
  static constexpr bool TypeMatches =
      ParamT::Name != ArgT::Name || std::same_as<typename ParamT::Type, typename ArgT::Type>;

  template <typename ArgT>
  static constexpr bool HasRightType = (TypeMatches<Params, ArgT> && ...);

  static consteval ArgsError check() noexcept {
    if constexpr (!(IsArg<Args> && ...)) {
      return ArgsError::NotAnArg;
    } else if constexpr (hasDuplicates(std::array<std::string_view, sizeof...(Args)>{Args::Name...})) {
      return ArgsError::Duplicate;
    } else if constexpr (!(IsKnown<Args> && ...)) {
      return ArgsError::Unknown;
    } else if constexpr (!(IsGiven<Params> && ...)) {
      return ArgsError::Missing;
    } else if constexpr (!(HasRightType<Args> && ...)) {
      return ArgsError::WrongType;
    } else {
      return ArgsError::None;
    }
  }
};

}  // namespace _

// The first problem with passing `Args` to `getString()` for a message of type `MessageT`.
template <typename MessageT, typename... Args>
inline constexpr ArgsError CheckArgs =
    _::ArgsCheck<std::remove_cvref_t<MessageT>, std::remove_cvref_t<Args>...>::check();

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_MESSAGE_H_
