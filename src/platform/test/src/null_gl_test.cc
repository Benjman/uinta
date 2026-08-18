#include "uinta/null_gl.h"

#include <gtest/gtest.h>

#include <array>

namespace uinta {

class NullOpenGLApiTest : public ::testing::Test {
 protected:
  const OpenGLApi* gl = NullOpenGLApi::Instance();
};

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
