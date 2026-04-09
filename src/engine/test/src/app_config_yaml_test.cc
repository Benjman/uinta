#include "uinta/app_config_yaml.h"

#include <gtest/gtest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "uinta/args.h"

namespace uinta {

class AppConfigYamlTest : public testing::Test {
 protected:
  std::filesystem::path tempFile;
  std::string argString;

  void SetUp() override {
    // Create a temporary YAML file for testing
    tempFile = std::filesystem::temp_directory_path() / "test_config.yml";
    std::ofstream out(tempFile);
    out << "schemaVersion: " << AppConfig::CurrentSchemaVersion << "\n";
    out << R"(
top:
  sub_a:
    int_val_a: 4
    str_val_a: abc
    str_val_b: def
  sub_b:
    int_val_a: 7
    str_val_a: ghi
    str_val_b: jkl
    )";
    out.close();

    // Store the arg string to keep it alive
    argString = "--opt=" + tempFile.string();
  }

  void TearDown() override {
    // Clean up the temporary file
    if (std::filesystem::exists(tempFile)) {
      std::filesystem::remove(tempFile);
    }
  }
};

TEST_F(AppConfigYamlTest, InitialState) {
  std::array<const char*, 2> argv{"test", argString.c_str()};
  ArgsProcessor args(2, argv.data());
  AppConfigYamlImpl appConfig(&args);

  ASSERT_EQ(4, appConfig.getInt("top.sub_a.int_val_a"));
  ASSERT_STREQ("abc", appConfig.getString("top.sub_a.str_val_a")->c_str());
  ASSERT_STREQ("def", appConfig.getString("top.sub_a.str_val_b")->c_str());

  ASSERT_EQ(7, appConfig.getInt("top.sub_b.int_val_a"));
  ASSERT_STREQ("ghi", appConfig.getString("top.sub_b.str_val_a")->c_str());
  ASSERT_STREQ("jkl", appConfig.getString("top.sub_b.str_val_b")->c_str());
}

TEST_F(AppConfigYamlTest, NewerSchemaVersionUsesDefaults) {
  std::ofstream out(tempFile);
  out << "schemaVersion: " << AppConfig::CurrentSchemaVersion + 1 << "\n";
  out << "top:\n  sub_a:\n    int_val_a: 4\n";
  out.close();

  std::array<const char*, 2> argv{"test", argString.c_str()};
  ArgsProcessor args(2, argv.data());
  AppConfigYamlImpl appConfig(&args);

  ASSERT_FALSE(appConfig.getInt("top.sub_a.int_val_a").has_value());
  ASSERT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
}

TEST_F(AppConfigYamlTest, MissingSchemaVersionUsesDefaults) {
  std::ofstream out(tempFile);
  out << "top:\n  sub_a:\n    int_val_a: 4\n";
  out.close();

  std::array<const char*, 2> argv{"test", argString.c_str()};
  ArgsProcessor args(2, argv.data());
  AppConfigYamlImpl appConfig(&args);

  ASSERT_FALSE(appConfig.getInt("top.sub_a.int_val_a").has_value());
  ASSERT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
}

// Uses a path chosen by the program instead of `--opt`.
class AppConfigYamlPathTest : public testing::Test {
 protected:
  std::filesystem::path dir;
  std::filesystem::path path;
  std::array<const char*, 1> argv{"test"};
  ArgsProcessor args{1, argv.data()};

  void SetUp() override {
    // Tests can run in parallel, so each needs its own directory.
    dir = std::filesystem::temp_directory_path() /
          (std::string("uinta_app_config_") + testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::remove_all(dir);
    path = dir / "game/client.yml";
  }

  void TearDown() override { std::filesystem::remove_all(dir); }

  void write(const std::string& content) const {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << content;
  }

  void writeSettings(const std::string& settings) const {
    write("schemaVersion: " + std::to_string(AppConfig::CurrentSchemaVersion) + "\n" + settings);
  }

  static std::string read(const std::filesystem::path& file) {
    std::ifstream in(file);
    return {std::istreambuf_iterator<char>(in), {}};
  }
};

TEST_F(AppConfigYamlPathTest, CreatesFileAndPersistsClientValues) {
  {
    AppConfigYamlImpl appConfig(&args, path);
    ASSERT_EQ(path.string(), appConfig.filePath());
    ASSERT_TRUE(std::filesystem::exists(path));
    ASSERT_TRUE(appConfig.setFloat("app.audio.volume", 0.5f).ok());
    ASSERT_TRUE(appConfig.setBoolean("app.audio.muted", true).ok());
    ASSERT_TRUE(appConfig.setStringList("app.servers", {"a", "b"}).ok());
    ASSERT_TRUE(appConfig.flush().ok());
  }
  AppConfigYamlImpl appConfig(&args, path);
  EXPECT_EQ(0.5f, appConfig.getFloat("app.audio.volume"));
  EXPECT_EQ(true, appConfig.getBoolean("app.audio.muted"));
  EXPECT_EQ((std::vector<std::string>{"a", "b"}), appConfig.getStringList("app.servers"));
}

TEST_F(AppConfigYamlPathTest, ArgOverridesPath) {
  writeSettings("app: {value: 3}\n");
  const auto arg = "--opt=" + path.string();
  std::array<const char*, 2> optArgv{"test", arg.c_str()};
  ArgsProcessor optArgs(2, optArgv.data());

  AppConfigYamlImpl appConfig(&optArgs, dir / "unused.yml");

  EXPECT_EQ(path.string(), appConfig.filePath());
  EXPECT_EQ(3, appConfig.getInt("app.value"));
  EXPECT_FALSE(std::filesystem::exists(dir / "unused.yml"));
}

TEST_F(AppConfigYamlPathTest, SchemaMismatchKeepsClientSection) {
  for (const std::string version : {"schemaVersion: 1\n", "schemaVersion: 999\n", "schemaVersion: abc\n", ""}) {
    SCOPED_TRACE(version);
    write(version + "camera: {flags: 1}\napp: {schemaVersion: 7, audio: {volume: 0.5}}\n");
    {
      AppConfigYamlImpl appConfig(&args, path);
      EXPECT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
      EXPECT_FALSE(appConfig.getInt("camera.flags").has_value());
      ASSERT_TRUE(appConfig.flush().ok());
    }
    AppConfigYamlImpl appConfig(&args, path);
    EXPECT_EQ(7, appConfig.getInt("app.schemaVersion"));
    EXPECT_EQ(0.5f, appConfig.getFloat("app.audio.volume"));
  }
}

TEST_F(AppConfigYamlPathTest, InvalidValuesReturnNullopt) {
  writeSettings(R"(app:
  word: loud
  map: {a: 1}
  list: [1, x]
  short: 1
  words: 1 x 3 4
)");
  AppConfigYamlImpl appConfig(&args, path);

  EXPECT_FALSE(appConfig.getInt("app.word").has_value());
  EXPECT_FALSE(appConfig.getFloat("app.word").has_value());
  EXPECT_FALSE(appConfig.getBoolean("app.word").has_value());
  EXPECT_FALSE(appConfig.getString("app.map").has_value());
  EXPECT_FALSE(appConfig.getIntList("app.list").has_value());
  EXPECT_FALSE(appConfig.getInt("app.word.child").has_value());
  EXPECT_FALSE(appConfig.getInt("app.list.child").has_value());

  std::array<i32, 4> ints{9, 9, 9, 9};
  EXPECT_FALSE(appConfig.getInt2("app.short", ints.data()).has_value());
  EXPECT_FALSE(appConfig.getInt3("app.words", ints.data()).has_value());
  EXPECT_FALSE(appConfig.getInt4("app.words", ints.data()).has_value());
  EXPECT_EQ((std::array<i32, 4>{9, 9, 9, 9}), ints);

  std::array<f32, 4> floats{9, 9, 9, 9};
  EXPECT_FALSE(appConfig.getFloat2("app.short", floats.data()).has_value());
  EXPECT_FALSE(appConfig.getFloat3("app.words", floats.data()).has_value());
  EXPECT_FALSE(appConfig.getFloat4("app.words", floats.data()).has_value());
  EXPECT_EQ((std::array<f32, 4>{9, 9, 9, 9}), floats);
}

TEST_F(AppConfigYamlPathTest, ArraysRoundTrip) {
  AppConfigYamlImpl appConfig(&args, path);
  std::array<i32, 4> ints{1, -2, 3, 4};
  std::array<f32, 4> floats{1.5f, -2, 3, 4};
  ASSERT_TRUE(appConfig.setInt4("app.ints", ints.data()).ok());
  ASSERT_TRUE(appConfig.setFloat4("app.floats", floats.data()).ok());

  std::array<i32, 4> readInts{};
  std::array<f32, 4> readFloats{};
  ASSERT_TRUE(appConfig.getInt4("app.ints", readInts.data()).has_value());
  ASSERT_TRUE(appConfig.getFloat4("app.floats", readFloats.data()).has_value());
  EXPECT_EQ(ints, readInts);
  EXPECT_EQ(floats, readFloats);
}

TEST_F(AppConfigYamlPathTest, ReadingDoesNotModifyFile) {
  writeSettings("app:\n  list: [1, 2]\n");
  AppConfigYamlImpl appConfig(&args, path);
  EXPECT_FALSE(appConfig.getInt("app.list.child").has_value());
  EXPECT_FALSE(appConfig.getInt("app.missing.child").has_value());
  ASSERT_TRUE(appConfig.flush().ok());

  EXPECT_EQ((std::vector<i32>{1, 2}), appConfig.getIntList("app.list"));
  EXPECT_EQ(std::string::npos, read(path).find("missing"));
}

TEST_F(AppConfigYamlPathTest, SettingBelowValueFails) {
  writeSettings("app: {volume: 3, list: [1], empty: }\n");
  AppConfigYamlImpl appConfig(&args, path);

  EXPECT_TRUE(IsInvalidArgument(appConfig.setInt("app.volume.child", 1)));
  EXPECT_TRUE(IsInvalidArgument(appConfig.setIntList("app.list.child", {1})));
  EXPECT_EQ(3, appConfig.getInt("app.volume"));
  EXPECT_EQ((std::vector<i32>{1}), appConfig.getIntList("app.list"));

  EXPECT_TRUE(appConfig.setInt("app.empty.child", 1).ok());
  EXPECT_EQ(1, appConfig.getInt("app.empty.child"));
}

TEST_F(AppConfigYamlPathTest, UnreadableFileIsBackedUp) {
  for (const std::string content : {"app: [unclosed\n", "just text\n", "[1, 2]\n"}) {
    SCOPED_TRACE(content);
    write(content);
    AppConfigYamlImpl appConfig(&args, path);
    EXPECT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
    ASSERT_TRUE(appConfig.setInt("app.value", 1).ok());
    ASSERT_TRUE(appConfig.flush().ok());
    EXPECT_EQ(content, read(path.string() + ".bak"));
    EXPECT_EQ(1, AppConfigYamlImpl(&args, path).getInt("app.value"));
  }
}

TEST_F(AppConfigYamlPathTest, UnreadableFileIsKeptIfBackupFails) {
  const std::string content = "app: [unclosed\n";
  write(content);
  std::filesystem::create_directories(path.string() + ".bak");  // Blocks the backup.
  AppConfigYamlImpl appConfig(&args, path);
  EXPECT_FALSE(appConfig.flush().ok());
  EXPECT_EQ(content, read(path));
}

}  // namespace uinta
