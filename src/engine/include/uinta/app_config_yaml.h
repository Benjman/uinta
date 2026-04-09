#ifndef SRC_ENGINE_INCLUDE_UINTA_APP_CONFIG_YAML_H_
#define SRC_ENGINE_INCLUDE_UINTA_APP_CONFIG_YAML_H_

#include <yaml-cpp/node/node.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "uinta/app_config.h"
#include "uinta/types.h"

namespace uinta {

class ArgsProcessor;

// Stores settings in a YAML file. Each program should have its own:
//
//   const auto dir = GetDir<DirType::ConfigDir>().value_or("");
//   AppConfigYamlImpl appConfig(&args, dir / "my-game/client.yml");
//   const auto volume = appConfig.getFloat("app.audio.volume").value_or(0.8f);
class AppConfigYamlImpl final : public AppConfig {
 public:
  // Shared by every program that doesn't pass its own path.
  [[nodiscard]] static std::filesystem::path DefaultPath() noexcept;

  // Creates the file at `path` if it doesn't exist. The user can override `path` with `--opt=<path>`, which must exist.
  // If the file can't be parsed, it's copied to `<path>.bak` and defaults are used.
  explicit AppConfigYamlImpl(const ArgsProcessor*, const std::filesystem::path& path = DefaultPath()) noexcept;

  std::optional<std::string> getString(std::string /*unused*/) const noexcept override;
  std::optional<bool> getBoolean(std::string /*unused*/) const noexcept override;
  std::optional<i32> getInt(std::string /*unused*/) const noexcept override;
  std::optional<i32*> getInt2(std::string /*unused*/, i32* /*unused*/) const noexcept override;
  std::optional<i32*> getInt3(std::string /*unused*/, i32* /*unused*/) const noexcept override;
  std::optional<i32*> getInt4(std::string /*unused*/, i32* /*unused*/) const noexcept override;
  std::optional<f32> getFloat(std::string /*unused*/) const noexcept override;
  std::optional<f32*> getFloat2(std::string /*unused*/, f32* /*unused*/) const noexcept override;
  std::optional<f32*> getFloat3(std::string /*unused*/, f32* /*unused*/) const noexcept override;
  std::optional<f32*> getFloat4(std::string /*unused*/, f32* /*unused*/) const noexcept override;
  std::optional<std::vector<std::string>> getStringList(std::string /*unused*/) const noexcept override;
  std::optional<std::vector<i32>> getIntList(std::string /*unused*/) const noexcept override;
  std::optional<std::vector<f32>> getFloatList(std::string /*unused*/) const noexcept override;

  Status setString(std::string key, std::string value) noexcept override;
  Status setBoolean(std::string key, bool /*unused*/) noexcept override;
  Status setInt(std::string key, i32 /*unused*/) noexcept override;
  Status setInt2(std::string key, i32* /*unused*/) noexcept override;
  Status setInt3(std::string key, i32* /*unused*/) noexcept override;
  Status setInt4(std::string key, i32* /*unused*/) noexcept override;
  Status setFloat(std::string key, f32 /*unused*/) noexcept override;
  Status setFloat2(std::string key, f32* /*unused*/) noexcept override;
  Status setFloat3(std::string key, f32* /*unused*/) noexcept override;
  Status setFloat4(std::string key, f32* /*unused*/) noexcept override;
  Status setStringList(std::string key, const std::vector<std::string>& /*unused*/) noexcept override;
  Status setIntList(std::string key, const std::vector<i32>& /*unused*/) noexcept override;
  Status setFloatList(std::string key, const std::vector<f32>& /*unused*/) noexcept override;

  [[nodiscard]] Status flush() const noexcept override;

  i32 schemaVersion() const noexcept override { return schemaVersion_; }

 protected:
  void resetToDefaults() noexcept override;

 private:
  YAML::Node rootNode_;
  i32 schemaVersion_ = 0;
  bool isFlushAllowed_ = true;

  [[nodiscard]] bool parse(const std::string& content) noexcept;
  void backUpFile() noexcept;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_APP_CONFIG_YAML_H_
