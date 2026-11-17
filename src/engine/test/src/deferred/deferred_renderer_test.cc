#include "uinta/deferred/deferred_renderer.h"

#include <gtest/gtest.h>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <map>
#include <string>
#include <vector>

#include "../utils.h"
#include "./deferred_test_utils.h"
#include "uinta/engine/engine.h"
#include "uinta/engine/engine_events.h"
#include "uinta/fbo.h"
#include "uinta/mock/mock_platform.h"

namespace uinta {

struct DeferredRendererTest : public UintaTestF {
 protected:
  GlStateTracker state;
  std::map<std::string, GLint> locations;
  std::vector<GLuint> drawTargets;  // draw framebuffer bound at each drawArrays

  void SetUp() override {
    UintaTestF::SetUp();
    state.install(&gl);
    gl.onCheckFramebufferStatus = [](auto) -> GLenum { return GL_FRAMEBUFFER_COMPLETE; };
    gl.onGetUniformLocation = [this](GLuint, const GLchar* name) -> GLint {
      auto [it, inserted] = locations.try_emplace(name, static_cast<GLint>(locations.size() + 1));
      return it->second;
    };
    gl.onDrawArrays = [this](auto, auto, auto) { drawTargets.push_back(state.drawFbo); };
  }
};

TEST_F(DeferredRendererTest, RegistersAsService) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  EXPECT_EQ(engine.service<DeferredRenderer>(), &renderer);
}

TEST_F(DeferredRendererTest, ViewportSizeChangeResizes) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  engine.dispatchers()->dispatch<EngineEvent::ViewportSizeChange>(ViewportSizeChange{800, 600});
  EXPECT_EQ(renderer.gbuffer()->width(), 800u);
  EXPECT_EQ(renderer.gbuffer()->height(), 600u);
  EXPECT_TRUE(renderer.gbuffer()->isComplete());
}

TEST_F(DeferredRendererTest, BeginFrameBindsAndClears) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 64);

  int clears = 0;
  gl.onClearBufferfi = [&](auto, auto, auto, auto) { ++clears; };

  EXPECT_FALSE(renderer.frameActive());
  renderer.beginFrame();
  EXPECT_TRUE(renderer.frameActive());
  EXPECT_EQ(state.drawFbo, renderer.gbuffer()->geometryFbo()->id());
  EXPECT_EQ(state.viewport, (std::array<GLint, 4>{0, 0, 128, 64}));
  EXPECT_TRUE(state.isEnabled(GL_DEPTH_TEST));
  EXPECT_EQ(state.depthMask, GL_TRUE);
  EXPECT_EQ(clears, 1);

  // A second begin in the same frame is a no-op.
  renderer.beginFrame();
  EXPECT_EQ(clears, 1);
}

TEST_F(DeferredRendererTest, BeginFrameIncompleteIsNoop) {
  gl.onCheckFramebufferStatus = [](auto) -> GLenum { return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT; };
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  ASSERT_FALSE(renderer.gbuffer()->isComplete());

  state.startLogging();
  renderer.beginFrame();
  EXPECT_FALSE(renderer.frameActive());
  EXPECT_TRUE(state.log.empty());

  renderer.resolve();
  EXPECT_TRUE(drawTargets.empty());
}

TEST_F(DeferredRendererTest, FrameInactiveAfterResolve) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.beginFrame();
  ASSERT_TRUE(renderer.frameActive());
  renderer.resolve();
  EXPECT_FALSE(renderer.frameActive());
}

TEST_F(DeferredRendererTest, ResolveWithoutBeginIsNoop) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.resolve();
  EXPECT_TRUE(drawTargets.empty());
}

TEST_F(DeferredRendererTest, UiLayerChangeResolvesOnce) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);

  renderer.beginFrame();
  engine.dispatchers()->dispatch<EngineEvent::RenderLayerChange>(RenderLayerChange{SceneLayer::UI});
  EXPECT_EQ(drawTargets.size(), 2u);
  EXPECT_FALSE(renderer.frameActive());

  engine.dispatchers()->dispatch<EngineEvent::RenderLayerChange>(RenderLayerChange{SceneLayer::Debug});
  EXPECT_EQ(drawTargets.size(), 2u) << "resolve must be idempotent within a frame";
}

TEST_F(DeferredRendererTest, DebugLayerChangeResolves) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.beginFrame();
  engine.dispatchers()->dispatch<EngineEvent::RenderLayerChange>(RenderLayerChange{SceneLayer::Debug});
  EXPECT_EQ(drawTargets.size(), 2u);
}

TEST_F(DeferredRendererTest, SimulationLayerChangeDoesNotResolve) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.beginFrame();
  engine.dispatchers()->dispatch<EngineEvent::RenderLayerChange>(RenderLayerChange{SceneLayer::Simulation});
  EXPECT_TRUE(drawTargets.empty());
  EXPECT_TRUE(renderer.frameActive());
}

TEST_F(DeferredRendererTest, CompositeTargetsDefaultFramebuffer) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.beginFrame();
  renderer.resolve();
  ASSERT_EQ(drawTargets.size(), 2u);
  EXPECT_EQ(drawTargets[0], renderer.gbuffer()->lightingFbo()->id());
  EXPECT_EQ(drawTargets[1], 0u);
}

TEST_F(DeferredRendererTest, CompositeTargetsCustomOutput) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  Fbo output(&gl);
  renderer.output(&output);
  renderer.beginFrame();
  renderer.resolve();
  ASSERT_EQ(drawTargets.size(), 2u);
  EXPECT_EQ(drawTargets[1], output.id());
  EXPECT_NE(output.id(), 0u);
}

TEST_F(DeferredRendererTest, CompositeDisabledSkipsDraw) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.compositeEnabled(false);
  renderer.beginFrame();
  renderer.resolve();
  ASSERT_EQ(drawTargets.size(), 1u);
  EXPECT_EQ(drawTargets[0], renderer.gbuffer()->lightingFbo()->id());
}

TEST_F(DeferredRendererTest, ForwardHookRunsBetweenLightingAndComposite) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);

  std::vector<std::string> events;
  gl.onDrawArrays = [&](auto, auto, auto) { events.push_back("draw:" + std::to_string(state.drawFbo)); };
  GLuint hookFbo = 0;
  GLboolean hookDepthMask = GL_TRUE;
  bool hookDepthTest = false;
  bool hookBlend = false;
  renderer.addForwardHook([&](DeferredRenderer* r) {
    EXPECT_EQ(r, &renderer);
    hookFbo = state.drawFbo;
    hookDepthMask = state.depthMask;
    hookDepthTest = state.isEnabled(GL_DEPTH_TEST);
    hookBlend = state.isEnabled(GL_BLEND);
    events.emplace_back("hook");
  });

  renderer.beginFrame();
  renderer.resolve();

  const auto lighting = std::to_string(renderer.gbuffer()->lightingFbo()->id());
  EXPECT_EQ(events, (std::vector<std::string>{"draw:" + lighting, "hook", "draw:0"}));
  EXPECT_EQ(hookFbo, renderer.gbuffer()->forwardFbo()->id());
  EXPECT_EQ(hookDepthMask, GL_FALSE);
  EXPECT_TRUE(hookDepthTest);
  EXPECT_TRUE(hookBlend);
  EXPECT_FALSE(state.isEnabled(GL_BLEND)) << "forward state restored after hooks";
}

TEST_F(DeferredRendererTest, LightsUploadedOnlyWhenDirty) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.lights()->addPointLight(PointLight{});

  int uploads = 0;
  gl.onUniform4fv = [&](auto, auto, const auto*) { ++uploads; };

  renderer.beginFrame();
  renderer.resolve();
  EXPECT_EQ(uploads, 2);
  EXPECT_FALSE(renderer.lights()->isDirty());

  renderer.beginFrame();
  renderer.resolve();
  EXPECT_EQ(uploads, 2);

  renderer.lights()->pointLight(0)->intensity = 5;
  renderer.beginFrame();
  renderer.resolve();
  EXPECT_EQ(uploads, 4);
}

TEST_F(DeferredRendererTest, PreviousFramebufferRestored) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);

  state.drawFbo = 77;
  state.readFbo = 77;
  state.viewport = {0, 0, 1024, 768};

  renderer.beginFrame();
  EXPECT_EQ(state.drawFbo, renderer.gbuffer()->geometryFbo()->id());
  renderer.resolve();
  EXPECT_EQ(state.drawFbo, 77u);
  EXPECT_EQ(state.readFbo, 77u);
  EXPECT_EQ(state.viewport, (std::array<GLint, 4>{0, 0, 1024, 768}));
}

TEST_F(DeferredRendererTest, InvViewProjectionUniform) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);

  const glm::mat4 view = glm::lookAt(glm::vec3(3, 4, 5), glm::vec3(0), glm::vec3(0, 1, 0));
  const glm::mat4 projection = glm::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f);
  renderer.viewMatrix(view);
  renderer.projectionMatrix(projection);

  std::map<GLint, glm::mat4> matrices;
  gl.onUniformMatrix4fv = [&](GLint l, GLsizei, GLboolean, const GLfloat* v) { matrices[l] = glm::make_mat4(v); };
  std::map<GLint, glm::vec3> vectors;
  gl.onUniform3f = [&](GLint l, GLfloat x, GLfloat y, GLfloat z) { vectors[l] = {x, y, z}; };

  renderer.beginFrame();
  renderer.resolve();

  const glm::mat4 expected = glm::inverse(projection * view);
  const glm::mat4& actual = matrices.at(locations.at("uInvViewProjection"));
  for (int c = 0; c < 4; ++c) {
    for (int r = 0; r < 4; ++r) {
      EXPECT_NEAR(actual[c][r], expected[c][r], 1e-4f) << "[" << c << "][" << r << "]";
    }
  }

  const glm::vec3 camera = vectors.at(locations.at("uCameraPos"));
  EXPECT_NEAR(camera.x, 3.0f, 1e-4f);
  EXPECT_NEAR(camera.y, 4.0f, 1e-4f);
  EXPECT_NEAR(camera.z, 5.0f, 1e-4f);

  // Geometry shader receives view/projection on beginFrame.
  EXPECT_EQ(matrices.at(locations.at("uView")), view);
  EXPECT_EQ(matrices.at(locations.at("uProjection")), projection);
}

TEST_F(DeferredRendererTest, ResizeAbortsActiveFrame) {
  MockPlatform platform;
  auto engine = makeEngine(&platform);
  DeferredRenderer renderer(&engine);
  renderer.resize(128, 128);
  renderer.beginFrame();
  ASSERT_TRUE(renderer.frameActive());
  renderer.resize(256, 256);
  EXPECT_FALSE(renderer.frameActive());
  EXPECT_EQ(state.drawFbo, 0u);
  renderer.resolve();
  EXPECT_TRUE(drawTargets.empty());
}

}  // namespace uinta
