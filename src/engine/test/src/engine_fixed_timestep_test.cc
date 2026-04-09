#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "./utils.h"
#include "uinta/engine/engine.h"
#include "uinta/mock/mock_platform.h"

namespace uinta {

namespace {

constexpr time_t Step = 1.0 / 20;

class HookScene : public Scene {
 public:
  explicit HookScene(Engine* engine) noexcept : Scene(engine) {}

  std::function<void()> onTick = [] {};
  std::function<void()> onRender = [] {};
  std::vector<time_t> tickDeltas;
  std::vector<time_t> renderDeltas;
  i32 ticks = 0;

  void preTick(time_t delta) noexcept override { tickDeltas.push_back(delta); }
  void tick(time_t delta) noexcept override {
    tickDeltas.push_back(delta);
    ++ticks;
    onTick();
  }
  void postTick(time_t delta) noexcept override { tickDeltas.push_back(delta); }
  void render(time_t delta) noexcept override {
    renderDeltas.push_back(delta);
    onRender();
  }
};

}  // namespace

class EngineFixedTimestepTest : public UintaTestF {
 protected:
  // Cost of reading the clock. Like a real clock, the fake one always moves forward.
  static constexpr time_t ClockCost = 1e-6;

  MockPlatform platform;
  time_t clock = 0;
  i32 sleeps = 0;

  void SetUp() override {
    UintaTestF::SetUp();
    platform.onRuntime = [this] { return clock += ClockCost; };
    platform.onSleepFor = [this](time_t seconds) {
      EXPECT_GT(seconds, 0);
      clock += seconds;
      ++sleeps;
    };
  }

  // Requests a close at the start of the first iteration at or after `time`.
  void closeAt(Engine* engine, time_t time) noexcept {
    platform.onPollEvents = [this, engine, time] {
      if (clock >= time) {
        engine->state().isClosing(true);
      }
      return OkStatus();
    };
  }
};

TEST_F(EngineFixedTimestepTest, TickHooksReceiveExactlyStep) {
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(Step);
  auto* scene = engine.addScene<HookScene>();
  closeAt(&engine, 1);
  engine.run();

  ASSERT_FALSE(scene->tickDeltas.empty());
  for (auto delta : scene->tickDeltas) {
    EXPECT_EQ(Step, delta);
  }
}

TEST_F(EngineFixedTimestepTest, TickRateIsIndependentOfFrameTiming) {
  for (const time_t frameCost : {0.0, 0.0003, 0.007, 0.016, 0.049, 0.05, 0.13}) {
    for (const bool canRender : {true, false}) {
      clock = 0;
      MockPlatform local;
      local.onRuntime = platform.onRuntime;
      local.onSleepFor = platform.onSleepFor;
      local.onCanRender = [canRender] { return canRender; };
      auto engine = makeEngine(&local);
      engine.state().tickInterval(Step);
      local.onPollEvents = [this, &engine, frameCost] {
        if (clock >= 1) {
          engine.state().isClosing(true);
        }
        clock += frameCost;
        return OkStatus();
      };
      engine.run();
      // The closing iteration doesn't tick, so the time since the previous one is still pending.
      const auto pending = static_cast<i32>(std::ceil(frameCost / Step));
      EXPECT_LE(engine.state().tick(), 21) << "frameCost=" << frameCost;
      EXPECT_GE(engine.state().tick(), 19 - pending) << "frameCost=" << frameCost;
    }
  }
}

TEST_F(EngineFixedTimestepTest, OversleepingDoesNotSlowTheTickRate) {
  platform.onCanRender = [] { return false; };
  platform.onSleepFor = [this](time_t seconds) { clock += seconds + 0.004; };
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(Step);
  closeAt(&engine, 60);
  engine.run();
  EXPECT_NEAR(60 / Step, engine.state().tick(), 1);
}

TEST_F(EngineFixedTimestepTest, StallIsCappedAndLogged) {
  platform.onCanRender = [] { return false; };
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(1.0 / 32);
  engine.state().maxFrameTime(0.25);
  auto* scene = engine.addScene<HookScene>();
  i32 iteration = 0;
  i32 ticksBefore = 0;
  platform.onPollEvents = [&] {
    ++iteration;
    if (iteration == 2) {
      ticksBefore = scene->ticks;
      clock += 10;
    } else if (iteration == 4) {
      engine.state().isClosing(true);
    }
    return OkStatus();
  };
  ::testing::internal::CaptureStderr();
  engine.run();
  const auto log = ::testing::internal::GetCapturedStderr();

  // Iteration 2 sees the sleep before the stall; iteration 3 sees the stall.
  EXPECT_EQ(1, scene->ticks - ticksBefore - 8);
  EXPECT_NE(std::string::npos, log.find("dropping")) << log;
}

TEST_F(EngineFixedTimestepTest, StepLongerThanMaxFrameTimeDropsNothing) {
  platform.onCanRender = [] { return false; };
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(1);
  ASSERT_LT(engine.state().maxFrameTime(), 1);
  closeAt(&engine, 10.5);
  ::testing::internal::CaptureStderr();
  engine.run();
  const auto log = ::testing::internal::GetCapturedStderr();
  EXPECT_EQ(10, engine.state().tick());
  EXPECT_EQ(std::string::npos, log.find("dropping")) << log;
}

TEST_F(EngineFixedTimestepTest, TickAlphaStaysInRange) {
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(Step);
  auto* scene = engine.addScene<HookScene>();
  time_t minAlpha = 1;
  time_t maxAlpha = 0;
  scene->onRender = [&] {
    const auto alpha = engine.state().tickAlpha();
    EXPECT_GE(alpha, 0);
    EXPECT_LT(alpha, 1);
    minAlpha = std::min(minAlpha, alpha);
    maxAlpha = std::max(maxAlpha, alpha);
  };
  closeAt(&engine, 2);
  engine.run();
  EXPECT_LT(minAlpha, 0.2);
  EXPECT_GT(maxAlpha, 0.8);
}

TEST_F(EngineFixedTimestepTest, FramesFollowFrameIntervalWhenTicksAreFaster) {
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(1.0 / 500);
  engine.state().frameInterval(1.0 / 50);
  closeAt(&engine, 1);
  engine.run();
  EXPECT_NEAR(500, engine.state().tick(), 2);
  EXPECT_NEAR(50, engine.state().frame(), 2);
}

TEST_F(EngineFixedTimestepTest, FramesFollowFrameIntervalWhenTicksAreSlower) {
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(1.0 / 10);
  engine.state().frameInterval(1.0 / 50);
  engine.state().syncTicksToFrames(true);  // No effect with a tick interval
  auto* scene = engine.addScene<HookScene>();
  closeAt(&engine, 1);
  engine.run();
  EXPECT_NEAR(10, engine.state().tick(), 1);
  EXPECT_NEAR(50, engine.state().frame(), 2);
  for (size_t i = 1; i < scene->renderDeltas.size(); i++) {
    EXPECT_NEAR(1.0 / 50, scene->renderDeltas.at(i), 1e-4);
  }
}

TEST_F(EngineFixedTimestepTest, ClosingDuringTickStopsFurtherTicks) {
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(Step);
  auto* scene = engine.addScene<HookScene>();
  scene->onTick = [&] {
    if (scene->ticks == 2) {
      engine.state().isClosing(true);
    }
  };
  // Every iteration has several ticks pending.
  platform.onPollEvents = [this] {
    clock += 4 * Step;
    return OkStatus();
  };
  engine.run();
  EXPECT_EQ(2, scene->ticks);
  EXPECT_EQ(2, engine.state().tick());
}

TEST_F(EngineFixedTimestepTest, SkipsRenderStagesWhenPlatformCannotRender) {
  platform.onCanRender = [] { return false; };
  platform.onSwapBuffers = [] {
    ADD_FAILURE() << "swapBuffers() called";
    return OkStatus();
  };
  for (const bool isFixed : {true, false}) {
    MockPlatform local;
    clock = 0;
    local.onRuntime = platform.onRuntime;
    local.onSleepFor = platform.onSleepFor;
    local.onCanRender = platform.onCanRender;
    local.onSwapBuffers = platform.onSwapBuffers;
    auto engine = makeEngine(&local);
    if (isFixed) {
      engine.state().tickInterval(Step);
    }
    auto* scene = engine.addScene<HookScene>();
    scene->onTick = [&] { engine.state().isClosing(scene->ticks == 3); };
    engine.run();
    EXPECT_EQ(3, scene->ticks);
    EXPECT_TRUE(scene->renderDeltas.empty());
    EXPECT_EQ(0, engine.state().frame());
  }
}

TEST_F(EngineFixedTimestepTest, VariableTimestepNeverSleeps) {
  auto engine = makeEngine(&platform);
  auto* scene = engine.addScene<HookScene>();
  scene->onTick = [&] { engine.state().isClosing(scene->ticks == 3); };
  engine.run();
  EXPECT_EQ(0, sleeps);
}

TEST_F(EngineFixedTimestepTest, RunCanBeCalledAgain) {
  platform.onCanRender = [] { return false; };
  auto engine = makeEngine(&platform);
  engine.state().tickInterval(Step);
  closeAt(&engine, 1);
  engine.run();
  const auto firstTicks = engine.state().tick();

  engine.state().isClosing(false);
  closeAt(&engine, 2);
  engine.run();
  EXPECT_NEAR(20, engine.state().tick() - firstTicks, 1);
}

TEST_F(EngineFixedTimestepTest, InvalidIntervalsAreRejected) {
  EngineState state;
  constexpr auto Infinity = std::numeric_limits<time_t>::infinity();
  for (const time_t invalid : {0.0, -1.0, Infinity, std::nan("")}) {
    EXPECT_DEATH(state.tickInterval(invalid), "Tick interval must be positive");
    EXPECT_DEATH(state.maxFrameTime(invalid), "Max frame time must be positive");
  }
  state.tickInterval(Step);
  EXPECT_EQ(Step, state.tickInterval());
  state.tickInterval(std::nullopt);
  EXPECT_EQ(std::nullopt, state.tickInterval());
}

}  // namespace uinta
