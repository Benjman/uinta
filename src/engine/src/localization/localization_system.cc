#include "uinta/localization/localization_system.h"

#include <absl/log/log.h>
#include <absl/strings/str_cat.h>
#include <absl/strings/str_format.h>
#include <absl/strings/str_join.h>
#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "./text_pattern.h"
#include "uinta/file.h"
#include "uinta/status.h"

namespace uinta {

namespace {

constexpr std::string_view EngineSource = "localization/uinta";

using TextMap = std::map<std::string, TextPattern, std::less<>>;

StatusOr<TextMap> parseTexts(const std::string& content, const std::string& path) noexcept {
  const auto skip = [&path](std::string_view key, std::string_view reason) {
    LOG(WARNING) << absl::StrFormat("LocalizationSystem: skipping '%s' in '%s': %s.", key, path, reason);
  };

  try {
    TextMap texts;
    const YAML::Node root = YAML::Load(content);
    if (root.IsNull()) {  // Empty, or only comments
      return texts;
    }
    if (!root.IsMap()) {
      return InvalidArgumentError(absl::StrFormat("Expected a map of keys to text in '%s'", path));
    }
    for (const auto& entry : root) {
      if (!entry.first.IsScalar()) {
        skip("<non-text key>", "keys must be text");
        continue;
      }
      const auto& key = entry.first.Scalar();
      if (!isValidMessageKey(key)) {
        skip(key, "keys must have a namespace, such as 'game:item.name'");
        continue;
      }
      if (!entry.second.IsScalar()) {
        skip(key, "the value isn't text; is it missing quotes?");
        continue;
      }
      if (texts.contains(key)) {
        skip(key, "duplicate key, keeping the first");
        continue;
      }
      auto pattern = TextPattern::Parse(entry.second.Scalar());
      if (!pattern.ok()) {
        skip(key, pattern.status().message());
        continue;
      }
      texts.emplace(key, *std::move(pattern));
    }
    return texts;
  } catch (const YAML::Exception& e) {
    return InvalidArgumentError(absl::StrFormat("Failed to parse '%s': %s", path, e.what()));
  }
}

// Returns nullopt if the file doesn't exist.
StatusOr<std::optional<TextMap>> loadTexts(const std::filesystem::path& path) noexcept {
  std::error_code ec;
  const auto type = std::filesystem::status(path, ec).type();
  if (type == std::filesystem::file_type::not_found) {
    return std::nullopt;
  }
  if (type != std::filesystem::file_type::regular) {
    return InvalidArgumentError(
        absl::StrFormat("Failed to read '%s': %s", path.string(), ec ? ec.message() : "not a regular file"));
  }
  std::string content;
  if (auto status = ReadFile(path, content); !status.ok()) {
    return status;
  }
  auto texts = parseTexts(content, path.string());
  if (!texts.ok()) {
    return texts.status();
  }
  return *std::move(texts);
}

void merge(TextMap* into, TextMap from) noexcept {
  for (auto& [key, pattern] : from) {
    into->insert_or_assign(key, std::move(pattern));
  }
}

}  // namespace

namespace _ {

void warnClamped(std::string_view argName) noexcept {
  LOG(WARNING) << absl::StrFormat("LocalizationSystem: argument '%s' is too large for i64 and was clamped.", argName);
}

}  // namespace _

struct LocalizationSystem::Texts {
  TextMap fallback;
  TextMap requested;  // Empty when the requested locale is the fallback
};

LocalizationSystem::LocalizationSystem(Engine* engine, Locale locale) noexcept
    : serviceHandle_(engine, this), locale_(std::move(locale)), texts_(std::make_unique<Texts>()) {
  const auto directory = FindFile(EngineSource);
  if (!directory.has_value()) {
    LOG(ERROR) << absl::StrFormat("LocalizationSystem: failed to find '%s'. Engine text will be shown as keys.",
                                  EngineSource);
    return;
  }
  if (auto status = addSource(*directory); !status.ok()) {
    LOG(ERROR) << absl::StrFormat("LocalizationSystem: %s. Engine text will be shown as keys.", status.message());
  }
}

LocalizationSystem::~LocalizationSystem() noexcept = default;

Status LocalizationSystem::addSource(const std::filesystem::path& directory) noexcept {
  const Locale fallbackLocale;
  const auto pathFor = [&directory](const Locale& locale) { return directory / absl::StrCat(locale.tag(), ".yml"); };

  auto fallback = loadTexts(pathFor(fallbackLocale));
  if (!fallback.ok()) {
    return fallback.status();
  }
  StatusOr<std::optional<TextMap>> requested = std::nullopt;
  if (locale_ != fallbackLocale) {
    requested = loadTexts(pathFor(locale_));
    if (!requested.ok()) {
      return requested.status();
    }
  }

  if (!fallback->has_value() && !requested->has_value()) {
    return NotFoundError(
        absl::StrFormat("No text for '%s' or '%s' in '%s'", locale_.tag(), fallbackLocale.tag(), directory.string()));
  }
  if (locale_ != fallbackLocale && !requested->has_value()) {
    LOG(WARNING) << absl::StrFormat("LocalizationSystem: no '%s' text in '%s', using '%s'.", locale_.tag(),
                                    directory.string(), fallbackLocale.tag());
  }

  // Nothing can fail from here on.
  std::vector<std::string> changedKeys;
  size_t count = 0;
  const auto apply = [&](TextMap* into, std::optional<TextMap> from) {
    if (!from.has_value()) {
      return;
    }
    count += from->size();
    for (const auto& [key, pattern] : *from) {
      changedKeys.push_back(key);
    }
    merge(into, *std::move(from));
  };
  apply(&texts_->fallback, *std::move(fallback));
  apply(&texts_->requested, *std::move(requested));

  // Either side may have come from an earlier source, so this has to look at the merged text.
  std::ranges::sort(changedKeys);
  changedKeys.erase(std::ranges::unique(changedKeys).begin(), changedKeys.end());
  for (const auto& key : changedKeys) {
    const auto original = texts_->fallback.find(key);
    const auto translation = texts_->requested.find(key);
    if (original == texts_->fallback.end() || translation == texts_->requested.end()) {
      continue;
    }
    for (const auto& name : translation->second.placeholders()) {
      if (!std::ranges::binary_search(original->second.placeholders(), name)) {
        LOG(WARNING) << absl::StrFormat("LocalizationSystem: '%s' uses '{%s}' in '%s', but not in '%s'.", key, name,
                                        locale_.tag(), fallbackLocale.tag());
      }
    }
  }

  LOG(INFO) << absl::StrFormat("LocalizationSystem: loaded %d strings from '%s'.", count, directory.string());
  return OkStatus();
}

std::string LocalizationSystem::getDynamicString(std::string_view key, std::span<const TextArg> args) const noexcept {
  const auto* pattern = find(key);
  if (pattern == nullptr) {
    warnOnce(std::string(key), absl::StrFormat("missing text for '%s' in locale '%s'", key, locale_.tag()));
    return std::string(key);
  }
  std::vector<std::string_view> missing;
  auto text = pattern->format(args, &missing);
  for (const auto name : missing) {
    warnOnce(absl::StrCat(key, "{", name, "}"), absl::StrFormat("no argument for '{%s}' in '%s'", name, key));
  }
  return text;
}

const TextPattern* LocalizationSystem::find(std::string_view key) const noexcept {
  for (const auto* texts : {&texts_->requested, &texts_->fallback}) {
    if (const auto it = texts->find(key); it != texts->end()) {
      return &it->second;
    }
  }
  return nullptr;
}

Status LocalizationSystem::validateAll(std::span<const Declaration> declarations) const noexcept {
  std::vector<std::string> problems;
  for (const auto& declaration : declarations) {
    const auto it = texts_->fallback.find(declaration.key);
    if (it == texts_->fallback.end()) {
      problems.push_back(absl::StrFormat("'%s' has no '%s' text", declaration.key, Locale().tag()));
      continue;
    }
    const auto& used = it->second.placeholders();
    for (const auto name : declaration.placeholders) {
      if (std::ranges::find(used, name) == used.end()) {
        problems.push_back(absl::StrFormat("'%s' declares '%s', but its text doesn't use it", declaration.key, name));
      }
    }
    for (const auto& name : used) {
      if (std::ranges::find(declaration.placeholders, name) == declaration.placeholders.end()) {
        problems.push_back(absl::StrFormat("'%s' uses '{%s}', but doesn't declare it", declaration.key, name));
      }
    }
  }
  if (problems.empty()) {
    return OkStatus();
  }
  return FailedPreconditionError(absl::StrJoin(problems, "\n"));
}

void LocalizationSystem::warnOnce(std::string id, std::string_view message) const noexcept {
  {
    std::scoped_lock lock(warnedMutex_);
    if (!warned_.insert(std::move(id)).second) {
      return;
    }
  }
  LOG(WARNING) << absl::StrFormat("LocalizationSystem: %s.", message);
}

}  // namespace uinta
