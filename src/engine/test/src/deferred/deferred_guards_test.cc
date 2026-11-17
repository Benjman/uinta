#include "uinta/deferred/deferred_guards.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <vector>

#include "./deferred_test_utils.h"
#include "uinta/deferred/gbuffer.h"
#include "uinta/mock/mock_gl.h"
#include "uinta/texture.h"

namespace uinta {

using Log = std::vector<std::string>;

struct DeferredGuardsTest : public testing::Test {
 protected:
  MockOpenGLApi gl;
  GlStateTracker state;

  void SetUp() override { state.install(&gl); }

  static std::string fb(GLuint id) { return "bindFramebuffer(fb," + std::to_string(id) + ")"; }
};

// --- FramebufferBindingGuard ------------------------------------------------

TEST_F(DeferredGuardsTest, FramebufferBindingGuardBindsAndRestoresDefault) {
  state.viewport = {1, 2, 3, 4};
  state.startLogging();
  {
    FramebufferBindingGuard guard(42, 100, 50, &gl);
    EXPECT_EQ(state.log, (Log{fb(42), "viewport(0,0,100,50)"}));
    EXPECT_EQ(state.drawFbo, 42u);
  }
  EXPECT_EQ(state.log, (Log{fb(42), "viewport(0,0,100,50)", fb(0), "viewport(1,2,3,4)"}));
  EXPECT_EQ(state.drawFbo, 0u);
  EXPECT_EQ(state.readFbo, 0u);
}

TEST_F(DeferredGuardsTest, FramebufferBindingGuardRestoresNonZeroPrevious) {
  state.drawFbo = 7;
  state.readFbo = 7;
  {
    FramebufferBindingGuard guard(42, 10, 10, &gl);
    EXPECT_EQ(state.drawFbo, 42u);
  }
  EXPECT_EQ(state.drawFbo, 7u);
  EXPECT_EQ(state.readFbo, 7u);
}

TEST_F(DeferredGuardsTest, FramebufferBindingGuardRestoresSplitDrawRead) {
  state.drawFbo = 7;
  state.readFbo = 9;
  state.startLogging();
  {
    FramebufferBindingGuard guard(42, 10, 10, &gl);
  }
  ASSERT_GE(state.log.size(), 4u);
  EXPECT_EQ(state.log[2], "bindFramebuffer(draw,7)");
  EXPECT_EQ(state.log[3], "bindFramebuffer(read,9)");
  EXPECT_EQ(state.drawFbo, 7u);
  EXPECT_EQ(state.readFbo, 9u);
}

// --- CapabilityStateGuard ---------------------------------------------------

TEST_F(DeferredGuardsTest, CapabilityStateGuardEnablesWhenDisabled) {
  state.capabilities[GL_BLEND] = false;
  state.startLogging();
  {
    CapabilityStateGuard guard(GL_BLEND, true, &gl);
  }
  EXPECT_EQ(state.log, (Log{"enable(blend)", "disable(blend)"}));
}

TEST_F(DeferredGuardsTest, CapabilityStateGuardDisablesWhenEnabled) {
  state.capabilities[GL_DEPTH_TEST] = true;
  state.startLogging();
  {
    CapabilityStateGuard guard(GL_DEPTH_TEST, false, &gl);
    EXPECT_FALSE(state.isEnabled(GL_DEPTH_TEST));
  }
  EXPECT_EQ(state.log, (Log{"disable(depth)", "enable(depth)"}));
  EXPECT_TRUE(state.isEnabled(GL_DEPTH_TEST));
}

TEST_F(DeferredGuardsTest, CapabilityStateGuardNoCallsWhenAlreadyEnabled) {
  state.capabilities[GL_CULL_FACE] = true;
  state.startLogging();
  {
    CapabilityStateGuard guard(GL_CULL_FACE, true, &gl);
  }
  EXPECT_TRUE(state.log.empty());
}

TEST_F(DeferredGuardsTest, CapabilityStateGuardNoCallsWhenAlreadyDisabled) {
  state.capabilities[GL_CULL_FACE] = false;
  state.startLogging();
  {
    CapabilityStateGuard guard(GL_CULL_FACE, false, &gl);
  }
  EXPECT_TRUE(state.log.empty());
}

// --- FullscreenPassGuard ----------------------------------------------------

TEST_F(DeferredGuardsTest, FullscreenPassGuardDisablesEverythingAndRestores) {
  for (GLenum cap : {GL_DEPTH_TEST, GL_BLEND, GL_CULL_FACE, GL_STENCIL_TEST, GL_FRAMEBUFFER_SRGB}) {
    state.capabilities[cap] = true;
  }
  state.depthMask = GL_TRUE;
  state.startLogging();
  {
    FullscreenPassGuard guard(&gl);
    EXPECT_EQ(state.log, (Log{"disable(depth)", "depthMask(false)", "disable(blend)", "disable(cull)",
                              "disable(stencil)", "disable(srgb)"}));
  }
  EXPECT_EQ(state.log, (Log{"disable(depth)", "depthMask(false)", "disable(blend)", "disable(cull)", "disable(stencil)",
                            "disable(srgb)", "enable(srgb)", "enable(stencil)", "enable(cull)", "enable(blend)",
                            "depthMask(true)", "enable(depth)"}));
}

// --- GBufferGeometryGuard ---------------------------------------------------

TEST_F(DeferredGuardsTest, GeometryGuardSetsStateClearsAndRestoresInReverse) {
  GBuffer gbuffer(64, 32, &gl);
  const GLuint geometry = gbuffer.geometryFbo()->id();
  state.viewport = {0, 0, 800, 600};
  state.depthMask = GL_FALSE;
  state.cullMode = GL_FRONT;
  state.capabilities[GL_BLEND] = true;
  state.startLogging();
  {
    GBufferGeometryGuard guard(&gbuffer);
    EXPECT_EQ(state.log, (Log{
                             fb(geometry),
                             "viewport(0,0,64,32)",
                             "enable(depth)",
                             "depthMask(true)",
                             "disable(blend)",
                             "enable(cull)",
                             "cullFace(back)",
                             "clearBufferfv(color,0)",
                             "clearBufferfv(color,1)",
                             "clearBufferfv(color,2)",
                             "clearBufferfi",
                         }));
  }
  const Log tail(state.log.begin() + 11, state.log.end());
  EXPECT_EQ(tail, (Log{
                      "cullFace(front)",
                      "disable(cull)",
                      "enable(blend)",
                      "depthMask(false)",
                      "disable(depth)",
                      fb(0),
                      "viewport(0,0,800,600)",
                  }));
}

TEST_F(DeferredGuardsTest, GeometryGuardEnablesDepthMaskBeforeClear) {
  GBuffer gbuffer(16, 16, &gl);
  state.depthMask = GL_FALSE;
  state.startLogging();
  {
    GBufferGeometryGuard guard(&gbuffer);
  }
  auto mask = std::ranges::find(state.log, "depthMask(true)");
  auto clear = std::ranges::find_if(state.log, [](const auto& s) { return s.starts_with("clearBuffer"); });
  ASSERT_NE(mask, state.log.end());
  ASSERT_NE(clear, state.log.end());
  EXPECT_LT(mask, clear);
}

TEST_F(DeferredGuardsTest, GeometryGuardWithoutClear) {
  GBuffer gbuffer(16, 16, &gl);
  state.startLogging();
  {
    GBufferGeometryGuard guard(&gbuffer, false);
  }
  EXPECT_EQ(std::ranges::count_if(state.log, [](const auto& s) { return s.starts_with("clearBuffer"); }), 0);
  EXPECT_EQ(state.log.front(), fb(gbuffer.geometryFbo()->id()));
}

// --- ForwardPassGuard -------------------------------------------------------

TEST_F(DeferredGuardsTest, ForwardPassGuardState) {
  GBuffer gbuffer(64, 64, &gl);
  state.depthMask = GL_TRUE;
  state.capabilities[GL_STENCIL_TEST] = true;
  state.blendSrc = GL_ONE;
  state.blendDst = GL_ZERO;
  {
    ForwardPassGuard guard(&gbuffer);
    EXPECT_EQ(state.drawFbo, gbuffer.forwardFbo()->id());
    EXPECT_TRUE(state.isEnabled(GL_DEPTH_TEST));
    EXPECT_EQ(state.depthMask, GL_FALSE);
    EXPECT_TRUE(state.isEnabled(GL_BLEND));
    EXPECT_EQ(state.blendSrc, static_cast<GLenum>(GL_SRC_ALPHA));
    EXPECT_EQ(state.blendDst, static_cast<GLenum>(GL_ONE_MINUS_SRC_ALPHA));
    EXPECT_TRUE(state.isEnabled(GL_CULL_FACE));
    EXPECT_EQ(state.cullMode, static_cast<GLenum>(GL_BACK));
    EXPECT_FALSE(state.isEnabled(GL_STENCIL_TEST));
  }
  EXPECT_EQ(state.drawFbo, 0u);
  EXPECT_FALSE(state.isEnabled(GL_DEPTH_TEST));
  EXPECT_EQ(state.depthMask, GL_TRUE);
  EXPECT_FALSE(state.isEnabled(GL_BLEND));
  EXPECT_EQ(state.blendSrc, static_cast<GLenum>(GL_ONE));
  EXPECT_EQ(state.blendDst, static_cast<GLenum>(GL_ZERO));
  EXPECT_FALSE(state.isEnabled(GL_CULL_FACE));
  EXPECT_TRUE(state.isEnabled(GL_STENCIL_TEST));
}

// --- GBufferTextureGuard ----------------------------------------------------

TEST_F(DeferredGuardsTest, TextureGuardBindsUnitsAndRestoresActiveUnit) {
  Texture a(GL_TEXTURE_2D, 0, 0, 0, 0, 0, &gl);
  Texture b(GL_TEXTURE_2D, 0, 0, 0, 0, 0, &gl);
  state.activeTexture = GL_TEXTURE5;
  const std::array<TextureUnitBinding, 3> bindings = {{
      {0, &a},
      {2, nullptr},
      {3, &b},
  }};
  state.startLogging();
  {
    GBufferTextureGuard guard(bindings, &gl);
    EXPECT_EQ(state.log, (Log{
                             "activeTexture(0)",
                             "bindTexture(" + std::to_string(a.id()) + ")",
                             "activeTexture(3)",
                             "bindTexture(" + std::to_string(b.id()) + ")",
                         }));
  }
  const Log tail(state.log.begin() + 4, state.log.end());
  EXPECT_EQ(tail,
            (Log{"activeTexture(3)", "bindTexture(0)", "activeTexture(0)", "bindTexture(0)", "activeTexture(5)"}));
  EXPECT_EQ(state.activeTexture, static_cast<GLenum>(GL_TEXTURE5));
}

}  // namespace uinta
