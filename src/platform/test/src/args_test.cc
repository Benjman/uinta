#include "uinta/args.h"

#include <gtest/gtest.h>
#include <unistd.h>

#include <cstdlib>
#include <string>
#include <vector>

namespace uinta {

namespace {

constexpr CliArg<bool> Bot{.name = "bot", .shortName = 'b', .help = "Play against a bot"};
constexpr CliArg<i32> Port{.name = "port", .help = "Port to listen on"};
constexpr CliArg<f32> Scale{.name = "scale", .help = "UI scale"};
constexpr CliArg<std::string> Name{.name = "name", .help = "Player name"};

ArgsProcessor process(std::vector<const char*> argv) {
  argv.insert(argv.begin(), "program");
  return {static_cast<i32>(argv.size()), argv.data(), {Bot, Port, Scale, Name}};
}

const auto Success = ::testing::ExitedWithCode(EXIT_SUCCESS);
const auto Failure = ::testing::ExitedWithCode(EXIT_FAILURE);

}  // namespace

TEST(ArgsProcessorTest, NoArgv) {
  const ArgsProcessor args(0, nullptr);
  EXPECT_FALSE(args.get(args::AppConfigFilePath).has_value());
}

TEST(ArgsProcessorTest, AbsentArgsHaveNoValue) {
  const auto args = process({});
  EXPECT_FALSE(args.get(args::AppConfigFilePath).has_value());
  EXPECT_FALSE(args.get(args::Help).has_value());
  EXPECT_FALSE(args.get(args::Locale).has_value());
  EXPECT_FALSE(args.get(Bot).has_value());
  EXPECT_FALSE(args.get(Port).has_value());
}

TEST(ArgsProcessorTest, ProgramNameIsNotAnArg) {
  std::vector<const char*> argv{"--help"};
  const ArgsProcessor args(1, argv.data());
  EXPECT_FALSE(args.get(args::Help).has_value());
}

TEST(ArgsProcessorTest, EngineArgs) {
  const auto args = process({"--opt=/tmp/config.yml", "--locale=en_US"});
  EXPECT_EQ(args.get(args::AppConfigFilePath), "/tmp/config.yml");
  EXPECT_EQ(args.get(args::Locale), "en_US");
}

TEST(ArgsProcessorTest, AppArgs) {
  const auto args = process({"--bot", "--port=-7", "--scale=1.5", "--name=Zombie"});
  EXPECT_EQ(args.get(Bot), true);
  EXPECT_EQ(args.get(Port), -7);
  EXPECT_EQ(args.get(Scale), 1.5f);
  EXPECT_EQ(args.get(Name), "Zombie");
}

TEST(ArgsProcessorTest, ShortNames) {
  const auto args = process({"-b", "-o=config.yml"});
  EXPECT_EQ(args.get(Bot), true);
  EXPECT_EQ(args.get(args::AppConfigFilePath), "config.yml");
}

TEST(ArgsProcessorTest, BoolValues) {
  EXPECT_EQ(process({"--bot=true"}).get(Bot), true);
  EXPECT_EQ(process({"--bot=t"}).get(Bot), true);
  EXPECT_EQ(process({"--bot=false"}).get(Bot), false);
  EXPECT_EQ(process({"--bot=f"}).get(Bot), false);
}

TEST(ArgsProcessorTest, StringValues) {
  EXPECT_EQ(process({"--name=a=b"}).get(Name), "a=b");
  EXPECT_EQ(process({"--name="}).get(Name), "");
}

TEST(ArgsProcessorDeathTest, UnknownArgs) {
  for (const auto* arg : {"--bto", "--b", "-bot", "-x", "bot", "", "-", "--", "="}) {
    EXPECT_EXIT(process({arg}), Failure, "Unknown argument") << arg;
  }
}

TEST(ArgsProcessorDeathTest, UnregisteredAppArgIsUnknown) {
  std::vector<const char*> argv{"program", "--bot"};
  EXPECT_EXIT(ArgsProcessor(2, argv.data()), Failure, "Unknown argument '--bot'");
}

TEST(ArgsProcessorDeathTest, InvalidValues) {
  EXPECT_EXIT(process({"--bot=maybe"}), Failure, "Invalid value 'maybe'");
  EXPECT_EXIT(process({"--port=12ab"}), Failure, "Invalid value '12ab'");
  EXPECT_EXIT(process({"--port=99999999999"}), Failure, "Invalid value");
  EXPECT_EXIT(process({"--port="}), Failure, "Invalid value");
  EXPECT_EXIT(process({"--scale=big"}), Failure, "Invalid value 'big'");
}

TEST(ArgsProcessorDeathTest, MissingValue) {
  EXPECT_EXIT(process({"--port"}), Failure, "'--port' needs a value: --port=<integer>");
}

TEST(ArgsProcessorDeathTest, RepeatedArg) {
  EXPECT_EXIT(process({"--port=1", "--port=2"}), Failure, "'--port' was given more than once");
  EXPECT_EXIT(process({"-b", "--bot"}), Failure, "'--bot' was given more than once");
}

TEST(ArgsProcessorDeathTest, ReportsEveryError) {
  EXPECT_EXIT(process({"--bto", "--port=x"}), Failure, "'--bto'\nInvalid value 'x'");
}

TEST(ArgsProcessorDeathTest, HelpExitsSuccessfully) {
  EXPECT_EXIT(process({"-h"}), Success, "");
  EXPECT_EXIT(process({"--help"}), Success, "");
  EXPECT_EXIT(process({"--bto", "--help"}), Success, "");
}

TEST(ArgsProcessorDeathTest, HelpListsEngineAndAppArgs) {
  // Death tests only match against stderr, but help goes to stdout.
  const auto help = [] {
    dup2(STDERR_FILENO, STDOUT_FILENO);
    process({"--help"});
  };
  EXPECT_EXIT(help(), Success, "-o, --opt=<string> +Path of the app config file");
  EXPECT_EXIT(help(), Success, "-b, --bot +Play against a bot");
  EXPECT_EXIT(help(), Success, "    --port=<integer> +Port to listen on");
}

#ifndef NDEBUG
TEST(ArgsProcessorDeathTest, ConflictingNames) {
  std::vector<const char*> argv{"program"};
  constexpr CliArg<bool> sameName{.name = "opt", .help = "Conflicts"};
  constexpr CliArg<bool> sameShortName{.name = "other", .shortName = 'o', .help = "Conflicts"};
  EXPECT_DEATH(ArgsProcessor(1, argv.data(), {sameName}), "already in use");
  EXPECT_DEATH(ArgsProcessor(1, argv.data(), {sameShortName}), "already in use");
}

TEST(ArgsProcessorDeathTest, GetUnregisteredArg) {
  const ArgsProcessor args(0, nullptr);
  EXPECT_DEATH((void)args.get(Bot), "not registered");
}
#endif

}  // namespace uinta
