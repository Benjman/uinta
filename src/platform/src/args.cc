#include "uinta/args.h"

#include <absl/strings/numbers.h>
#include <absl/strings/str_cat.h>
#include <absl/strings/str_format.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace uinta {

namespace {

std::string_view typeName(ArgType type) noexcept {
  switch (type) {
    case ArgType::Bool:
      return "true|false";
    case ArgType::Int:
      return "integer";
    case ArgType::Float:
      return "number";
    case ArgType::String:
      return "string";
  }
  return "";
}

bool matches(const ArgSpec& spec, std::string_view key) noexcept {
  if (key.starts_with("--")) {
    return key.substr(2) == spec.name;
  }
  return spec.shortName != '\0' && key.size() == 2 && key[0] == '-' && key[1] == spec.shortName;
}

}  // namespace

ArgsProcessor::ArgsProcessor(i32 argc, const char** argv, std::initializer_list<ArgSpec> appArgs) noexcept {
  for (const ArgSpec& spec : {ArgSpec(args::AppConfigFilePath), ArgSpec(args::Help), ArgSpec(args::Locale)}) {
    add(spec);
  }
  for (const auto& spec : appArgs) {
    add(spec);
  }

  std::vector<std::string> errors;
  for (i32 i = 1; i < argc; ++i) {
    if (auto error = process(argv[i]); !error.empty()) {
      errors.push_back(std::move(error));
    }
  }

  // Help comes first, because it's what someone who got the other arguments wrong needs.
  if (get(args::Help).value_or(false)) {
    // TODO: localize
    absl::PrintF("%s", usage(argv[0]));
    std::exit(EXIT_SUCCESS);
  }

  if (!errors.empty()) {
    for (const auto& error : errors) {
      absl::FPrintF(stderr, "%s\n", error);
    }
    absl::FPrintF(stderr, "Use --%s to list the available arguments.\n", args::Help.name);
    std::exit(EXIT_FAILURE);
  }
}

void ArgsProcessor::add(const ArgSpec& spec) noexcept {
  assert(!spec.name.empty() && !spec.name.starts_with('-') && spec.name.find('=') == std::string_view::npos &&
         "ArgsProcessor::add(): Invalid argument name!");
  assert(std::ranges::none_of(entries_,
                              [&](const Entry& entry) {
                                return entry.spec.name == spec.name ||
                                       (spec.shortName != '\0' && entry.spec.shortName == spec.shortName);
                              }) &&
         "ArgsProcessor::add(): Argument name is already in use!");
  entries_.push_back({.spec = spec, .value = std::nullopt});
}

std::string ArgsProcessor::process(std::string_view token) noexcept {
  const auto separator = token.find('=');
  const auto key = token.substr(0, separator);

  const auto entry = std::ranges::find_if(entries_, [&](const Entry& entry) { return matches(entry.spec, key); });
  if (entry == entries_.end()) {
    return absl::StrFormat("Unknown argument '%s'", token);
  }
  if (entry->value.has_value()) {
    return absl::StrFormat("Argument '--%s' was given more than once", entry->spec.name);
  }

  std::string_view value = "true";
  if (separator != std::string_view::npos) {
    value = token.substr(separator + 1);
  } else if (entry->spec.type != ArgType::Bool) {
    return absl::StrFormat("Argument '%s' needs a value: %s=<%s>", key, key, typeName(entry->spec.type));
  }

  if (!isValid(entry->spec.type, value)) {
    return absl::StrFormat("Invalid value '%s' for argument '%s': expected <%s>", value, key,
                           typeName(entry->spec.type));
  }
  entry->value = std::string(value);
  return "";
}

std::string ArgsProcessor::usage(std::string_view program) const noexcept {
  std::vector<std::string> names;
  size_t width = 0;
  for (const auto& [spec, _] : entries_) {
    auto name = spec.shortName != '\0' ? absl::StrFormat("-%c, ", spec.shortName) : std::string(4, ' ');
    absl::StrAppend(&name, "--", spec.name);
    if (spec.type != ArgType::Bool) {
      absl::StrAppend(&name, "=<", typeName(spec.type), ">");
    }
    width = std::max(width, name.size());
    names.push_back(std::move(name));
  }

  auto result = absl::StrFormat("Usage: %s [arguments]\n\n", program);
  for (size_t i = 0; i < entries_.size(); ++i) {
    absl::StrAppendFormat(&result, "  %-*s  %s\n", static_cast<int>(width), names[i], entries_[i].spec.help);
  }
  return result;
}

const std::string* ArgsProcessor::find(const ArgSpec& spec) const noexcept {
  const auto entry = std::ranges::find_if(
      entries_, [&](const Entry& entry) { return entry.spec.name == spec.name && entry.spec.type == spec.type; });
  assert(entry != entries_.end() && "ArgsProcessor::get(): Argument was not registered!");
  return entry != entries_.end() && entry->value.has_value() ? &*entry->value : nullptr;
}

bool ArgsProcessor::parse(std::string_view value, bool* out) noexcept { return absl::SimpleAtob(value, out); }

bool ArgsProcessor::parse(std::string_view value, i32* out) noexcept { return absl::SimpleAtoi(value, out); }

bool ArgsProcessor::parse(std::string_view value, f32* out) noexcept { return absl::SimpleAtof(value, out); }

bool ArgsProcessor::parse(std::string_view value, std::string* out) noexcept {
  *out = value;
  return true;
}

bool ArgsProcessor::isValid(ArgType type, std::string_view value) noexcept {
  const auto canParse = [value]<ArgValue T>(T out) { return parse(value, &out); };
  switch (type) {
    case ArgType::Bool:
      return canParse(false);
    case ArgType::Int:
      return canParse(i32{});
    case ArgType::Float:
      return canParse(f32{});
    case ArgType::String:
      return true;
  }
  return false;
}

}  // namespace uinta
