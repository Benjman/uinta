#ifndef SRC_PLATFORM_INCLUDE_UINTA_ARGS_H_
#define SRC_PLATFORM_INCLUDE_UINTA_ARGS_H_

#include <concepts>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "uinta/types.h"

namespace uinta {

enum class ArgType : u8 { Bool, Int, Float, String };

template <typename T>
concept ArgValue =
    std::same_as<T, bool> || std::same_as<T, i32> || std::same_as<T, f32> || std::same_as<T, std::string>;

// Type-erased form of `CliArg<T>`.
struct ArgSpec {
  std::string_view name;
  char shortName;
  std::string_view help;
  ArgType type;
};

// Declares a command-line argument, for example:
//
//   constexpr uinta::CliArg<bool> Bot{.name = "bot", .help = "Play against a bot"};
//
// `name` and `help` aren't copied, so they must outlive the `ArgsProcessor`. String literals are fine.
template <ArgValue T>
struct CliArg {
  std::string_view name;  // Without the leading dashes
  char shortName = '\0';  // Optional single-dash alias
  std::string_view help;

  constexpr operator ArgSpec() const noexcept {
    return {.name = name, .shortName = shortName, .help = help, .type = type()};
  }

 private:
  static constexpr ArgType type() noexcept {
    if constexpr (std::same_as<T, bool>) {
      return ArgType::Bool;
    } else if constexpr (std::same_as<T, i32>) {
      return ArgType::Int;
    } else if constexpr (std::same_as<T, f32>) {
      return ArgType::Float;
    } else {
      return ArgType::String;
    }
  }
};

// Arguments that every Uinta program accepts.
namespace args {

inline constexpr CliArg<std::string> AppConfigFilePath{
    .name = "opt",
    .shortName = 'o',
    .help = "Path of the app config file",
};
inline constexpr CliArg<bool> Help{
    .name = "help",
    .shortName = 'h',
    .help = "Print this message and exit",
};
inline constexpr CliArg<std::string> Locale{
    .name = "locale",
    .help = "Display locale",
};

}  // namespace args

// Parses `--name=value` and `-n=value`. A `bool` argument may omit its value, which means true.
//
// Construction exits the process with a failure code if an argument is unknown, repeated, or has an invalid value. It
// exits successfully after printing the usage if `--help` is present.
class ArgsProcessor {
 public:
  // `argv[0]` is the program name. `appArgs` are accepted in addition to the ones in `uinta::args`.
  ArgsProcessor(i32 argc, const char** argv, std::initializer_list<ArgSpec> appArgs = {}) noexcept;

  // Returns `std::nullopt` if the argument wasn't given. `arg` must have been registered at construction.
  template <ArgValue T>
  [[nodiscard]] std::optional<T> get(const CliArg<T>& arg) const noexcept {
    const auto* value = find(arg);
    T result{};
    if (value == nullptr || !parse(*value, &result)) {
      return std::nullopt;
    }
    return result;
  }

 private:
  struct Entry {
    ArgSpec spec;
    std::optional<std::string> value;
  };

  std::vector<Entry> entries_;

  void add(const ArgSpec&) noexcept;

  // Returns an error message, or an empty string on success.
  std::string process(std::string_view token) noexcept;

  [[nodiscard]] std::string usage(std::string_view program) const noexcept;

  [[nodiscard]] const std::string* find(const ArgSpec&) const noexcept;

  static bool parse(std::string_view, bool*) noexcept;
  static bool parse(std::string_view, i32*) noexcept;
  static bool parse(std::string_view, f32*) noexcept;
  static bool parse(std::string_view, std::string*) noexcept;

  static bool isValid(ArgType, std::string_view) noexcept;
};

}  // namespace uinta

#endif  // SRC_PLATFORM_INCLUDE_UINTA_ARGS_H_
