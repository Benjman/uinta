#include <gtest/gtest.h>

#include <utility>
#include <vector>

#include "uinta/mock/mock_gl.h"

namespace uinta {

class BlendGuardTest : public ::testing::Test {
 protected:
  MockOpenGLApi gl;
  std::vector<std::pair<GLenum, GLenum>> blendFuncs;

  void SetUp() override {
    gl.onIsEnabled = [](GLenum) { return false; };
    gl.onGetIntegerv = [](GLenum pname, GLint* data) {
      if (pname == GL_BLEND_SRC) {
        *data = GL_DST_COLOR;
      } else if (pname == GL_BLEND_DST) {
        *data = GL_SRC_COLOR;
      }
    };
    gl.onBlendFunc = [this](GLenum sfactor, GLenum dfactor) { blendFuncs.emplace_back(sfactor, dfactor); };
  }
};

TEST_F(BlendGuardTest, RestoresPreviousBlendFuncFromInjectedApi) {
  {
    BlendGuard guard(&gl, GL_ONE, GL_ZERO);
    ASSERT_FALSE(blendFuncs.empty());
    EXPECT_EQ(std::make_pair(GLenum{GL_ONE}, GLenum{GL_ZERO}), blendFuncs.back());
  }
  EXPECT_EQ(std::make_pair(GLenum{GL_DST_COLOR}, GLenum{GL_SRC_COLOR}), blendFuncs.back());
}

}  // namespace uinta
