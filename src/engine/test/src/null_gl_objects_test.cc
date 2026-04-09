#include <gtest/gtest.h>

#include "uinta/null_gl.h"
#include "uinta/shader.h"

namespace uinta {

// Each engine GL object must be usable from construction to destruction without a context.
class NullOpenGLObjectsTest : public ::testing::Test {
 protected:
  const OpenGLApi* gl = NullOpenGLApi::Instance();
};

TEST_F(NullOpenGLObjectsTest, ShaderFromSources) {
  auto shader = Shader::FromSources({{GL_VERTEX_SHADER, "void main() {}"}, {GL_FRAGMENT_SHADER, "void main() {}"}}, gl);
  EXPECT_NE(0, shader.id());
  ShaderGuard guard(&shader);
}

}  // namespace uinta
