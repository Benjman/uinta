#include "uinta/shaders/basic_shader.h"

#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/scene/scene.h"

namespace uinta {

BasicShaderManager::BasicShaderManager(Engine* engine) noexcept
    : serviceHandle_(engine, this), shader_(engine->service<const OpenGLApi>()) {
  ShaderGuard shaderGuard(&shader_);
  view(glm::mat4(1));
  projection(glm::mat4(1));
  model(glm::mat4(1));
}

}  // namespace uinta
