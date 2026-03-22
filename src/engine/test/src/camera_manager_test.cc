#include "uinta/camera/camera_manager.h"

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <optional>
#include <string>

#include "./utils.h"
#include "uinta/camera/camera_serializer.h"
#include "uinta/input.h"
#include "uinta/input/input_system.h"
#include "uinta/mock/mock_platform.h"

namespace uinta {

class CameraManagerTest : public UintaTestF {
 protected:
  struct Result {
    f32 angle;
    f32 pitch;
    f32 dist;
    glm::vec3 target;
  };

  void SetUp() override {
    // Fall back to the default camera settings and keybindings.
    appConfig_.onGetFloat = [](const std::string&) { return std::nullopt; };
    appConfig_.onGetInt = [](const std::string&) { return std::nullopt; };
    appConfig_.onGetString = [](const std::string&) { return std::nullopt; };
  }

  // Applies one second of input, split evenly over `frames`, and returns how far each camera target moved.
  template <typename Begin, typename Step>
  Result simulate(i32 frames, Begin&& begin, Step&& step) noexcept {
    MockPlatform platform;
    auto engine = makeEngine(&platform);
    CameraManager manager(&engine);
    auto* system = engine.service<InputSystem>();
    auto* input = system->input();

    // Translation speed depends on distance, so settle it to make runs comparable.
    auto& config = manager.camera()->config();
    config.dist.force(10);
    config.angle.force(0);
    config.pitch.force(45);
    if (configure) {
      configure(manager.camera());
    }

    begin(input);
    for (i32 i = 0; i < frames; i++) {
      step(input, i);
      system->update(0);
      system->endFrame();
      manager.update(1.0 / frames);
    }
    const auto& target = config.target;
    return {
        .angle = config.angle.target(),
        .pitch = config.pitch.target() - 45,
        .dist = config.dist.target() - 10,
        .target = {target.x().target(), target.y().target(), target.z().target()},
    };
  }

  // Called once the engine and camera exist, before any input.
  std::function<void(Camera*)> configure;

  static constexpr i32 MouseEvents = 960;

  // Moves the cursor diagonally in `MouseEvents` steps spread evenly over the frames.
  Result drag(i32 frames, MouseButton button, f32 distance) noexcept {
    return simulate(
        frames, [&](Input* input) { ASSERT_TRUE(input->onMouseButton({0, 0, button, ACTION_PRESS, 0}).ok()); },
        [&](Input* input, i32 frame) {
          const i32 perFrame = MouseEvents / frames;
          for (i32 i = 1; i <= perFrame; i++) {
            const f32 position = distance * static_cast<f32>(frame * perFrame + i) / MouseEvents;
            ASSERT_TRUE(input->onCursorPos({position, position, -1, -1, 0}).ok());
          }
        });
  }
};

TEST_F(CameraManagerTest, MouseRotationIndependentOfFrameRate) {
  for (i32 frames : {30, 60, 960}) {
    const auto result = drag(frames, MOUSE_BUTTON_RIGHT, 100);
    EXPECT_NEAR(10, result.angle, 1e-2) << frames;
    EXPECT_NEAR(10, result.pitch, 1e-2) << frames;
  }
}

TEST_F(CameraManagerTest, MouseTranslationIndependentOfFrameRate) {
  const auto slow = drag(30, MOUSE_BUTTON_MIDDLE, 100);
  const auto fast = drag(960, MOUSE_BUTTON_MIDDLE, 100);
  EXPECT_GT(glm::length(slow.target), 0.1f);
  EXPECT_NEAR(slow.target.x, fast.target.x, 1e-2);
  EXPECT_NEAR(slow.target.z, fast.target.z, 1e-2);
}

// MockPlatform's window is 600 pixels tall, so a 600 pixel drag spans the visible height.
TEST_F(CameraManagerTest, MouseTranslationTracksCursor) {
  const auto result = drag(60, MOUSE_BUTTON_MIDDLE, 600);
  EXPECT_NEAR(2 * 10 * std::tan(glm::radians(45.0f) / 2), std::abs(result.target.x), 1e-2);
}

TEST_F(CameraManagerTest, TranslationFollowsProjection) {
  configure = [](Camera* camera) { camera->projection().fov = 90; };
  EXPECT_NEAR(20, std::abs(drag(60, MOUSE_BUTTON_MIDDLE, 600).target.x), 1e-2);

  configure = [](Camera* camera) {
    camera->projection().type = ProjectionType::Orthographic;
    camera->projection().orthoSize = 3;
  };
  EXPECT_NEAR(6, std::abs(drag(60, MOUSE_BUTTON_MIDDLE, 600).target.x), 1e-2);
}

TEST_F(CameraManagerTest, DispatchesProjectionOnlyWhenChanged) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  CameraManager manager(&engine);
  i32 count = 0;
  f32 aspect = 0;
  glm::mat4 projection(0);
  manager.addListener<CameraEvent::ProjectionMatrixUpdated>([&](const ProjectionMatrixUpdateEvent& event) {
    count++;
    aspect = event.aspect;
    projection = event.projection;
  });

  // The first update always dispatches, with the window's initial size.
  manager.update(0.016);
  EXPECT_EQ(1, count);
  EXPECT_FLOAT_EQ(800.0f / 600.0f, aspect);
  EXPECT_EQ(manager.camera()->projection().matrix(aspect), projection);

  manager.update(0.016);
  EXPECT_EQ(1, count);

  manager.camera()->projection().fov = 60;
  manager.update(0.016);
  EXPECT_EQ(2, count);
  EXPECT_EQ(manager.camera()->projection().matrix(aspect), projection);

  platform.window()->size(1000, 500);
  platform.dispatch<PlatformEvent::OnViewportSizeChange>(OnViewportSizeChangeEvent(nullptr, 1000, 500));
  manager.update(0.016);
  EXPECT_EQ(3, count);
  EXPECT_FLOAT_EQ(2, aspect);

  // Minimized: there's no valid projection to report.
  viewport_.size(0, 0);
  manager.update(0.016);
  EXPECT_EQ(3, count);
}

TEST_F(CameraManagerTest, ProjectionUsesViewportConfigKeys) {
  appConfig_.onGetFloat = [](const std::string& key) -> std::optional<f32> {
    if (key == "viewport.fov") {
      return 70.0f;
    }
    if (key == "viewport.orthoSize") {
      return 8.0f;
    }
    return std::nullopt;
  };
  appConfig_.onGetString = [](const std::string& key) -> std::optional<std::string> {
    if (key == "viewport.projection") {
      return "Orthographic";
    }
    return std::nullopt;
  };
  const auto projection = deserialize(&appConfig_).projection;
  EXPECT_EQ(ProjectionType::Orthographic, projection.type);
  EXPECT_FLOAT_EQ(70, projection.fov);
  EXPECT_FLOAT_EQ(8, projection.orthoSize);
  EXPECT_FLOAT_EQ(0.1f, projection.near);
}

TEST_F(CameraManagerTest, ScrollIndependentOfFrameRate) {
  auto scroll = [this](i32 frames) {
    return simulate(
        frames, [](Input*) {},
        [](Input* input, i32 frame) {
          if (frame == 0) {
            ASSERT_TRUE(input->onScroll({0, 1, -1, -1, 0}).ok());
          }
        });
  };
  const auto slow = scroll(30);
  EXPECT_LT(slow.dist, -0.1f);
  EXPECT_NEAR(slow.dist, scroll(5000).dist, 1e-3);
}

TEST_F(CameraManagerTest, HeldKeyScalesWithTime) {
  for (i32 frames : {30, 60, 960}) {
    const auto result = simulate(
        frames, [](Input* input) { ASSERT_TRUE(input->onKey({KEY_E, 0, ACTION_PRESS, 0}).ok()); }, [](Input*, i32) {});
    EXPECT_NEAR(90, result.angle, 1e-1) << frames;
  }
}

}  // namespace uinta
