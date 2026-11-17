#ifndef SRC_ENGINE_INCLUDE_UINTA_DEFERRED_GBUFFER_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEFERRED_GBUFFER_H_

#include <array>
#include <glm/ext/vector_float4.hpp>
#include <memory>

#include "uinta/fbo.h"
#include "uinta/gl.h"
#include "uinta/texture.h"
#include "uinta/types.h"

namespace uinta {

/*! Color attachment slots of the geometry FBO. The numeric value is the
 *  `GL_COLOR_ATTACHMENTn` index and the fragment shader output location. */
enum class GBufferAttachment : u8 {
  AlbedoAo = 0,
  Normal = 1,
  Material = 2,
};

inline constexpr u32 GBufferColorAttachmentCount = 3;

/*! Owns the G-buffer textures and the three framebuffers built from them:
 *
 *    * geometry: RT0..RT2 + depth-stencil. Written by the geometry pass.
 *    * lighting: HDR only. Written by the fullscreen lighting pass, which
 *      samples the depth texture, so depth must not be attached here.
 *    * forward:  HDR + the shared depth-stencil. Used by forward hooks
 *      (transparents, debug geometry) that depth-test against the G-buffer.
 *
 *  `Texture::resize` regenerates the GL id for immutable storage, which
 *  would leave FBO attachments stale, so a resize rebuilds every texture and
 *  FBO together.
 */
class GBuffer {
 public:
  GBuffer(u32 width, u32 height, const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept;

  ~GBuffer() noexcept = default;

  GBuffer(const GBuffer&) noexcept = delete;
  GBuffer& operator=(const GBuffer&) noexcept = delete;
  GBuffer(GBuffer&&) noexcept = delete;
  GBuffer& operator=(GBuffer&&) noexcept = delete;

  /*! Reallocate every attachment at the new size. A no-op at the current
   *  size; allocation is deferred (and existing objects released) when either
   *  dimension is zero. */
  void resize(u32 width, u32 height) noexcept;

  /*! Clear RT0..RT2 and depth-stencil of the *currently bound* framebuffer,
   *  which must be `geometryFbo()`. Uses `glClearBuffer*`, so it ignores the
   *  global clear color but respects the depth write mask. */
  void clearGeometry() const noexcept;

  /*! Clear the HDR attachment of the *currently bound* framebuffer, which
   *  must be `lightingFbo()`, to `background`. */
  void clearLighting(const glm::vec4& background) const noexcept;

  [[nodiscard]] bool isAllocated() const noexcept { return geometryFbo_ != nullptr; }

  /*! Cached result of the completeness check made at allocation time. */
  [[nodiscard]] bool isComplete() const noexcept { return complete_; }

  [[nodiscard]] u32 width() const noexcept { return width_; }
  [[nodiscard]] u32 height() const noexcept { return height_; }

  [[nodiscard]] const Texture* attachment(GBufferAttachment slot) const noexcept {
    return colors_.at(static_cast<size_t>(slot)).get();
  }
  [[nodiscard]] const Texture* depthStencil() const noexcept { return depthStencil_.get(); }
  [[nodiscard]] const Texture* hdr() const noexcept { return hdr_.get(); }

  [[nodiscard]] const Fbo* geometryFbo() const noexcept { return geometryFbo_.get(); }
  [[nodiscard]] const Fbo* lightingFbo() const noexcept { return lightingFbo_.get(); }
  [[nodiscard]] const Fbo* forwardFbo() const noexcept { return forwardFbo_.get(); }

  [[nodiscard]] const OpenGLApi* gl() const noexcept { return gl_; }

 private:
  const OpenGLApi* gl_;
  u32 width_ = 0;
  u32 height_ = 0;
  bool complete_ = false;

  std::array<std::unique_ptr<Texture>, GBufferColorAttachmentCount> colors_;
  std::unique_ptr<Texture> depthStencil_;
  std::unique_ptr<Texture> hdr_;

  std::unique_ptr<Fbo> geometryFbo_;
  std::unique_ptr<Fbo> lightingFbo_;
  std::unique_ptr<Fbo> forwardFbo_;

  void allocate() noexcept;
  void release() noexcept;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEFERRED_GBUFFER_H_
