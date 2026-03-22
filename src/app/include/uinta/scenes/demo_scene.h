#ifndef SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_

#include <algorithm>
#include <cmath>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include "uinta/camera/projection.h"
#include "uinta/debug/debug_scene.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/math/direction.h"
#include "uinta/scene/scene.h"
#include "uinta/scenes/manifold_scene.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/viewport/viewport_manager.h"

namespace uinta {

class DemoScene : public Scene {
 public:
  explicit DemoScene(Engine* engine) noexcept : Scene(engine), basicShader_(engine) {
    auto clearColor = glm::vec3(0.62, 0.67, 0.75);
    engine->service<const OpenGLApi>()->clearColor(clearColor.r, clearColor.g, clearColor.b, 1.0);

    debugScene_ = addScene<DebugScene>();
    manifoldScene_ = addScene<ManifoldScene>();
  }

  void preRender(time_t delta) noexcept override { basicShader_.update(delta); }

  void render(time_t delta) noexcept override {
    runtime_ += static_cast<f32>(delta);

    // Back away until the scene fits the narrower side of the viewport.
    const auto* viewport = engine()->service<ViewportManager>();
    const f32 halfHeight = std::tan(glm::radians(projection_.fov) / 2);
    const f32 halfAngle = std::atan(halfHeight * std::min(viewport->aspect(), 1.0f));
    const f32 distance = ManifoldScene::Radius * 1.25f / std::sin(halfAngle);

    const f32 orbit = runtime_ * 0.25f;
    const f32 pitch = 0.35f + 0.2f * std::sin(runtime_ * 0.4f);
    const glm::vec3 eye(std::sin(orbit) * std::cos(pitch), std::sin(pitch), std::cos(orbit) * std::cos(pitch));

    ShaderGuard shaderGuard(basicShader_.shader());
    basicShader_.projection(projection_.matrix(viewport->aspect()));
    basicShader_.view(glm::lookAt(eye * distance, glm::vec3(0), WorldUp));
  }

 private:
  BasicShaderManager basicShader_;
  Projection projection_;

  DebugScene* debugScene_ = nullptr;
  ManifoldScene* manifoldScene_ = nullptr;

  f32 runtime_ = 0;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_
