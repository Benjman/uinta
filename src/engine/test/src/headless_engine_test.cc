#include <gtest/gtest.h>

#include <array>
#include <glm/ext/matrix_float4x4.hpp>

#include "./utils.h"
#include "uinta/engine/engine.h"
#include "uinta/fbo.h"
#include "uinta/headless_platform.h"
#include "uinta/null_gl.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/texture.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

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

// Written the way a desktop scene is: it owns GL objects and gets the API from the engine.
class GlScene : public CloseAfterTicksScene {
 public:
  GlScene(Engine* engine, HeadlessPlatform* platform, i32 ticks) noexcept
      : CloseAfterTicksScene(engine, platform, ticks),
        gl_(engine->service<const OpenGLApi>()),
        shader_(gl_),
        vao_(gl_),
        vbo_(gl_),
        texture_(gl_, GL_TEXTURE_2D, 4, 4),
        fbo_(gl_) {
    ShaderGuard shaderGuard(&shader_);
    VaoGuard vaoGuard(&vao_);
    VboGuard vboGuard(&vbo_);
    constexpr std::array<f32, 9> vertices{};
    vbo_.bufferData(vertices.data(), sizeof(vertices), GL_STATIC_DRAW);
    shader_.linkAttributes(&vao_);
    FboGuard fboGuard(&fbo_);
    fbo_.attachColorTexture(&texture_);
    EXPECT_TRUE(fbo_.isComplete());
    BlendGuard blendGuard(gl_);
    DepthTestGuard depthTestGuard(gl_);
    CullFaceGuard cullFaceGuard(gl_);
  }

 private:
  const OpenGLApi* gl_;
  BasicShader shader_;
  Vao vao_;
  Vbo vbo_;
  Texture texture_;
  Fbo fbo_;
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

// The setup from a headless `main()`, with nothing mocked but the config.
TEST_F(HeadlessEngineTest, RunsSceneWithGlObjects) {
  auto dependencies = engineDependencies(&platform_);
  dependencies.gl = NullOpenGLApi::Instance();
  Engine engine(dependencies);
  constexpr time_t Step = 1.0 / 200;
  constexpr i32 Ticks = 20;
  engine.state().tickInterval(Step);
  engine.addScene<GlScene>(&platform_, Ticks);

  const auto start = platform_.runtime();
  engine.run();

  EXPECT_GE(engine.state().tick(), Ticks);
  EXPECT_GE(platform_.runtime() - start, Ticks * Step) << "Ticks must not run ahead of real time";
  EXPECT_EQ(0, engine.state().frame());
}

}  // namespace uinta
