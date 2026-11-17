#ifndef SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_GUARDS_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_GUARDS_H_

#include <array>
#include <span>

#include "uinta/deferred/gbuffer.h"
#include "uinta/gl.h"
#include "uinta/texture.h"
#include "uinta/types.h"

namespace uinta {

/*! Forces a capability to `enabled` and restores the previous state on
 *  destruction. Unlike `CapabilityGuard`, this can *disable* a capability.
 *  No GL calls are made when the state already matches. */
class CapabilityStateGuard {
 public:
  CapabilityStateGuard(GLenum capability, bool enabled, const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept
      : gl_(gl), capability_(capability), wasEnabled_(gl_->isEnabled(capability)), enabled_(enabled) {
    if (wasEnabled_ != enabled_) {
      set(enabled_);
    }
  }

  ~CapabilityStateGuard() noexcept {
    if (wasEnabled_ != enabled_) {
      set(wasEnabled_);
    }
  }

  CapabilityStateGuard(const CapabilityStateGuard&) noexcept = delete;
  CapabilityStateGuard& operator=(const CapabilityStateGuard&) noexcept = delete;
  CapabilityStateGuard(CapabilityStateGuard&&) noexcept = delete;
  CapabilityStateGuard& operator=(CapabilityStateGuard&&) noexcept = delete;

 private:
  const OpenGLApi* gl_;
  const GLenum capability_;
  const bool wasEnabled_;
  const bool enabled_;

  void set(bool enabled) const noexcept {
    if (enabled) {
      gl_->enable(capability_);
    } else {
      gl_->disable(capability_);
    }
  }
};

/*! Sets `glCullFace` and restores the previous mode. Only touches GL when the
 *  mode differs. Does not enable `GL_CULL_FACE`; pair with
 *  `CapabilityStateGuard`. */
class CullFaceModeGuard {
 public:
  explicit CullFaceModeGuard(GLenum mode, const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept
      : gl_(gl), mode_(mode) {
    GLint prev = GL_BACK;
    gl_->getIntegerv(GL_CULL_FACE_MODE, &prev);
    prev_ = static_cast<GLenum>(prev);
    if (prev_ != mode_) {
      gl_->cullFace(mode_);
    }
  }

  ~CullFaceModeGuard() noexcept {
    if (prev_ != mode_) {
      gl_->cullFace(prev_);
    }
  }

  CullFaceModeGuard(const CullFaceModeGuard&) noexcept = delete;
  CullFaceModeGuard& operator=(const CullFaceModeGuard&) noexcept = delete;
  CullFaceModeGuard(CullFaceModeGuard&&) noexcept = delete;
  CullFaceModeGuard& operator=(CullFaceModeGuard&&) noexcept = delete;

 private:
  const OpenGLApi* gl_;
  const GLenum mode_;
  GLenum prev_ = GL_BACK;
};

/*! Sets `glBlendFunc(sfactor, dfactor)` and restores the previous separate
 *  RGB/alpha factors. Does not enable `GL_BLEND`; pair with
 *  `CapabilityStateGuard`. */
class BlendFuncGuard {
 public:
  BlendFuncGuard(GLenum sfactor, GLenum dfactor, const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept : gl_(gl) {
    gl_->getIntegerv(GL_BLEND_SRC_RGB, &prevSrcRgb_);
    gl_->getIntegerv(GL_BLEND_DST_RGB, &prevDstRgb_);
    gl_->getIntegerv(GL_BLEND_SRC_ALPHA, &prevSrcAlpha_);
    gl_->getIntegerv(GL_BLEND_DST_ALPHA, &prevDstAlpha_);
    gl_->blendFunc(sfactor, dfactor);
  }

  ~BlendFuncGuard() noexcept {
    gl_->blendFuncSeparate(static_cast<GLenum>(prevSrcRgb_), static_cast<GLenum>(prevDstRgb_),
                           static_cast<GLenum>(prevSrcAlpha_), static_cast<GLenum>(prevDstAlpha_));
  }

  BlendFuncGuard(const BlendFuncGuard&) noexcept = delete;
  BlendFuncGuard& operator=(const BlendFuncGuard&) noexcept = delete;
  BlendFuncGuard(BlendFuncGuard&&) noexcept = delete;
  BlendFuncGuard& operator=(BlendFuncGuard&&) noexcept = delete;

 private:
  const OpenGLApi* gl_;
  GLint prevSrcRgb_ = GL_ONE;
  GLint prevDstRgb_ = GL_ZERO;
  GLint prevSrcAlpha_ = GL_ONE;
  GLint prevDstAlpha_ = GL_ZERO;
};

/*! Binds a framebuffer by raw id (0 = default framebuffer) and sets the
 *  viewport to `width` x `height`. Restores the previous draw / read
 *  bindings and viewport on destruction. Unlike `FboGuard`, the previous
 *  binding is restored rather than reset to 0. */
class FramebufferBindingGuard {
 public:
  FramebufferBindingGuard(GLuint fbo, u32 width, u32 height, const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept
      : gl_(gl) {
    gl_->getIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw_);
    gl_->getIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevRead_);
    gl_->getIntegerv(GL_VIEWPORT, prevViewport_.data());
    gl_->bindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl_->viewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
  }

  ~FramebufferBindingGuard() noexcept {
    if (prevDraw_ == prevRead_) {
      gl_->bindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevDraw_));
    } else {
      gl_->bindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(prevDraw_));
      gl_->bindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(prevRead_));
    }
    gl_->viewport(prevViewport_[0], prevViewport_[1], prevViewport_[2], prevViewport_[3]);
  }

  FramebufferBindingGuard(const FramebufferBindingGuard&) noexcept = delete;
  FramebufferBindingGuard& operator=(const FramebufferBindingGuard&) noexcept = delete;
  FramebufferBindingGuard(FramebufferBindingGuard&&) noexcept = delete;
  FramebufferBindingGuard& operator=(FramebufferBindingGuard&&) noexcept = delete;

 private:
  const OpenGLApi* gl_;
  GLint prevDraw_ = 0;
  GLint prevRead_ = 0;
  std::array<GLint, 4> prevViewport_ = {0, 0, 0, 0};
};

/*! Baseline state for fullscreen-triangle passes: depth test, depth writes,
 *  blending, face culling, stencil test and sRGB framebuffer conversion are
 *  all turned off. Restored in reverse order. */
class FullscreenPassGuard {
 public:
  explicit FullscreenPassGuard(const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept
      : depthTest_(GL_DEPTH_TEST, false, gl),
        depthMask_(GL_FALSE, gl),
        blend_(GL_BLEND, false, gl),
        cull_(GL_CULL_FACE, false, gl),
        stencil_(GL_STENCIL_TEST, false, gl),
        srgb_(GL_FRAMEBUFFER_SRGB, false, gl) {}

  FullscreenPassGuard(const FullscreenPassGuard&) noexcept = delete;
  FullscreenPassGuard& operator=(const FullscreenPassGuard&) noexcept = delete;
  FullscreenPassGuard(FullscreenPassGuard&&) noexcept = delete;
  FullscreenPassGuard& operator=(FullscreenPassGuard&&) noexcept = delete;

 private:
  CapabilityStateGuard depthTest_;
  DepthMaskGuard depthMask_;
  CapabilityStateGuard blend_;
  CapabilityStateGuard cull_;
  CapabilityStateGuard stencil_;
  CapabilityStateGuard srgb_;
};

/*! Binds the G-buffer geometry FBO and sets up geometry-pass state:
 *
 *    1. bind the geometry FBO and set the viewport,
 *    2. depth test on, depth writes on (required *before* clearing, since
 *       `glClearBuffer*` respects the depth mask),
 *    3. blending off, back-face culling on, sRGB conversion off (albedo is
 *       written already sRGB-encoded),
 *    4. clear (optional).
 *
 *  Everything is restored in reverse order on destruction. */
class GBufferGeometryGuard {
 public:
  explicit GBufferGeometryGuard(const GBuffer* gbuffer, bool clear = true) noexcept
      : binding_(gbuffer->geometryFbo()->id(), gbuffer->width(), gbuffer->height(), gbuffer->gl()),
        depthTest_(GL_DEPTH_TEST, true, gbuffer->gl()),
        depthMask_(GL_TRUE, gbuffer->gl()),
        blend_(GL_BLEND, false, gbuffer->gl()),
        cull_(GL_CULL_FACE, true, gbuffer->gl()),
        cullMode_(GL_BACK, gbuffer->gl()),
        srgb_(GL_FRAMEBUFFER_SRGB, false, gbuffer->gl()) {
    if (clear) {
      gbuffer->clearGeometry();
    }
  }

  GBufferGeometryGuard(const GBufferGeometryGuard&) noexcept = delete;
  GBufferGeometryGuard& operator=(const GBufferGeometryGuard&) noexcept = delete;
  GBufferGeometryGuard(GBufferGeometryGuard&&) noexcept = delete;
  GBufferGeometryGuard& operator=(GBufferGeometryGuard&&) noexcept = delete;

 private:
  FramebufferBindingGuard binding_;
  CapabilityStateGuard depthTest_;
  DepthMaskGuard depthMask_;
  CapabilityStateGuard blend_;
  CapabilityStateGuard cull_;
  CullFaceModeGuard cullMode_;
  CapabilityStateGuard srgb_;
};

/*! Forward-pass baseline over the G-buffer: binds `forwardFbo()` (HDR +
 *  shared depth-stencil), depth test on with writes *off* (the G-buffer depth
 *  is read-only here), alpha blending on, back-face culling on, stencil off.
 *  Hooks may change state further; everything is restored in reverse order. */
class ForwardPassGuard {
 public:
  explicit ForwardPassGuard(const GBuffer* gbuffer) noexcept
      : binding_(gbuffer->forwardFbo()->id(), gbuffer->width(), gbuffer->height(), gbuffer->gl()),
        depthTest_(GL_DEPTH_TEST, true, gbuffer->gl()),
        depthMask_(GL_FALSE, gbuffer->gl()),
        blend_(GL_BLEND, true, gbuffer->gl()),
        blendFunc_(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, gbuffer->gl()),
        cull_(GL_CULL_FACE, true, gbuffer->gl()),
        cullMode_(GL_BACK, gbuffer->gl()),
        stencil_(GL_STENCIL_TEST, false, gbuffer->gl()) {}

  ForwardPassGuard(const ForwardPassGuard&) noexcept = delete;
  ForwardPassGuard& operator=(const ForwardPassGuard&) noexcept = delete;
  ForwardPassGuard(ForwardPassGuard&&) noexcept = delete;
  ForwardPassGuard& operator=(ForwardPassGuard&&) noexcept = delete;

 private:
  FramebufferBindingGuard binding_;
  CapabilityStateGuard depthTest_;
  DepthMaskGuard depthMask_;
  CapabilityStateGuard blend_;
  BlendFuncGuard blendFunc_;
  CapabilityStateGuard cull_;
  CullFaceModeGuard cullMode_;
  CapabilityStateGuard stencil_;
};

/*! A texture to bind on a given texture unit (0-based, not `GL_TEXTUREn`). */
struct TextureUnitBinding {
  GLuint unit = 0;
  const Texture* texture = nullptr;
};

/*! Binds textures across several units. On destruction unbinds them in
 *  reverse order and restores the previously active texture unit. Null
 *  textures are skipped. */
class GBufferTextureGuard {
 public:
  static constexpr size_t kMaxBindings = 8;

  explicit GBufferTextureGuard(std::span<const TextureUnitBinding> bindings,
                               const OpenGLApi* gl = OpenGLApiImpl::Instance()) noexcept
      : gl_(gl) {
    GLint prev = GL_TEXTURE0;
    gl_->getIntegerv(GL_ACTIVE_TEXTURE, &prev);
    prevUnit_ = static_cast<GLenum>(prev);
    for (const auto& binding : bindings) {
      if (binding.texture == nullptr || count_ >= kMaxBindings) {
        continue;
      }
      bindings_.at(count_++) = binding;
      gl_->activeTexture(GL_TEXTURE0 + binding.unit);
      gl_->bindTexture(binding.texture->target(), binding.texture->id());
    }
  }

  ~GBufferTextureGuard() noexcept {
    for (size_t i = count_; i > 0; --i) {
      const auto& binding = bindings_.at(i - 1);
      gl_->activeTexture(GL_TEXTURE0 + binding.unit);
      gl_->bindTexture(binding.texture->target(), 0);
    }
    gl_->activeTexture(prevUnit_);
  }

  GBufferTextureGuard(const GBufferTextureGuard&) noexcept = delete;
  GBufferTextureGuard& operator=(const GBufferTextureGuard&) noexcept = delete;
  GBufferTextureGuard(GBufferTextureGuard&&) noexcept = delete;
  GBufferTextureGuard& operator=(GBufferTextureGuard&&) noexcept = delete;

 private:
  const OpenGLApi* gl_;
  GLenum prevUnit_ = GL_TEXTURE0;
  std::array<TextureUnitBinding, kMaxBindings> bindings_{};
  size_t count_ = 0;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_GUARDS_H_
