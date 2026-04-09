#include <gtest/gtest.h>

#include <array>

#include "uinta/null_gl.h"
#include "uinta/shader.h"
#include "uinta/types.h"
#include "uinta/vbo.h"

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

TEST_F(NullOpenGLObjectsTest, Vbo) {
  Vbo vbo(gl, GL_ARRAY_BUFFER, 4);
  EXPECT_NE(0, vbo.id());
  VboGuard guard(&vbo);
  constexpr std::array<f32, 8> data{};
  vbo.bufferData(data.data(), sizeof(data), GL_STATIC_DRAW);
  EXPECT_EQ(static_cast<GLsizeiptr>(sizeof(data)), vbo.size());
}

}  // namespace uinta
