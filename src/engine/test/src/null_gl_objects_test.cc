#include <gtest/gtest.h>

#include <array>
#include <glm/ext/matrix_float4x4.hpp>

#include "uinta/fbo.h"
#include "uinta/null_gl.h"
#include "uinta/shader.h"
#include "uinta/texture.h"
#include "uinta/uniform.h"
#include "uinta/vao.h"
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
  UniformMatrix4fv uniform("uniform", &shader);
  uniform = glm::mat4(2);
  EXPECT_EQ(glm::mat4(2), uniform.value());
}

TEST_F(NullOpenGLObjectsTest, Vbo) {
  Vbo vbo(gl, GL_ARRAY_BUFFER, 4);
  EXPECT_NE(0, vbo.id());
  VboGuard guard(&vbo);
  constexpr std::array<f32, 8> data{};
  vbo.bufferData(data.data(), sizeof(data), GL_STATIC_DRAW);
  EXPECT_EQ(static_cast<GLsizeiptr>(sizeof(data)), vbo.size());
}

TEST_F(NullOpenGLObjectsTest, Vao) {
  Vao vao(gl);
  EXPECT_NE(0, vao.id());
  VaoGuard guard(&vao);
  vao.linkAttribute(
      {.index = 0, .size = 3, .type = GL_FLOAT, .normalized = GL_FALSE, .stride = 3 * sizeof(f32), .offset = 0});
  std::array<u32, 3> elements = {0, 1, 2};
  vao.ebo(elements);
  ASSERT_NE(nullptr, vao.ebo());
  EXPECT_NE(0, vao.ebo()->id());
}

TEST_F(NullOpenGLObjectsTest, Texture) {
  Texture texture(gl, GL_TEXTURE_2D, 4, 4, 3, GL_LINEAR, GL_REPEAT);
  EXPECT_NE(0, texture.id());
  ActiveTextureGuard activeGuard(gl, GL_TEXTURE1);
  TextureGuard guard(&texture);
  texture.resize(8, 8);
  EXPECT_EQ(8, texture.width());
}

TEST_F(NullOpenGLObjectsTest, Fbo) {
  Texture texture(gl, GL_TEXTURE_2D, 4, 4, 3, GL_LINEAR, GL_REPEAT);
  Fbo fbo(gl);
  EXPECT_NE(0, fbo.id());
  FboGuard guard(&fbo);
  fbo.attachColorTexture(&texture);
  fbo.setDrawBuffers();
  EXPECT_TRUE(fbo.isComplete());
}

}  // namespace uinta
