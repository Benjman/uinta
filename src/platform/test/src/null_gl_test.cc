#include "uinta/null_gl.h"

#include <gtest/gtest.h>

#include <array>
#include <set>

namespace uinta {

class NullOpenGLApiTest : public ::testing::Test {
 protected:
  const OpenGLApi* gl = NullOpenGLApi::Instance();
};

TEST_F(NullOpenGLApiTest, GeneratedIdsAreNonZeroAndUnique) {
  constexpr GLsizei Count = 3;
  std::set<GLuint> ids;
  auto add = [&ids](GLuint id) {
    EXPECT_NE(0, id);
    EXPECT_TRUE(ids.insert(id).second) << "Duplicate ID: " << id;
  };

  for (auto gen :
       {&OpenGLApi::genBuffers, &OpenGLApi::genTextures, &OpenGLApi::genVertexArrays, &OpenGLApi::genFramebuffers}) {
    std::array<GLuint, Count> generated{};
    (gl->*gen)(Count, generated.data());
    for (auto id : generated) {
      add(id);
    }
  }
  for (GLsizei i = 0; i < Count; i++) {
    add(gl->createProgram());
    add(gl->createShader(GL_VERTEX_SHADER));
  }
}

TEST_F(NullOpenGLApiTest, GenWithZeroCountWritesNothing) {
  GLuint id = 42;
  gl->genBuffers(0, &id);
  EXPECT_EQ(42, id);
}

TEST_F(NullOpenGLApiTest, ShadersCompileAndLink) {
  GLint value = -1;
  gl->getShaderiv(1, GL_COMPILE_STATUS, &value);
  EXPECT_EQ(GL_TRUE, value);
  gl->getShaderiv(1, GL_INFO_LOG_LENGTH, &value);
  EXPECT_EQ(0, value);
  gl->getProgramiv(1, GL_LINK_STATUS, &value);
  EXPECT_EQ(GL_TRUE, value);
  gl->getProgramiv(1, GL_INFO_LOG_LENGTH, &value);
  EXPECT_EQ(0, value);
  EXPECT_EQ(0, gl->getUniformLocation(1, "uniform"));
}

TEST_F(NullOpenGLApiTest, InfoLogsAreEmpty) {
  for (auto getLog : {&OpenGLApi::getShaderInfoLog, &OpenGLApi::getProgramInfoLog}) {
    std::array<GLchar, 2> log = {'a', 'b'};
    GLsizei length = -1;
    (gl->*getLog)(1, static_cast<GLsizei>(log.size()), &length, log.data());
    EXPECT_EQ(0, length);
    EXPECT_STREQ("", log.data());

    // OpenGL allows a null length and an empty buffer.
    log = {'a', 'b'};
    (gl->*getLog)(1, 0, nullptr, log.data());
    EXPECT_EQ('a', log.front());
    (gl->*getLog)(1, 0, nullptr, nullptr);
  }
}

TEST_F(NullOpenGLApiTest, QueriesReturnUsableValues) {
  GLint value = -1;
  gl->getIntegerv(GL_ACTIVE_TEXTURE, &value);
  EXPECT_EQ(GL_TEXTURE0, value);
  gl->getIntegerv(GL_CULL_FACE_MODE, &value);
  EXPECT_EQ(0, value);

  std::array<GLint, 5> viewport = {1, 2, 3, 4, 5};
  gl->getIntegerv(GL_VIEWPORT, viewport.data());
  EXPECT_EQ((std::array<GLint, 5>{0, 0, 0, 0, 5}), viewport);

  GLboolean boolean = GL_TRUE;
  gl->getBooleanv(GL_DEPTH_WRITEMASK, &boolean);
  EXPECT_EQ(GL_FALSE, boolean);
  GLfloat number = 1;
  gl->getFloatv(GL_LINE_WIDTH, &number);
  EXPECT_EQ(0, number);

  EXPECT_EQ(static_cast<GLenum>(GL_FRAMEBUFFER_COMPLETE), gl->checkFramebufferStatus(GL_FRAMEBUFFER));
  ASSERT_NE(nullptr, gl->errorString(GL_NO_ERROR));
  EXPECT_EQ('\0', *gl->errorString(GL_NO_ERROR));
}

TEST_F(NullOpenGLApiTest, DoesNotTrackState) {
  gl->enable(GL_BLEND);
  EXPECT_FALSE(gl->isEnabled(GL_BLEND));
  gl->enablei(GL_BLEND, 0);
  EXPECT_FALSE(gl->isEnabledi(GL_BLEND, 0));
}

}  // namespace uinta
