#ifndef SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_RENDERER_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_RENDERER_H_

#include <functional>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float4.hpp>
#include <optional>
#include <utility>
#include <vector>

#include "uinta/deferred/deferred_guards.h"
#include "uinta/deferred/deferred_lights.h"
#include "uinta/deferred/deferred_shaders.h"
#include "uinta/deferred/gbuffer.h"
#include "uinta/engine/service_handle.h"
#include "uinta/fbo.h"
#include "uinta/gl.h"
#include "uinta/types.h"
#include "uinta/vao.h"

namespace uinta {

class Engine;

/*! Deferred rendering service: G-buffer geometry pass, fullscreen lighting
 *  pass, optional forward hooks and a composite/tonemap to a caller-chosen
 *  framebuffer. Entirely independent of `PostProcessor`.
 *
 *  Per frame:
 *    1. The owning scene calls `beginFrame()` from `preRender()` (after the
 *       engine's default-framebuffer clear). This binds and clears the
 *       geometry FBO and sets geometry-pass state.
 *    2. Simulation-layer scenes draw with `geometryShader()`. They must check
 *       `frameActive()` first and skip drawing when it is false (G-buffer
 *       incomplete), otherwise the 3-output shader writes to whatever
 *       framebuffer is bound.
 *    3. `resolve()` runs on the first `RenderLayerChange` to UI/Debug, or
 *       from the owning scene's `postRender()` as a fallback. It restores the
 *       pre-frame binding, runs lighting, forward hooks and the composite.
 *       It is idempotent per frame.
 *
 *  Caveat: `SceneSystem::render` iterates layers per *root* scene, so only a
 *  single root's Simulation layer feeds the G-buffer; geometry from a second
 *  root would be drawn after `resolve()`.
 *
 *  A custom `output()` FBO must match the G-buffer size; the composite viewport
 *  is the G-buffer size.
 */
class DeferredRenderer {
 public:
  /*! Runs under `ForwardPassGuard` (forward FBO bound, depth test on, depth
   *  writes off, alpha blending) between lighting and composite. */
  using ForwardHook = std::function<void(DeferredRenderer*)>;

  explicit DeferredRenderer(Engine* engine) noexcept;

  ~DeferredRenderer() noexcept = default;

  DeferredRenderer(const DeferredRenderer&) noexcept = delete;
  DeferredRenderer& operator=(const DeferredRenderer&) noexcept = delete;
  DeferredRenderer(DeferredRenderer&&) noexcept = delete;
  DeferredRenderer& operator=(DeferredRenderer&&) noexcept = delete;

  // --- Frame control --------------------------------------------------------

  /*! Bind + clear the geometry FBO. No-op when the G-buffer is incomplete or
   *  a frame is already active. */
  void beginFrame() noexcept;

  /*! Lighting, forward hooks and composite. No-op without an active frame. */
  void resolve() noexcept;

  /*! Reallocate the G-buffer. Aborts an active frame. */
  void resize(u32 width, u32 height) noexcept;

  [[nodiscard]] bool frameActive() const noexcept { return frameActive_; }

  // --- Geometry drawing (geometry shader must be bound) ---------------------

  [[nodiscard]] GBufferGeometryShader* geometryShader() noexcept { return &geometryShader_; }
  [[nodiscard]] const GBufferGeometryShader* geometryShader() const noexcept { return &geometryShader_; }

  void model(const glm::mat4& m) noexcept { geometryShader_.model = m; }

  void material(const GBufferMaterial& m) noexcept { geometryShader_.material(m); }

  void linkAttributes(const Vao* vao) const noexcept { geometryShader_.linkAttributes(vao); }

  // --- Lights and output settings -------------------------------------------

  [[nodiscard]] DeferredLights* lights() noexcept { return &lights_; }
  [[nodiscard]] const DeferredLights* lights() const noexcept { return &lights_; }

  /*! Composite destination. nullptr (default) = default framebuffer. */
  void output(const Fbo* fbo) noexcept { output_ = fbo; }
  [[nodiscard]] const Fbo* output() const noexcept { return output_; }

  /*! When disabled, `resolve()` stops after lighting + forward hooks and the
   *  caller consumes `hdrTexture()` directly. */
  void compositeEnabled(bool enabled) noexcept { compositeEnabled_ = enabled; }
  [[nodiscard]] bool compositeEnabled() const noexcept { return compositeEnabled_; }

  void view(DeferredViewMode mode) noexcept { composite_.view = mode; }
  [[nodiscard]] DeferredViewMode view() const noexcept { return composite_.view; }

  void tonemap(DeferredTonemap op) noexcept { composite_.tonemap = op; }
  [[nodiscard]] DeferredTonemap tonemap() const noexcept { return composite_.tonemap; }

  void exposure(f32 v) noexcept { composite_.exposure = v; }
  [[nodiscard]] f32 exposure() const noexcept { return composite_.exposure; }

  void gamma(f32 v) noexcept { composite_.gamma = v; }
  [[nodiscard]] f32 gamma() const noexcept { return composite_.gamma; }

  /*! Linear HDR color written where no geometry was drawn. */
  void background(const glm::vec4& color) noexcept { background_ = color; }
  [[nodiscard]] const glm::vec4& background() const noexcept { return background_; }

  [[nodiscard]] const DeferredCompositeSettings& compositeSettings() const noexcept { return composite_; }

  // --- Extension and access -------------------------------------------------

  void addForwardHook(ForwardHook hook) noexcept { forwardHooks_.push_back(std::move(hook)); }
  void clearForwardHooks() noexcept { forwardHooks_.clear(); }

  [[nodiscard]] const Texture* hdrTexture() const noexcept { return gbuffer_.hdr(); }
  [[nodiscard]] const GBuffer* gbuffer() const noexcept { return &gbuffer_; }

  /*! Populated automatically from `CameraManager` / `ViewportManager`;
   *  exposed for tests and non-standard cameras. */
  void viewMatrix(const glm::mat4& m) noexcept {
    view_ = m;
    viewDirty_ = true;
  }
  [[nodiscard]] const glm::mat4& viewMatrix() const noexcept { return view_; }

  void projectionMatrix(const glm::mat4& m) noexcept {
    projection_ = m;
    projectionDirty_ = true;
  }
  [[nodiscard]] const glm::mat4& projectionMatrix() const noexcept { return projection_; }

 private:
  ServiceHandle<DeferredRenderer> serviceHandle_;
  Engine* engine_;
  const OpenGLApi* gl_;

  GBuffer gbuffer_;
  Vao fullscreenVao_;
  GBufferGeometryShader geometryShader_;
  DeferredLightingShader lightingShader_;
  DeferredCompositeShader compositeShader_;
  DeferredLights lights_;

  std::optional<GBufferGeometryGuard> geometryGuard_;
  std::vector<ForwardHook> forwardHooks_;

  const Fbo* output_ = nullptr;
  bool compositeEnabled_ = true;
  bool frameActive_ = false;
  bool viewDirty_ = true;
  bool projectionDirty_ = true;
  DeferredCompositeSettings composite_;
  glm::vec4 background_ = glm::vec4(0, 0, 0, 1);
  glm::mat4 view_ = glm::mat4(1);
  glm::mat4 projection_ = glm::mat4(1);

  void lightingPass() noexcept;
  void forwardPass() noexcept;
  void compositePass() noexcept;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_RENDERER_H_
