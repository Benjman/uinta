#ifndef SRC_PLATFORM_INCLUDE_UINTA_APP_CONFIG_H_
#define SRC_PLATFORM_INCLUDE_UINTA_APP_CONFIG_H_

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "uinta/status.h"
#include "uinta/types.h"

namespace uinta {

class ArgsProcessor;

// Getters return `std::nullopt` if the key is missing or its value has the wrong type.
class AppConfig {
 public:
  // Version of the engine's own settings, for config migration
  static constexpr i32 CurrentSchemaVersion = 1;

  // Top-level key reserved for the program using the engine, such as "app.audio.volume". The engine never reads or
  // resets anything below it, so the program is responsible for versioning its contents. Everything outside it is reset
  // when `CurrentSchemaVersion` changes.
  static constexpr const char* ClientSection = "app";

  [[nodiscard]]
  virtual std::optional<std::string> getString(std::string) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<bool> getBoolean(std::string) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<i32> getInt(std::string) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<i32*> getInt2(std::string, i32*) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<i32*> getInt3(std::string, i32*) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<i32*> getInt4(std::string, i32*) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<f32> getFloat(std::string) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<f32*> getFloat2(std::string, f32*) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<f32*> getFloat3(std::string, f32*) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<f32*> getFloat4(std::string, f32*) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<std::vector<std::string>> getStringList(std::string) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<std::vector<i32>> getIntList(std::string) const noexcept = 0;
  [[nodiscard]]
  virtual std::optional<std::vector<f32>> getFloatList(std::string) const noexcept = 0;

  virtual Status setString(std::string, std::string) noexcept = 0;
  virtual Status setBoolean(std::string, bool) noexcept = 0;
  virtual Status setInt(std::string, i32) noexcept = 0;
  virtual Status setInt2(std::string, i32*) noexcept = 0;
  virtual Status setInt3(std::string, i32*) noexcept = 0;
  virtual Status setInt4(std::string, i32*) noexcept = 0;
  virtual Status setFloat(std::string, f32) noexcept = 0;
  virtual Status setFloat2(std::string, f32*) noexcept = 0;
  virtual Status setFloat3(std::string, f32*) noexcept = 0;
  virtual Status setFloat4(std::string, f32*) noexcept = 0;
  virtual Status setStringList(std::string, const std::vector<std::string>&) noexcept = 0;
  virtual Status setIntList(std::string, const std::vector<i32>&) noexcept = 0;
  virtual Status setFloatList(std::string, const std::vector<f32>&) noexcept = 0;

  // Writes the settings to `filePath()`. The window and `CameraManager` store their settings on destruction, so call
  // this after the engine and platform are destroyed.
  [[nodiscard]] virtual Status flush() const noexcept = 0;

  [[nodiscard]] virtual i32 schemaVersion() const noexcept = 0;

  [[nodiscard]] std::string filePath() const noexcept { return filePath_; }

 protected:
  explicit AppConfig(const std::filesystem::path& filePath, const ArgsProcessor*) noexcept;

  void enforceSchemaVersion() noexcept;

  // Must keep everything below `ClientSection`.
  virtual void resetToDefaults() noexcept = 0;

 private:
  std::string filePath_;
};

}  // namespace uinta

#endif  // SRC_PLATFORM_INCLUDE_UINTA_APP_CONFIG_H_
