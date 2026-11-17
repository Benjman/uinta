#include "uinta/deferred/deferred_renderer.h"

#include <algorithm>
#include <array>
#include <glm/matrix.hpp>

#include "uinta/camera/camera_manager.h"
#include "uinta/engine/engine.h"
#include "uinta/engine/engine_events.h"
#include "uinta/viewport/viewport_manager.h"

namespace uinta {

namespace {

u32 initialWidth(Engine* engine) noexcept {
  if (auto* platform = engine->service<Platform>(); platform != nullptr && platform->window() != nullptr) {
    return platform->window()->width();
  }
  return 0;
}

u32 initialHeight(Engine* engine) noexcept {
  if (auto* platform = engine->service<Platform>(); platform != nullptr && platform->window() != nullptr) {
    return platform->window()->height();
  }
  return 0;
}

}  // namespace

DeferredRenderer::DeferredRenderer(Engine* engine) noexcept
    : serviceHandle_(engine, this),
      engine_(engine),
      gl_(engine->service<const OpenGLApi>()),
      gbuffer_(initialWidth(engine), initialHeight(engine), gl_),
      fullscreenVao_(gl_),
      geometryShader_(gl_),
      lightingShader_(gl_),
      compositeShader_(gl_) {
  if (auto* cm = engine_->service<CameraManager>()) {
    const auto& projection = cm->camera()->projection();
    composite_.near = projection.near;
    composite_.far = projection.far;
    if (const auto* vp = engine_->service<ViewportManager>(); vp != nullptr && vp->aspect() != 0) {
      projectionMatrix(projection.matrix(vp->aspect()));
    }

    cm->addListener<CameraEvent::ProjectionMatrixUpdated>([this](const ProjectionMatrixUpdateEvent& e) {
      projectionMatrix(e.projection);
      composite_.near = e.camera->projection().near;
      composite_.far = e.camera->projection().far;
    });
    cm->addListener<CameraEvent::ViewMatrixUpdated>([this](const ViewMatrixUpdateEvent& e) { viewMatrix(e.view); });
  }

  engine_->dispatchers()->addListener<EngineEvent::ViewportSizeChange>(
      [this](const ViewportSizeChange& e) { resize(e.width, e.height); });

  engine_->dispatchers()->addListener<EngineEvent::SimulationRendered>(
      [this](const SimulationRendered& /*unused*/) { resolve(); });
}

void DeferredRenderer::resize(u32 width, u32 height) noexcept {
  if (frameActive_) {
    geometryGuard_.reset();
    frameActive_ = false;
  }
  gbuffer_.resize(width, height);
}

void DeferredRenderer::beginFrame() noexcept {
  if (frameActive_ || !gbuffer_.isComplete()) {
    return;
  }

  geometryGuard_.emplace(&gbuffer_);

  if (viewDirty_ || projectionDirty_) {
    ShaderGuard shaderGuard(&geometryShader_);
    if (viewDirty_) {
      geometryShader_.view = view_;
      viewDirty_ = false;
    }
    if (projectionDirty_) {
      geometryShader_.projection = projection_;
      projectionDirty_ = false;
    }
  }

  frameActive_ = true;
}

void DeferredRenderer::resolve() noexcept {
  if (!frameActive_) {
    return;
  }

  // Restore the pre-frame framebuffer binding, viewport and state.
  geometryGuard_.reset();

  lightingPass();
  if (!forwardHooks_.empty()) {
    forwardPass();
  }
  if (compositeEnabled_) {
    compositePass();
  }

  frameActive_ = false;
}

void DeferredRenderer::lightingPass() noexcept {
  FullscreenPassGuard stateGuard(gl_);
  FramebufferBindingGuard fboGuard(gbuffer_.lightingFbo()->id(), gbuffer_.width(), gbuffer_.height(), gl_);
  gbuffer_.clearLighting(background_);

  const std::array<TextureUnitBinding, 4> textures = {{
      {DeferredLightingShader::Units::AlbedoAo, gbuffer_.attachment(GBufferAttachment::AlbedoAo)},
      {DeferredLightingShader::Units::Normal, gbuffer_.attachment(GBufferAttachment::Normal)},
      {DeferredLightingShader::Units::Material, gbuffer_.attachment(GBufferAttachment::Material)},
      {DeferredLightingShader::Units::Depth, gbuffer_.depthStencil()},
  }};
  GBufferTextureGuard textureGuard(textures, gl_);
  ShaderGuard shaderGuard(&lightingShader_);
  VaoGuard vaoGuard(&fullscreenVao_);

  const glm::mat4 invView = glm::inverse(view_);
  lightingShader_.frame(glm::inverse(projection_ * view_), glm::vec3(invView[3]));
  if (lights_.isDirty()) {
    lightingShader_.lights(lights_);
    lights_.markClean();
  }

  gl_->drawArrays(GL_TRIANGLES, 0, 3);
}

void DeferredRenderer::forwardPass() noexcept {
  ForwardPassGuard guard(&gbuffer_);
  for (auto& hook : forwardHooks_) {
    hook(this);
  }
}

void DeferredRenderer::compositePass() noexcept {
  FullscreenPassGuard stateGuard(gl_);
  FramebufferBindingGuard fboGuard((output_ != nullptr) ? output_->id() : 0, gbuffer_.width(), gbuffer_.height(), gl_);

  const std::array<TextureUnitBinding, 5> textures = {{
      {DeferredCompositeShader::Units::Hdr, gbuffer_.hdr()},
      {DeferredCompositeShader::Units::AlbedoAo, gbuffer_.attachment(GBufferAttachment::AlbedoAo)},
      {DeferredCompositeShader::Units::Normal, gbuffer_.attachment(GBufferAttachment::Normal)},
      {DeferredCompositeShader::Units::Material, gbuffer_.attachment(GBufferAttachment::Material)},
      {DeferredCompositeShader::Units::Depth, gbuffer_.depthStencil()},
  }};
  GBufferTextureGuard textureGuard(textures, gl_);
  ShaderGuard shaderGuard(&compositeShader_);
  VaoGuard vaoGuard(&fullscreenVao_);

  compositeShader_.settings(composite_);

  gl_->drawArrays(GL_TRIANGLES, 0, 3);
}

}  // namespace uinta
