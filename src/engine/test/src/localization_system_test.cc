#include "uinta/localization/localization_system.h"

#include <absl/base/log_severity.h>
#include <absl/log/log_entry.h>
#include <absl/log/log_sink.h>
#include <absl/log/log_sink_registry.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "./utils.h"
#include "uinta/engine/engine.h"
#include "uinta/localization/locale.h"
#include "uinta/localization/localization.h"
#include "uinta/mock/mock_platform.h"

namespace uinta {

namespace {

constexpr Message<> Title{"bz:title"};
constexpr Message<Param<"player", std::string_view>, Param<"count", i64>> PlayerJoined{"bz:player.joined"};

// Records warnings and errors for as long as it exists.
class LogRecorder : public absl::LogSink {
 public:
  LogRecorder() { absl::AddLogSink(this); }
  ~LogRecorder() override { absl::RemoveLogSink(this); }
  LogRecorder(const LogRecorder&) = delete;
  LogRecorder& operator=(const LogRecorder&) = delete;

  void Send(const absl::LogEntry& entry) override {
    if (entry.log_severity() >= absl::LogSeverity::kWarning) {
      std::scoped_lock lock(mutex_);
      entries_.push_back({entry.log_severity(), std::string(entry.text_message())});
    }
  }

  i64 count(absl::LogSeverity severity, std::string_view text = "") {
    std::scoped_lock lock(mutex_);
    return std::ranges::count_if(entries_, [&](const Entry& entry) {
      return entry.severity == severity && entry.message.find(text) != std::string::npos;
    });
  }

  i64 warnings(std::string_view text = "") { return count(absl::LogSeverity::kWarning, text); }
  i64 errors(std::string_view text = "") { return count(absl::LogSeverity::kError, text); }

 private:
  struct Entry {
    absl::LogSeverity severity;
    std::string message;
  };

  std::mutex mutex_;
  std::vector<Entry> entries_;
};

ArgsProcessor localeArgs(const std::string& value) {
  const auto option = "--locale=" + value;
  std::array<const char*, 2> argv{"test", option.c_str()};
  return {static_cast<i32>(argv.size()), argv.data()};
}

}  // namespace

class LocalizationSystemTest : public UintaTestF {
 protected:
  void SetUp() override {
    UintaTestF::SetUp();
    // CTest runs each test in its own process, possibly at the same time.
    const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
    root_ = std::filesystem::path(::testing::TempDir()) / "uinta_localization_test" / test->name();
    std::filesystem::remove_all(root_);
    std::filesystem::create_directories(root_);
  }

  void TearDown() override { std::filesystem::remove_all(root_); }

  // Returns the source's directory.
  std::filesystem::path write(const std::string& source, const std::string& locale, std::string_view content) {
    const auto directory = root_ / source;
    std::filesystem::create_directories(directory);
    std::ofstream(directory / (locale + ".yml")) << content;
    return directory;
  }

  std::filesystem::path root_;
  LocalizationSystem enUs_{nullptr, Locale()};
  LocalizationSystem french_{nullptr, *Locale::Parse("fr-fr")};
};

TEST_F(LocalizationSystemTest, EngineLoadsItsOwnText) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);

  const auto* text = engine.service<LocalizationSystem>();
  ASSERT_NE(nullptr, text);
  EXPECT_EQ("en-us", text->locale().tag());
  EXPECT_EQ("Hello localization!", text->getString(HelloLocalization));
}

TEST_F(LocalizationSystemTest, EngineMessagesAreValid) {
  const auto status = enUs_.validate(HelloLocalization);
  EXPECT_TRUE(status.ok()) << status;
}

TEST_F(LocalizationSystemTest, EngineUsesRequestedLocale) {
  args_ = localeArgs("fr_FR");
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  auto* text = engine.service<LocalizationSystem>();
  EXPECT_EQ("fr-fr", text->locale().tag());
  ASSERT_TRUE(text->addSource(write("game", "fr-fr", "bz:title: \"Inventaire\"")).ok());
  EXPECT_EQ("Inventaire", text->getString(Title));
}

TEST_F(LocalizationSystemTest, UnknownLocaleFallsBackToEnUs) {
  args_ = localeArgs("xx-yy");
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  EXPECT_EQ("Hello localization!", engine.service<LocalizationSystem>()->getString(HelloLocalization));
}

TEST_F(LocalizationSystemTest, InvalidLocaleLogsErrorAndUsesEnUs) {
  for (const auto* value : {"../../etc/passwd", ""}) {
    LogRecorder log;
    args_ = localeArgs(value);
    MockPlatform platform;
    auto engine = makeEngine(&platform);
    const auto* text = engine.service<LocalizationSystem>();
    EXPECT_EQ("en-us", text->locale().tag());
    EXPECT_EQ("Hello localization!", text->getString(HelloLocalization));
    EXPECT_EQ(1, log.errors("Invalid locale"));
  }
}

TEST_F(LocalizationSystemTest, MissingEngineTextIsNotFatal) {
  // `FindFile` checks the working directory first, so this hides the engine's text with an empty directory.
  std::filesystem::create_directories(root_ / "localization/uinta");
  const auto previous = std::filesystem::current_path();
  std::filesystem::current_path(root_);
  LogRecorder log;
  const LocalizationSystem text(nullptr, Locale());
  std::filesystem::current_path(previous);

  EXPECT_EQ(1, log.errors("Engine text will be shown as keys"));
  EXPECT_EQ("uinta:hello_localization", text.getString(HelloLocalization));
}

TEST_F(LocalizationSystemTest, SourceAddsAndOverrides) {
  const auto game = write("game", "en-us", R"yml(
bz:title: "Inventory"
bz:player.joined: "{player} joined ({count} online)"
uinta:hello_localization: "Hello game!"
)yml");
  ASSERT_TRUE(enUs_.addSource(game).ok());
  EXPECT_EQ("Inventory", enUs_.getString(Title));
  EXPECT_EQ("Hello game!", enUs_.getString(HelloLocalization));
  EXPECT_EQ("Ann joined (3 online)",
            enUs_.getString(PlayerJoined, arg<"count">(3u), arg<"player">(std::string("Ann"))));
  EXPECT_EQ("{count} joined (3 online)", enUs_.getString(PlayerJoined, arg<"player">("{count}"), arg<"count">(3)));

  ASSERT_TRUE(enUs_.addSource(write("mod", "en-us", "bz:title: \"Bag\"")).ok());
  EXPECT_EQ("Bag", enUs_.getString(Title));
}

TEST_F(LocalizationSystemTest, LocaleIsCheckedBeforeSourceOrder) {
  write("first", "en-us", "bz:title: \"Inventory\"\nbz:other: \"Other\"");
  ASSERT_TRUE(french_.addSource(write("first", "fr-fr", "bz:title: \"Inventaire\"")).ok());
  ASSERT_TRUE(french_.addSource(write("second", "en-us", "bz:title: \"Bag\"")).ok());
  EXPECT_EQ("Inventaire", french_.getString(Title));
  EXPECT_EQ("Other", french_.getDynamicString("bz:other"));
}

TEST_F(LocalizationSystemTest, SourceMayLackOneFile) {
  EXPECT_TRUE(french_.addSource(write("english", "en-us", "bz:title: \"Inventory\"")).ok());
  EXPECT_TRUE(french_.addSource(write("french", "fr-fr", "bz:title: \"Inventaire\"")).ok());
  EXPECT_TRUE(IsNotFound(french_.addSource(write("german", "de-de", "bz:title: \"Inventar\""))));
  EXPECT_TRUE(IsNotFound(french_.addSource(root_ / "nowhere")));
}

TEST_F(LocalizationSystemTest, EmptyFileIsAllowed) {
  EXPECT_TRUE(enUs_.addSource(write("empty", "en-us", "")).ok());
  EXPECT_TRUE(enUs_.addSource(write("comment", "en-us", "# Nothing yet\n")).ok());
}

TEST_F(LocalizationSystemTest, FailedSourceChangesNothing) {
  for (const auto* content : {"bz:title: \"unterminated", "- a list", "just text", "bz:title: {player} joined"}) {
    write("broken", "en-us", "bz:title: \"Inventory\"");
    const auto status = french_.addSource(write("broken", "fr-fr", content));
    EXPECT_TRUE(IsInvalidArgument(status)) << content;
    EXPECT_NE(std::string::npos, status.message().find("fr-fr.yml")) << status;
    EXPECT_EQ("bz:title", french_.getString(Title));
  }
}

TEST_F(LocalizationSystemTest, UnreadableFileIsAnError) {
  std::filesystem::create_directories(root_ / "source/en-us.yml");
  const auto status = enUs_.addSource(root_ / "source");
  EXPECT_FALSE(status.ok());
  EXPECT_NE(std::string::npos, status.message().find("en-us.yml")) << status;
}

TEST_F(LocalizationSystemTest, BadEntriesAreSkipped) {
  LogRecorder log;
  const auto game = write("game", "en-us", R"yml(
no_namespace: "Text"
bz:malformed: "{Bad"
bz:unquoted: {player}
bz:null:
bz:list: ["a"]
[bz:complex]: "Text"
bz:title: "Inventory"
)yml");
  ASSERT_TRUE(enUs_.addSource(game).ok());
  EXPECT_EQ(6, log.warnings("skipping"));
  EXPECT_EQ("Inventory", enUs_.getString(Title));
  EXPECT_EQ("bz:malformed", enUs_.getDynamicString("bz:malformed"));
  EXPECT_EQ("no_namespace", enUs_.getDynamicString("no_namespace"));
}

TEST_F(LocalizationSystemTest, FirstDuplicateIsKept) {
  LogRecorder log;
  ASSERT_TRUE(enUs_.addSource(write("game", "en-us", "bz:title: \"First\"\nbz:title: \"Second\"")).ok());
  EXPECT_EQ("First", enUs_.getString(Title));
  EXPECT_EQ(1, log.warnings("duplicate key"));
}

TEST_F(LocalizationSystemTest, TranslationWithUnknownPlaceholderIsLoaded) {
  LogRecorder log;
  write("game", "en-us", "bz:a: \"{x}\"");
  ASSERT_TRUE(french_.addSource(write("game", "fr-fr", "bz:a: \"{x} {y}\"")).ok());
  EXPECT_EQ(1, log.warnings("uses '{y}' in 'fr-fr', but not in 'en-us'"));
  const std::array<TextArg, 2> args{TextArg{"x", i64{1}}, TextArg{"y", i64{2}}};
  EXPECT_EQ("1 2", french_.getDynamicString("bz:a", args));
}

TEST_F(LocalizationSystemTest, TranslationIsCheckedAgainstLaterOverrides) {
  write("game", "en-us", "bz:a: \"{x}\"");
  ASSERT_TRUE(french_.addSource(write("game", "fr-fr", "bz:a: \"{x}\"")).ok());
  LogRecorder log;
  ASSERT_TRUE(french_.addSource(write("mod", "en-us", "bz:a: \"{z}\"")).ok());
  EXPECT_EQ(1, log.warnings("uses '{x}' in 'fr-fr', but not in 'en-us'"));
}

TEST_F(LocalizationSystemTest, MissingArgumentShowsNameAndWarnsOnce) {
  ASSERT_TRUE(enUs_.addSource(write("game", "en-us", "bz:a: \"{x}, {x}, {y}\"")).ok());
  LogRecorder log;
  const std::array<TextArg, 1> args{TextArg{"y", 1.5}};
  EXPECT_EQ("{x}, {x}, 1.5", enUs_.getDynamicString("bz:a", args));
  EXPECT_EQ("{x}, {x}, 1.5", enUs_.getDynamicString("bz:a", args));
  EXPECT_EQ(1, log.warnings());
}

TEST_F(LocalizationSystemTest, UnusedArgumentIsIgnored) {
  write("game", "en-us", "bz:player.joined: \"{player} joined ({count} online)\"");
  ASSERT_TRUE(french_.addSource(write("game", "fr-fr", "bz:player.joined: \"Bienvenue, {player}\"")).ok());
  LogRecorder log;
  EXPECT_EQ("Bienvenue, Ann", french_.getString(PlayerJoined, arg<"player">("Ann"), arg<"count">(3)));
  EXPECT_EQ(0, log.warnings());
}

TEST_F(LocalizationSystemTest, ClampedArgumentWarns) {
  LogRecorder log;
  EXPECT_EQ(std::numeric_limits<i64>::max(), arg<"count">(std::numeric_limits<u64>::max()).value);
  EXPECT_EQ(1, log.warnings("'count' is too large"));
}

TEST_F(LocalizationSystemTest, MissingKeyWarnsOncePerKeyAcrossThreads) {
  LogRecorder log;
  std::vector<std::thread> threads;
  for (i32 i = 0; i < 4; ++i) {
    threads.emplace_back([this] {
      for (i32 j = 0; j < 100; ++j) {
        EXPECT_EQ("bz:title", enUs_.getString(Title));
        EXPECT_EQ("bz:other", enUs_.getDynamicString("bz:other"));
      }
    });
  }
  for (auto& thread : threads) {
    thread.join();
  }
  EXPECT_EQ(1, log.warnings("'bz:title'"));
  EXPECT_EQ(1, log.warnings("'bz:other'"));
}

TEST_F(LocalizationSystemTest, ValidateReportsEveryProblem) {
  ASSERT_TRUE(enUs_.addSource(write("game", "en-us", "bz:player.joined: \"{player} {total}\"")).ok());
  const auto status = enUs_.validate(HelloLocalization, Title, PlayerJoined);
  EXPECT_TRUE(IsFailedPrecondition(status));
  const std::string message(status.message());
  EXPECT_NE(std::string::npos, message.find("'bz:title' has no 'en-us' text")) << message;
  EXPECT_NE(std::string::npos, message.find("declares 'count'")) << message;
  EXPECT_NE(std::string::npos, message.find("uses '{total}'")) << message;
  EXPECT_EQ(2, std::ranges::count(message, '\n')) << message;
}

TEST_F(LocalizationSystemTest, ValidateIgnoresTranslations) {
  ASSERT_TRUE(french_.addSource(write("game", "fr-fr", "bz:title: \"Inventaire\"")).ok());
  EXPECT_FALSE(french_.validate(Title).ok());
}

}  // namespace uinta
