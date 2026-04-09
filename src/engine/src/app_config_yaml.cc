#include "uinta/app_config_yaml.h"

#include <absl/log/log.h>
#include <absl/status/status.h>
#include <absl/strings/numbers.h>
#include <absl/strings/str_format.h>
#include <absl/strings/str_split.h>
#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include "uinta/args.h"
#include "uinta/dirs.h"
#include "uinta/file.h"
#include "uinta/status.h"

namespace uinta {

constexpr auto Separator = ' ';

std::filesystem::path AppConfigYamlImpl::DefaultPath() noexcept {
  return GetDir<DirType::DataDir>().value_or("") / "uinta/config.yml";
}

AppConfigYamlImpl::AppConfigYamlImpl(const ArgsProcessor* args, const std::filesystem::path& path) noexcept
    : AppConfig(path, args) {
  std::string content;
  if (auto readStatus = ReadFile(filePath(), content); !readStatus.ok()) {
    LOG(FATAL) << readStatus.message();
  }

  if (!parse(content)) {
    backUpFile();
    resetToDefaults();
    return;
  }

  // Read schema version from top level (0 = legacy/absent/invalid)
  if (const auto version = std::as_const(rootNode_)["schemaVersion"]; version.IsDefined()) {
    schemaVersion_ = version.as<i32>(0);
  }

  enforceSchemaVersion();
}

bool AppConfigYamlImpl::parse(const std::string& content) noexcept {
  try {
    rootNode_ = YAML::Load(content);
  } catch (const YAML::Exception& e) {
    LOG(ERROR) << absl::StrFormat("AppConfig '%s' is not valid YAML: %s", filePath(), e.what());
    return false;
  }
  if (rootNode_.IsNull()) {  // Empty file
    rootNode_ = YAML::Node(YAML::NodeType::Map);
  }
  if (!rootNode_.IsMap()) {
    LOG(ERROR) << absl::StrFormat("AppConfig '%s' is not a YAML map.", filePath());
    return false;
  }
  return true;
}

void AppConfigYamlImpl::backUpFile() noexcept {
  const auto backupPath = filePath() + ".bak";
  std::error_code ec;
  std::filesystem::copy_file(filePath(), backupPath, std::filesystem::copy_options::overwrite_existing, ec);
  if (ec) {
    isFlushAllowed_ = false;
    LOG(ERROR) << absl::StrFormat("Failed to back up AppConfig to '%s', so it won't be overwritten: %s", backupPath,
                                  ec.message());
    return;
  }
  LOG(WARNING) << absl::StrFormat("Using defaults. The unreadable AppConfig was copied to '%s'.", backupPath);
}

void AppConfigYamlImpl::resetToDefaults() noexcept {
  YAML::Node defaults(YAML::NodeType::Map);
  defaults["schemaVersion"] = CurrentSchemaVersion;
  if (rootNode_.IsMap()) {
    if (const auto client = std::as_const(rootNode_)[ClientSection]; client.IsDefined()) {
      defaults[ClientSection] = YAML::Clone(client);
    }
  }
  rootNode_ = defaults;
  schemaVersion_ = CurrentSchemaVersion;
}

std::optional<YAML::Node> findByKey(const YAML::Node* rootNode, const std::string& key) noexcept {
  const std::vector<std::string> keys = absl::StrSplit(key, '.');
  auto node = *rootNode;
  for (const auto& k : keys) {
    // Indexing a scalar throws.
    if (!node.IsMap()) {
      return std::nullopt;
    }
    // The non-const `operator[]` would insert missing keys.
    const auto child = std::as_const(node)[k];
    if (!child.IsDefined()) {
      return std::nullopt;
    }
    // NOTE: `YAML::Node::reset(...)` called to ensure the root node remains
    // unchanged. See https://github.com/jbeder/yaml-cpp/issues/208
    node.reset(child);
  }
  return node;
}

void logInvalidValue(const std::string& key) noexcept {
  LOG(WARNING) << absl::StrFormat("AppConfig value for key '%s' is invalid.", key);
}

template <typename T>
std::optional<T> getVal(const YAML::Node* rootNode, const std::string& key) noexcept {
  const auto node = findByKey(rootNode, key);
  if (!node.has_value()) {
    LOG(WARNING) << absl::StrFormat("AppConfig not found for key '%s'.", key);
    return std::nullopt;
  }
  try {
    return node->as<T>();
  } catch (const YAML::Exception&) {
    logInvalidValue(key);
    return std::nullopt;
  }
}

// Reads `N` space-separated numbers. `ptr` is only written to if all of them are valid.
template <size_t N, typename T>
std::optional<T*> getArray(const YAML::Node* rootNode, const std::string& key, T* ptr) noexcept {
  const auto str = getVal<std::string>(rootNode, key);
  if (!str.has_value()) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(*str, Separator, absl::SkipEmpty());
  std::array<T, N> values;
  bool isValid = parts.size() >= N;
  for (size_t i = 0; isValid && i < N; i++) {
    if constexpr (std::is_floating_point_v<T>) {
      isValid = absl::SimpleAtof(parts[i], &values[i]);
    } else {
      isValid = absl::SimpleAtoi(parts[i], &values[i]);
    }
  }
  if (!isValid) {
    logInvalidValue(key);
    return std::nullopt;
  }
  std::ranges::copy(values, ptr);
  return ptr;
}

std::optional<std::string> AppConfigYamlImpl::getString(std::string key) const noexcept {
  return getVal<std::string>(&rootNode_, key);
}

std::optional<bool> AppConfigYamlImpl::getBoolean(std::string key) const noexcept {
  return getVal<bool>(&rootNode_, key);
}

std::optional<i32> AppConfigYamlImpl::getInt(std::string key) const noexcept { return getVal<i32>(&rootNode_, key); }

std::optional<i32*> AppConfigYamlImpl::getInt2(std::string key, i32* ptr) const noexcept {
  return getArray<2>(&rootNode_, key, ptr);
}

std::optional<i32*> AppConfigYamlImpl::getInt3(std::string key, i32* ptr) const noexcept {
  return getArray<3>(&rootNode_, key, ptr);
}

std::optional<i32*> AppConfigYamlImpl::getInt4(std::string key, i32* ptr) const noexcept {
  return getArray<4>(&rootNode_, key, ptr);
}

std::optional<f32> AppConfigYamlImpl::getFloat(std::string key) const noexcept { return getVal<f32>(&rootNode_, key); }

template <typename T>
std::optional<std::vector<T>> getList(const YAML::Node* rootNode, const std::string& key) noexcept {
  auto opt = findByKey(rootNode, key);
  if (!opt.has_value()) {
    LOG(WARNING) << absl::StrFormat("AppConfig not found for key '%s'.", key);
    return std::nullopt;
  }
  const auto& node = opt.value();
  if (!node.IsSequence()) {
    LOG(WARNING) << absl::StrFormat("AppConfig key '%s' is not a sequence.", key);
    return std::nullopt;
  }
  std::vector<T> result;
  result.reserve(node.size());
  try {
    for (const auto& item : node) {
      result.push_back(item.template as<T>());
    }
  } catch (const YAML::Exception&) {
    logInvalidValue(key);
    return std::nullopt;
  }
  return result;
}

std::optional<std::vector<std::string>> AppConfigYamlImpl::getStringList(std::string key) const noexcept {
  return getList<std::string>(&rootNode_, key);
}

std::optional<std::vector<i32>> AppConfigYamlImpl::getIntList(std::string key) const noexcept {
  return getList<i32>(&rootNode_, key);
}

std::optional<std::vector<f32>> AppConfigYamlImpl::getFloatList(std::string key) const noexcept {
  return getList<f32>(&rootNode_, key);
}

std::optional<f32*> AppConfigYamlImpl::getFloat2(std::string key, f32* ptr) const noexcept {
  return getArray<2>(&rootNode_, key, ptr);
}

std::optional<f32*> AppConfigYamlImpl::getFloat3(std::string key, f32* ptr) const noexcept {
  return getArray<3>(&rootNode_, key, ptr);
}

std::optional<f32*> AppConfigYamlImpl::getFloat4(std::string key, f32* ptr) const noexcept {
  return getArray<4>(&rootNode_, key, ptr);
}

// Fails if part of the path already holds a value that isn't a map, rather than discarding that value.
StatusOr<YAML::Node> findOrCreateByKey(YAML::Node* rootNode, const std::string& key) noexcept {
  const std::vector<std::string> keys = absl::StrSplit(key, '.');
  auto node = *rootNode;
  for (const auto& k : keys) {
    if (!node.IsMap() && !node.IsNull()) {
      return InvalidArgumentError(
          absl::StrFormat("Can't set AppConfig key '%s': the parent of '%s' is not a map.", key, k));
    }
    if (!std::as_const(node)[k].IsDefined()) {
      node[k] = YAML::Node(YAML::NodeType::Map);
    }
    node.reset(node[k]);
  }
  return node;
}

template <typename T>
Status setNodeValue(YAML::Node* rootNode, const std::string& key, const T& value) noexcept {
  auto node = findOrCreateByKey(rootNode, key);
  if (!node.ok()) {
    return node.status();
  }
  *node = value;
  return OkStatus();
}

Status AppConfigYamlImpl::setString(std::string key, std::string value) noexcept {
  return setNodeValue(&rootNode_, key, value);
}

Status AppConfigYamlImpl::setBoolean(std::string key, bool value) noexcept {
  return setNodeValue(&rootNode_, key, std::string(value ? "true" : "false"));
}

Status AppConfigYamlImpl::setInt(std::string key, i32 value) noexcept { return setNodeValue(&rootNode_, key, value); }

Status AppConfigYamlImpl::setInt2(std::string key, i32* value) noexcept {
  std::string v;
  for (auto i = 0; i < 2; i++) {
    v += absl::StrFormat("%i", value[i]);
    if (i != 1) {
      v += Separator;
    }
  }
  return setNodeValue(&rootNode_, key, v);
}

Status AppConfigYamlImpl::setInt3(std::string key, i32* value) noexcept {
  std::string v;
  for (auto i = 0; i < 3; i++) {
    v += absl::StrFormat("%i", value[i]);
    if (i != 2) {
      v += Separator;
    }
  }
  return setNodeValue(&rootNode_, key, v);
}

Status AppConfigYamlImpl::setInt4(std::string key, i32* value) noexcept {
  std::string v;
  for (auto i = 0; i < 4; i++) {
    v += absl::StrFormat("%i", value[i]);
    if (i != 3) {
      v += Separator;
    }
  }
  return setNodeValue(&rootNode_, key, v);
}

Status AppConfigYamlImpl::setFloat(std::string key, f32 value) noexcept { return setNodeValue(&rootNode_, key, value); }

Status AppConfigYamlImpl::setFloat2(std::string key, f32* value) noexcept {
  std::string v;
  for (auto i = 0; i < 2; i++) {
    v += absl::StrFormat("%f", value[i]);
    if (i != 1) {
      v += Separator;
    }
  }
  return setNodeValue(&rootNode_, key, v);
}

Status AppConfigYamlImpl::setFloat3(std::string key, f32* value) noexcept {
  std::string v;
  for (auto i = 0; i < 3; i++) {
    v += absl::StrFormat("%f", value[i]);
    if (i != 2) {
      v += Separator;
    }
  }
  return setNodeValue(&rootNode_, key, v);
}

Status AppConfigYamlImpl::setFloat4(std::string key, f32* value) noexcept {
  std::string v;
  for (auto i = 0; i < 4; i++) {
    v += absl::StrFormat("%f", value[i]);
    if (i != 3) {
      v += Separator;
    }
  }
  return setNodeValue(&rootNode_, key, v);
}

template <typename T>
Status setListValue(YAML::Node* rootNode, const std::string& key, const std::vector<T>& values) noexcept {
  YAML::Node list(YAML::NodeType::Sequence);
  for (const auto& v : values) {
    list.push_back(v);
  }
  return setNodeValue(rootNode, key, list);
}

Status AppConfigYamlImpl::setStringList(std::string key, const std::vector<std::string>& value) noexcept {
  return setListValue(&rootNode_, key, value);
}

Status AppConfigYamlImpl::setIntList(std::string key, const std::vector<i32>& value) noexcept {
  return setListValue(&rootNode_, key, value);
}

Status AppConfigYamlImpl::setFloatList(std::string key, const std::vector<f32>& value) noexcept {
  return setListValue(&rootNode_, key, value);
}

Status AppConfigYamlImpl::flush() const noexcept {
  const std::string fp = filePath();
  if (!isFlushAllowed_) {
    return FailedPreconditionError(
        absl::StrFormat("AppConfig file '%s' is unreadable and couldn't be backed up, so it was left as is.", fp));
  }
  std::filesystem::path p(fp);
  if (auto parent = p.parent_path(); !parent.empty()) {
    std::error_code ec;
    std::filesystem::create_directories(parent, ec);
    if (ec) {
      return InternalError(
          absl::StrFormat("Failed to create AppConfig directories '%s': %s", parent.string(), ec.message()));
    }
  }
  std::ofstream fout(fp);
  if (!fout.is_open()) {
    return InternalError(absl::StrFormat("Failed to open AppConfig file '%s' for writing.", fp));
  }
  fout << rootNode_;
  return OkStatus();
}

}  // namespace uinta
