#ifndef SRC_ENGINE_INCLUDE_UINTA_SHADERS_TEXT_SHADER_H_
#define SRC_ENGINE_INCLUDE_UINTA_SHADERS_TEXT_SHADER_H_

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>

#include "uinta/gl.h"
#include "uinta/shader.h"
#include "uinta/types.h"
#include "uinta/uniform.h"
#include "uinta/vao.h"

namespace uinta {

struct TextVertex {
  glm::vec3 position;
  glm::vec2 uv;
  u32 color;  // From `glm::packUnorm4x8`.
};

class TextShader : public Shader {
  static constexpr auto FragmentShaderPath = "shader/text.fs.glsl";
  static constexpr auto VertexShaderPath = "shader/text.vs.glsl";

 public:
  Uniform1i atlas = {"uAtlas", this};
  Uniform1f distanceRange = {"uDistanceRange", this};
  UniformMatrix4fv viewProjection = {"uViewProjection", this};

  explicit TextShader(const OpenGLApi* gl) noexcept
      : Shader(
            {
                {GL_VERTEX_SHADER, VertexShaderPath},
                {GL_FRAGMENT_SHADER, FragmentShaderPath},
            },
            gl) {}

  void linkAttributes(const Vao* vao) const noexcept override {
    constexpr auto Stride = static_cast<GLsizei>(sizeof(TextVertex));
    vao->linkAttribute({0, 3, GL_FLOAT, GL_FALSE, Stride, offsetof(TextVertex, position)});
    vao->linkAttribute({1, 2, GL_FLOAT, GL_FALSE, Stride, offsetof(TextVertex, uv)});
    vao->linkAttribute({2, 4, GL_UNSIGNED_BYTE, GL_TRUE, Stride, offsetof(TextVertex, color)});
  }
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_SHADERS_TEXT_SHADER_H_
