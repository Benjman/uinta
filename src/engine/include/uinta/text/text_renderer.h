#ifndef SRC_ENGINE_INCLUDE_UINTA_TEXT_TEXT_RENDERER_H_
#define SRC_ENGINE_INCLUDE_UINTA_TEXT_TEXT_RENDERER_H_

#include <cstddef>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>
#include <vector>

#include "uinta/gl.h"
#include "uinta/shaders/text_shader.h"
#include "uinta/text/font.h"
#include "uinta/text/text_layout.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

namespace uinta {

// Collects text, then draws all of it at once. Consecutive text in the same font shares a draw call.
//
// For UI, flush with a projection that has its origin at the top left:
//   renderer.draw(font, layout, {50, 50});
//   renderer.flush(glm::ortho<f32>(0, width, height, 0, -1, 1));
//
// For text in the world, scale y by -1 in the transform, because layouts have +y down. Flush with projection * view.
class TextRenderer {
 public:
  explicit TextRenderer(const OpenGLApi* gl) noexcept;

  TextRenderer(const TextRenderer&) noexcept = delete;
  TextRenderer& operator=(const TextRenderer&) noexcept = delete;
  TextRenderer(TextRenderer&&) noexcept = delete;
  TextRenderer& operator=(TextRenderer&&) noexcept = delete;

  // `font` must outlive the next `flush()`. `layout` is copied.
  void draw(const Font* font, const TextLayout& layout, const glm::vec2& position,
            const glm::vec4& color = glm::vec4(1)) noexcept;
  void draw(const Font* font, const TextLayout& layout, const glm::mat4& transform,
            const glm::vec4& color = glm::vec4(1)) noexcept;

  // Draws everything collected since the last flush, in order. Enables blending and leaves depth writes off while doing
  // so. Depth testing is up to the caller.
  void flush(const glm::mat4& viewProjection) noexcept;

 private:
  struct Batch {
    const Font* font;
    size_t quadCount;
  };

  const OpenGLApi* gl_;
  TextShader shader_;
  Vao vao_;
  Vbo vbo_;
  std::vector<TextVertex> vertices_;
  std::vector<Batch> batches_;
  size_t indexedQuads_ = 0;  // How many quads the index buffer has room for.

  void upload() noexcept;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_TEXT_TEXT_RENDERER_H_
