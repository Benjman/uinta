#include "uinta/shaders/basic_shader.h"

#include <absl/log/log.h>

#include "uinta/camera/camera_events.h"
#include "uinta/camera/camera_manager.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/scene/scene.h"

namespace uinta {

BasicShaderManager::BasicShaderManager(Engine* engine) noexcept
    : serviceHandle_(engine, this), shader_(engine->service<const OpenGLApi>()) {
  if (auto* cameraManager = engine->service<CameraManager>(); cameraManager != nullptr) {
    cameraManager->addListener<CameraEvent::ProjectionMatrixUpdated>([this](const auto& event) {
      projection_ = event.projection;
      flags_.isProjectionDirty(true);
    });
  } else {
    LOG(WARNING) << "BasicShaderManager: no CameraManager is registered, so `projection()` must be set manually.";
  }
  ShaderGuard shaderGuard(&shader_);
  view(glm::mat4(1));
  projection(glm::mat4(1));
  model(glm::mat4(1));
}

}  // namespace uinta
