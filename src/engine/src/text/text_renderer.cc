#include "uinta/text/text_renderer.h"

#include <array>
#include <bit>
#include <glm/ext/matrix_transform.hpp>
#include <glm/packing.hpp>

#include "uinta/shader.h"
#include "uinta/texture.h"
#include "uinta/types.h"

namespace uinta {

namespace {

constexpr size_t VerticesPerQuad = 4;

// Counterclockwise as seen by the reader, starting from the top left, so that face culling keeps the readable side.
constexpr std::array<u32, 6> QuadIndices = {0, 1, 2, 0, 2, 3};

}  // namespace

TextRenderer::TextRenderer(const OpenGLApi* gl) noexcept : gl_(gl), shader_(gl), vao_(gl), vbo_(gl) {
  VaoGuard vaoGuard(&vao_);
  VboGuard vboGuard(&vbo_);
  shader_.linkAttributes(&vao_);
}

void TextRenderer::draw(const Font* font, const TextLayout& layout, const glm::vec2& position,
                        const glm::vec4& color) noexcept {
  draw(font, layout, glm::translate(glm::mat4(1), glm::vec3(position, 0)), color);
}

void TextRenderer::draw(const Font* font, const TextLayout& layout, const glm::mat4& transform,
                        const glm::vec4& color) noexcept {
  if (layout.quads.empty()) {
    return;
  }
  if (batches_.empty() || batches_.back().font != font) {
    batches_.push_back({.font = font, .quadCount = 0});
  }
  batches_.back().quadCount += layout.quads.size();

  const auto packedColor = glm::packUnorm4x8(color);
  const auto addVertex = [&](f32 x, f32 y, f32 u, f32 v) {
    vertices_.push_back({.position = transform * glm::vec4(x, y, 0, 1), .uv = {u, v}, .color = packedColor});
  };
  for (const auto& [bounds, uv] : layout.quads) {
    addVertex(bounds.min.x, bounds.min.y, uv.min.x, uv.min.y);
    addVertex(bounds.min.x, bounds.max.y, uv.min.x, uv.max.y);
    addVertex(bounds.max.x, bounds.max.y, uv.max.x, uv.max.y);
    addVertex(bounds.max.x, bounds.min.y, uv.max.x, uv.min.y);
  }
}

void TextRenderer::flush(const glm::mat4& viewProjection) noexcept {
  if (batches_.empty()) {
    return;
  }

  VaoGuard vaoGuard(&vao_);
  upload();

  ShaderGuard shaderGuard(&shader_);
  BlendGuard blendGuard(gl_);
  // Neighboring quads overlap, so with depth writes the empty edge of one would hide part of the next.
  DepthMaskGuard depthMaskGuard(gl_, GL_FALSE);
  ActiveTextureGuard activeTextureGuard(gl_, GL_TEXTURE0);
  shader_.atlas = 0;
  shader_.viewProjection = viewProjection;

  size_t firstQuad = 0;
  for (const auto& [font, quadCount] : batches_) {
    TextureGuard textureGuard(&font->atlas());
    shader_.distanceRange = font->data().distanceRange();
    const auto offset = firstQuad * QuadIndices.size() * sizeof(u32);
    gl_->drawElements(GL_TRIANGLES, static_cast<GLsizei>(quadCount * QuadIndices.size()), GL_UNSIGNED_INT,
                      std::bit_cast<const void*>(offset));
    firstQuad += quadCount;
  }

  vertices_.clear();
  batches_.clear();
}

void TextRenderer::upload() noexcept {
  // Replacing the whole buffer, rather than writing into it, avoids waiting for the GPU to finish with the last one.
  VboGuard vboGuard(&vbo_);
  gl_->bufferData(vbo_.target(), static_cast<GLsizeiptr>(vertices_.size() * sizeof(TextVertex)), vertices_.data(),
                  GL_STREAM_DRAW);

  // Every quad is indexed the same way, so the indices only change when there are more quads than ever before.
  const auto quadCount = vertices_.size() / VerticesPerQuad;
  if (quadCount <= indexedQuads_) {
    return;
  }
  indexedQuads_ = std::bit_ceil(quadCount);
  std::vector<u32> indices;
  indices.reserve(indexedQuads_ * QuadIndices.size());
  for (size_t quad = 0; quad < indexedQuads_; ++quad) {
    for (const auto index : QuadIndices) {
      indices.push_back(static_cast<u32>(quad * VerticesPerQuad) + index);
    }
  }
  vao_.ebo(indices);
}

}  // namespace uinta
