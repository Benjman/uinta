#include "uinta/deferred/gbuffer.h"

#include <gtest/gtest.h>

#include <map>
#include <tuple>
#include <vector>

#include "./deferred_test_utils.h"
#include "uinta/mock/mock_gl.h"

namespace uinta {

struct GBufferTest : public testing::Test {
 protected:
  MockOpenGLApi gl;
  GlStateTracker state;

  void SetUp() override { state.install(&gl); }
};

TEST_F(GBufferTest, AllocatesFiveTexturesAndThreeFbos) {
  int textures = 0;
  int fbos = 0;
  gl.onGenTextures = [&](GLsizei n, GLuint* ids) {
    *ids = static_cast<GLuint>(100 + textures);
    textures += n;
  };
  gl.onGenFramebuffers = [&](GLsizei n, GLuint* ids) {
    *ids = static_cast<GLuint>(10 + fbos);
    fbos += n;
  };

  GBuffer gbuffer(64, 32, &gl);

  EXPECT_EQ(textures, 5);
  EXPECT_EQ(fbos, 3);
  EXPECT_TRUE(gbuffer.isAllocated());
  EXPECT_TRUE(gbuffer.isComplete());
  EXPECT_EQ(gbuffer.width(), 64u);
  EXPECT_EQ(gbuffer.height(), 32u);
  ASSERT_NE(gbuffer.geometryFbo(), nullptr);
  ASSERT_NE(gbuffer.lightingFbo(), nullptr);
  ASSERT_NE(gbuffer.forwardFbo(), nullptr);
  EXPECT_NE(gbuffer.geometryFbo()->id(), gbuffer.lightingFbo()->id());
  EXPECT_NE(gbuffer.lightingFbo()->id(), gbuffer.forwardFbo()->id());
}

TEST_F(GBufferTest, TextureFormatsAndSizes) {
  std::vector<std::tuple<GLenum, GLsizei, GLsizei>> storage;
  gl.onTexStorage2D = [&](GLenum, GLsizei, GLenum format, GLsizei w, GLsizei h) { storage.emplace_back(format, w, h); };

  GBuffer gbuffer(64, 32, &gl);

  ASSERT_EQ(storage.size(), 5u);
  EXPECT_EQ(std::get<0>(storage[0]), static_cast<GLenum>(GL_SRGB8_ALPHA8));
  EXPECT_EQ(std::get<0>(storage[1]), static_cast<GLenum>(GL_RGBA16F));
  EXPECT_EQ(std::get<0>(storage[2]), static_cast<GLenum>(GL_RGBA8));
  EXPECT_EQ(std::get<0>(storage[3]), static_cast<GLenum>(GL_DEPTH24_STENCIL8));
  EXPECT_EQ(std::get<0>(storage[4]), static_cast<GLenum>(GL_RGBA16F));
  for (const auto& [format, w, h] : storage) {
    EXPECT_EQ(w, 64);
    EXPECT_EQ(h, 32);
  }
}

TEST_F(GBufferTest, AttachmentLayout) {
  // fbo id -> (attachment -> texture id)
  std::map<GLuint, std::map<GLenum, GLuint>> attachments;
  gl.onFramebufferTexture2D = [&](GLenum, GLenum attachment, GLenum, GLuint texture, GLint) {
    attachments[state.drawFbo][attachment] = texture;
  };

  GBuffer gbuffer(64, 64, &gl);

  const auto& geometry = attachments[gbuffer.geometryFbo()->id()];
  ASSERT_EQ(geometry.size(), 4u);
  EXPECT_EQ(geometry.at(GL_COLOR_ATTACHMENT0), gbuffer.attachment(GBufferAttachment::AlbedoAo)->id());
  EXPECT_EQ(geometry.at(GL_COLOR_ATTACHMENT1), gbuffer.attachment(GBufferAttachment::Normal)->id());
  EXPECT_EQ(geometry.at(GL_COLOR_ATTACHMENT2), gbuffer.attachment(GBufferAttachment::Material)->id());
  EXPECT_EQ(geometry.at(GL_DEPTH_STENCIL_ATTACHMENT), gbuffer.depthStencil()->id());

  const auto& lighting = attachments[gbuffer.lightingFbo()->id()];
  ASSERT_EQ(lighting.size(), 1u) << "lighting FBO must not attach depth (it samples it)";
  EXPECT_EQ(lighting.at(GL_COLOR_ATTACHMENT0), gbuffer.hdr()->id());

  const auto& forward = attachments[gbuffer.forwardFbo()->id()];
  ASSERT_EQ(forward.size(), 2u);
  EXPECT_EQ(forward.at(GL_COLOR_ATTACHMENT0), gbuffer.hdr()->id());
  EXPECT_EQ(forward.at(GL_DEPTH_STENCIL_ATTACHMENT), gbuffer.depthStencil()->id());
}

TEST_F(GBufferTest, DrawBuffersPerFbo) {
  std::map<GLuint, std::vector<GLenum>> drawBuffers;
  gl.onDrawBuffers = [&](GLsizei n, const GLenum* bufs) { drawBuffers[state.drawFbo].assign(bufs, bufs + n); };

  GBuffer gbuffer(64, 64, &gl);

  EXPECT_EQ(drawBuffers[gbuffer.geometryFbo()->id()],
            (std::vector<GLenum>{GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2}));
  EXPECT_EQ(drawBuffers[gbuffer.lightingFbo()->id()], std::vector<GLenum>{GL_COLOR_ATTACHMENT0});
  EXPECT_EQ(drawBuffers[gbuffer.forwardFbo()->id()], std::vector<GLenum>{GL_COLOR_ATTACHMENT0});
}

TEST_F(GBufferTest, LabelsObjects) {
  int labels = 0;
  gl.onObjectLabel = [&](GLenum, GLuint, GLsizei, const GLchar*) { ++labels; };
  GBuffer gbuffer(8, 8, &gl);
  EXPECT_EQ(labels, 8);
}

TEST_F(GBufferTest, ResizeReallocatesAndDeletesOldObjects) {
  // Declared before the GBuffer: its destructor still fires the delete hooks.
  std::vector<GLuint> deletedTextures;
  std::vector<GLuint> deletedFbos;
  GBuffer gbuffer(64, 64, &gl);
  const GLuint oldGeometry = gbuffer.geometryFbo()->id();
  const GLuint oldHdr = gbuffer.hdr()->id();

  gl.onDeleteTextures = [&](GLsizei, const GLuint* ids) { deletedTextures.push_back(*ids); };
  gl.onDeleteFramebuffers = [&](GLsizei, GLuint* ids) { deletedFbos.push_back(*ids); };

  gbuffer.resize(128, 96);

  EXPECT_EQ(deletedTextures.size(), 5u);
  EXPECT_EQ(deletedFbos.size(), 3u);
  EXPECT_NE(std::ranges::find(deletedFbos, oldGeometry), deletedFbos.end());
  EXPECT_NE(std::ranges::find(deletedTextures, oldHdr), deletedTextures.end());
  EXPECT_EQ(gbuffer.width(), 128u);
  EXPECT_EQ(gbuffer.height(), 96u);
  EXPECT_NE(gbuffer.geometryFbo()->id(), oldGeometry);
  EXPECT_NE(gbuffer.hdr()->id(), oldHdr);
  EXPECT_TRUE(gbuffer.isComplete());
}

TEST_F(GBufferTest, ResizeSameSizeIsNoop) {
  // Declared before the GBuffer: its destructor still fires the delete hooks.
  int generated = 0;
  int deleted = 0;
  GBuffer gbuffer(64, 64, &gl);
  gl.onGenTextures = [&](GLsizei, GLuint*) { ++generated; };
  gl.onGenFramebuffers = [&](GLsizei, GLuint*) { ++generated; };
  gl.onDeleteTextures = [&](GLsizei, const GLuint*) { ++deleted; };
  gl.onDeleteFramebuffers = [&](GLsizei, GLuint*) { ++deleted; };

  gbuffer.resize(64, 64);

  EXPECT_EQ(generated, 0);
  EXPECT_EQ(deleted, 0);
}

TEST_F(GBufferTest, ZeroSizeDefersAllocation) {
  int generated = 0;
  gl.onGenTextures = [&](GLsizei, GLuint* ids) { *ids = static_cast<GLuint>(100 + generated++); };

  GBuffer gbuffer(0, 64, &gl);
  EXPECT_EQ(generated, 0);
  EXPECT_FALSE(gbuffer.isAllocated());
  EXPECT_FALSE(gbuffer.isComplete());
  EXPECT_EQ(gbuffer.geometryFbo(), nullptr);
  EXPECT_EQ(gbuffer.hdr(), nullptr);

  gbuffer.resize(32, 32);
  EXPECT_EQ(generated, 5);
  EXPECT_TRUE(gbuffer.isAllocated());

  gbuffer.resize(32, 0);
  EXPECT_FALSE(gbuffer.isAllocated());
  EXPECT_FALSE(gbuffer.isComplete());
}

TEST_F(GBufferTest, IncompleteFboIsReported) {
  gl.onCheckFramebufferStatus = [](GLenum) -> GLenum { return GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT; };
  GBuffer gbuffer(64, 64, &gl);
  EXPECT_TRUE(gbuffer.isAllocated());
  EXPECT_FALSE(gbuffer.isComplete());
}

TEST_F(GBufferTest, OnlyOneIncompleteFboFailsTheBuffer) {
  int checks = 0;
  gl.onCheckFramebufferStatus = [&](GLenum) -> GLenum {
    // Fail only the forward FBO (third check).
    return (++checks == 3) ? GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT : GL_FRAMEBUFFER_COMPLETE;
  };
  GBuffer gbuffer(64, 64, &gl);
  EXPECT_FALSE(gbuffer.isComplete());
}

TEST_F(GBufferTest, ClearGeometryUsesClearBuffer) {
  GBuffer gbuffer(64, 64, &gl);

  std::vector<std::pair<GLint, std::array<GLfloat, 4>>> colorClears;
  int depthStencilClears = 0;
  int legacyClears = 0;
  gl.onClearBufferfv = [&](GLenum buffer, GLint drawbuffer, const GLfloat* value) {
    EXPECT_EQ(buffer, static_cast<GLenum>(GL_COLOR));
    colorClears.push_back({drawbuffer, {value[0], value[1], value[2], value[3]}});
  };
  gl.onClearBufferfi = [&](GLenum buffer, GLint drawbuffer, GLfloat depth, GLint stencil) {
    EXPECT_EQ(buffer, static_cast<GLenum>(GL_DEPTH_STENCIL));
    EXPECT_EQ(drawbuffer, 0);
    EXPECT_FLOAT_EQ(depth, 1.0f);
    EXPECT_EQ(stencil, 0);
    ++depthStencilClears;
  };
  gl.onClear = [&](GLbitfield) { ++legacyClears; };
  gl.onClearColor = [&](auto, auto, auto, auto) { ++legacyClears; };

  gbuffer.clearGeometry();

  ASSERT_EQ(colorClears.size(), 3u);
  EXPECT_EQ(colorClears[0].first, 0);
  EXPECT_EQ(colorClears[0].second, (std::array<GLfloat, 4>{0, 0, 0, 1}));
  EXPECT_EQ(colorClears[1].first, 1);
  EXPECT_EQ(colorClears[1].second, (std::array<GLfloat, 4>{0, 0, 0, 0}));
  EXPECT_EQ(colorClears[2].first, 2);
  EXPECT_EQ(colorClears[2].second, (std::array<GLfloat, 4>{0, 0, 0, 0}));
  EXPECT_EQ(depthStencilClears, 1);
  EXPECT_EQ(legacyClears, 0);
}

TEST_F(GBufferTest, ClearLightingUsesBackground) {
  GBuffer gbuffer(64, 64, &gl);
  std::vector<std::array<GLfloat, 4>> clears;
  gl.onClearBufferfv = [&](GLenum, GLint drawbuffer, const GLfloat* value) {
    EXPECT_EQ(drawbuffer, 0);
    clears.push_back({value[0], value[1], value[2], value[3]});
  };
  gbuffer.clearLighting(glm::vec4(0.1, 0.2, 0.3, 1.0));
  ASSERT_EQ(clears.size(), 1u);
  EXPECT_FLOAT_EQ(clears[0][0], 0.1f);
  EXPECT_FLOAT_EQ(clears[0][1], 0.2f);
  EXPECT_FLOAT_EQ(clears[0][2], 0.3f);
  EXPECT_FLOAT_EQ(clears[0][3], 1.0f);
}

}  // namespace uinta
