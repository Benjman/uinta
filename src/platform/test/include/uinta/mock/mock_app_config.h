#ifndef SRC_PLATFORM_TEST_INCLUDE_UINTA_MOCK_MOCK_APP_CONFIG_H_
#define SRC_PLATFORM_TEST_INCLUDE_UINTA_MOCK_MOCK_APP_CONFIG_H_

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "uinta/app_config.h"
#include "uinta/args.h"

namespace uinta {

struct MockAppConfig : AppConfig {
 private:
  static ArgsProcessor& defaultArgs() {
    static std::array<const char*, 1> argv{"test"};
    static ArgsProcessor args(1, argv.data());
    return args;
  }

 public:
  explicit MockAppConfig(const ArgsProcessor* args = nullptr) noexcept
      : AppConfig(std::filesystem::temp_directory_path() / "uinta/mock.cfg",
                  (args != nullptr) ? args : &defaultArgs()) {}

  std::function<std::optional<std::string>(std::string)> onGetString = [](const auto&) { return std::nullopt; };
  [[nodiscard]] std::optional<std::string> getString(std::string key) const noexcept override {
    return onGetString(key);
  }

  std::function<std::optional<bool>(std::string)> onGetBoolean = [](const auto&) { return std::nullopt; };
  [[nodiscard]] std::optional<bool> getBoolean(std::string key) const noexcept override { return onGetBoolean(key); }

  std::function<std::optional<i32>(std::string)> onGetInt = [](const auto&) { return std::nullopt; };
  [[nodiscard]] std::optional<i32> getInt(std::string key) const noexcept override { return onGetInt(key); }

  std::function<std::optional<i32*>(std::string, i32*)> onGetInt2 = [](const auto&, auto*) { return std::nullopt; };
  std::optional<i32*> getInt2(std::string key, i32* ptr) const noexcept override { return onGetInt2(key, ptr); }

  std::function<std::optional<i32*>(std::string, i32*)> onGetInt3 = [](const auto&, auto*) { return std::nullopt; };
  std::optional<i32*> getInt3(std::string key, i32* ptr) const noexcept override { return onGetInt3(key, ptr); }

  std::function<std::optional<i32*>(std::string, i32*)> onGetInt4 = [](const auto&, auto*) { return std::nullopt; };
  std::optional<i32*> getInt4(std::string key, i32* ptr) const noexcept override { return onGetInt4(key, ptr); }

  std::function<std::optional<f32>(std::string)> onGetFloat = [](const auto&) { return std::nullopt; };
  [[nodiscard]] std::optional<f32> getFloat(std::string key) const noexcept override { return onGetFloat(key); }

  std::function<std::optional<f32*>(std::string, f32*)> onGetFloat2 = [](const auto&, auto*) { return std::nullopt; };
  std::optional<f32*> getFloat2(std::string key, f32* ptr) const noexcept override { return onGetFloat2(key, ptr); }

  std::function<std::optional<f32*>(std::string, f32*)> onGetFloat3 = [](const auto&, auto*) { return std::nullopt; };
  std::optional<f32*> getFloat3(std::string key, f32* ptr) const noexcept override { return onGetFloat3(key, ptr); }

  std::function<std::optional<f32*>(std::string, f32*)> onGetFloat4 = [](const auto&, auto*) { return std::nullopt; };
  std::optional<f32*> getFloat4(std::string key, f32* ptr) const noexcept override { return onGetFloat4(key, ptr); }

  std::function<std::optional<std::vector<std::string>>(std::string)> onGetStringList = [](const auto&) {
    return std::nullopt;
  };
  std::optional<std::vector<std::string>> getStringList(std::string key) const noexcept override {
    return onGetStringList(key);
  }

  std::function<std::optional<std::vector<i32>>(std::string)> onGetIntList = [](const auto&) { return std::nullopt; };
  std::optional<std::vector<i32>> getIntList(std::string key) const noexcept override { return onGetIntList(key); }

  std::function<std::optional<std::vector<f32>>(std::string)> onGetFloatList = [](const auto&) { return std::nullopt; };
  std::optional<std::vector<f32>> getFloatList(std::string key) const noexcept override { return onGetFloatList(key); }

  std::function<Status(std::string, std::string)> onSetString = [](const auto&, const std::string&) {
    return OkStatus();
  };
  Status setString(std::string key, std::string value) noexcept override { return onSetString(key, value); }

  std::function<Status(std::string, bool)> onSetBoolean = [](const auto&, bool) { return OkStatus(); };
  Status setBoolean(std::string key, bool value) noexcept override { return onSetBoolean(key, value); }

  std::function<Status(std::string, i32)> onSetInt = [](const auto&, i32) { return OkStatus(); };
  Status setInt(std::string key, i32 value) noexcept override { return onSetInt(key, value); }

  std::function<Status(std::string, i32*)> onSetInt2 = [](const auto&, i32*) { return OkStatus(); };
  Status setInt2(std::string key, i32* value) noexcept override { return onSetInt2(key, value); }

  std::function<Status(std::string, i32*)> onSetInt3 = [](const auto&, i32*) { return OkStatus(); };
  Status setInt3(std::string key, i32* value) noexcept override { return onSetInt3(key, value); }

  std::function<Status(std::string, i32*)> onSetInt4 = [](const auto&, i32*) { return OkStatus(); };
  Status setInt4(std::string key, i32* value) noexcept override { return onSetInt4(key, value); }

  std::function<Status(std::string, f32)> onSetFloat = [](const auto&, f32) { return OkStatus(); };
  Status setFloat(std::string key, f32 value) noexcept override { return onSetFloat(key, value); }

  std::function<Status(std::string, f32*)> onSetFloat2 = [](const auto&, f32*) { return OkStatus(); };
  Status setFloat2(std::string key, f32* value) noexcept override { return onSetFloat2(key, value); }

  std::function<Status(std::string, f32*)> onSetFloat3 = [](const auto&, f32*) { return OkStatus(); };
  Status setFloat3(std::string key, f32* value) noexcept override { return onSetFloat3(key, value); }

  std::function<Status(std::string, f32*)> onSetFloat4 = [](const auto&, f32*) { return OkStatus(); };
  Status setFloat4(std::string key, f32* value) noexcept override { return onSetFloat4(key, value); }

  std::function<Status(std::string, const std::vector<std::string>&)> onSetStringList = [](const auto&, const auto&) {
    return OkStatus();
  };
  Status setStringList(std::string key, const std::vector<std::string>& value) noexcept override {
    return onSetStringList(key, value);
  }

  std::function<Status(std::string, const std::vector<i32>&)> onSetIntList = [](const auto&, const auto&) {
    return OkStatus();
  };
  Status setIntList(std::string key, const std::vector<i32>& value) noexcept override {
    return onSetIntList(key, value);
  }

  std::function<Status(std::string, const std::vector<f32>&)> onSetFloatList = [](const auto&, const auto&) {
    return OkStatus();
  };
  Status setFloatList(std::string key, const std::vector<f32>& value) noexcept override {
    return onSetFloatList(key, value);
  }

  std::function<Status()> onFlush = []() { return OkStatus(); };
  [[nodiscard]] Status flush() const noexcept override { return onFlush(); }

  i32 schemaVersion_ = AppConfig::CurrentSchemaVersion;
  [[nodiscard]] i32 schemaVersion() const noexcept override { return schemaVersion_; }

  std::function<void()> onResetToDefaults = []() {};
  void resetToDefaults() noexcept override {
    schemaVersion_ = AppConfig::CurrentSchemaVersion;
    onResetToDefaults();
  }

  using AppConfig::enforceSchemaVersion;
};

}  // namespace uinta

#endif  // SRC_PLATFORM_TEST_INCLUDE_UINTA_MOCK_MOCK_APP_CONFIG_H_
