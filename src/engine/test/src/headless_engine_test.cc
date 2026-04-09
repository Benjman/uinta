#include <gtest/gtest.h>

#include "./utils.h"
#include "uinta/engine/engine.h"
#include "uinta/headless_platform.h"

namespace uinta {

namespace {

class CloseAfterTicksScene : public Scene {
 public:
  CloseAfterTicksScene(Engine* engine, HeadlessPlatform* platform, i32 ticks) noexcept
      : Scene(engine), platform_(platform), remaining_(ticks) {}

  void tick(time_t /*unused*/) noexcept override {
    if (--remaining_ == 0) {
      platform_->requestClose();
    }
  }

  void preRender(time_t /*unused*/) noexcept override { ADD_FAILURE() << "preRender() called"; }
  void render(time_t /*unused*/) noexcept override { ADD_FAILURE() << "render() called"; }
  void renderUi(time_t /*unused*/) noexcept override { ADD_FAILURE() << "renderUi() called"; }
  void renderDebug(time_t /*unused*/) noexcept override { ADD_FAILURE() << "renderDebug() called"; }
  void postRender(time_t /*unused*/) noexcept override { ADD_FAILURE() << "postRender() called"; }

 private:
  HeadlessPlatform* platform_;
  i32 remaining_;
};

}  // namespace

class HeadlessEngineTest : public UintaTestF {
 protected:
  HeadlessPlatform platform_;
};

TEST_F(HeadlessEngineTest, RequestCloseStopsFixedTimestep) {
  auto engine = makeEngine(&platform_);
  i32 closeRequests = 0;
  platform_.addListener<PlatformEvent::OnCloseRequest>([&closeRequests](const auto&) { ++closeRequests; });
  engine.state().tickInterval(1.0 / 1000);
  engine.addScene<CloseAfterTicksScene>(&platform_, 10);
  engine.run();
  EXPECT_EQ(1, closeRequests);
  EXPECT_GE(engine.state().tick(), 10);
  EXPECT_EQ(0, engine.state().frame());
}

TEST_F(HeadlessEngineTest, RequestCloseStopsVariableTimestep) {
  auto engine = makeEngine(&platform_);
  engine.addScene<CloseAfterTicksScene>(&platform_, 10);
  engine.run();
  EXPECT_GE(engine.state().tick(), 10);
  EXPECT_EQ(0, engine.state().frame());
}

TEST_F(HeadlessEngineTest, CloseRequestedBeforeRunIsHonored) {
  auto engine = makeEngine(&platform_);
  engine.state().tickInterval(1);
  platform_.requestClose();
  engine.run();
  EXPECT_EQ(0, engine.state().tick());
}

}  // namespace uinta
