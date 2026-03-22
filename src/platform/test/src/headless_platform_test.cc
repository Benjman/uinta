#include "uinta/headless_platform.h"

#include <gtest/gtest.h>

namespace uinta {

TEST(HeadlessPlatformTest, RuntimeNeverDecreases) {
  const HeadlessPlatform platform;
  auto previous = platform.runtime();
  EXPECT_GE(previous, 0);
  for (i32 i = 0; i < 1000; i++) {
    const auto current = platform.runtime();
    ASSERT_GE(current, previous);
    previous = current;
  }
}

TEST(HeadlessPlatformTest, SleepForBlocksForAtLeastTheGivenTime) {
  const HeadlessPlatform platform;
  const auto start = platform.runtime();
  platform.sleepFor(0.01);
  EXPECT_GE(platform.runtime() - start, 0.01);
}

TEST(HeadlessPlatformTest, RequestCloseDispatchesExactlyOnce) {
  HeadlessPlatform platform;
  i32 closeRequests = 0;
  platform.addListener<PlatformEvent::OnCloseRequest>([&closeRequests](const auto&) { ++closeRequests; });

  EXPECT_TRUE(platform.pollEvents().ok());
  EXPECT_EQ(0, closeRequests);

  platform.requestClose();
  platform.requestClose();
  EXPECT_EQ(0, closeRequests) << "Must only dispatch from pollEvents()";

  EXPECT_TRUE(platform.pollEvents().ok());
  EXPECT_TRUE(platform.pollEvents().ok());
  EXPECT_EQ(1, closeRequests);
}

TEST(HeadlessPlatformTest, HasNothingToDrawTo) {
  HeadlessPlatform platform;
  EXPECT_FALSE(platform.canRender());
  EXPECT_EQ(nullptr, platform.window());
  EXPECT_TRUE(platform.monitors().empty());
  EXPECT_EQ(std::nullopt, platform.primaryMonitor());

  i32 w = 1;
  i32 h = 1;
  platform.getAndUpdateWindowSize(&w, &h);
  EXPECT_EQ(0, w);
  EXPECT_EQ(0, h);

  EXPECT_TRUE(platform.registerInputHandlers(nullptr).ok());
  EXPECT_TRUE(platform.swapBuffers().ok());
  platform.makeFullscreen(true, nullptr);
}

}  // namespace uinta
