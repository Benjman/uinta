#ifndef SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_

#include "uinta/camera/projection.h"
#include "uinta/debug/debug_scene.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/scene/scene.h"
#include "uinta/scenes/texture_scene.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/viewport/viewport_manager.h"

namespace uinta {

class DemoScene : public Scene {
 public:
  explicit DemoScene(Engine* engine) noexcept : Scene(engine), basicShader_(engine) {
    auto clearColor = glm::vec3(0.62, 0.67, 0.75);
    engine->service<const OpenGLApi>()->clearColor(clearColor.r, clearColor.g, clearColor.b, 1.0);

    debugScene_ = addScene<DebugScene>();
    textureScene_ = addScene<TextureScene>();
  }

  void preRender(time_t delta) noexcept override { basicShader_.update(delta); }

  void render(time_t /*unused*/) noexcept override {
    ShaderGuard shaderGuard(basicShader_.shader());
    basicShader_.projection(projection_.matrix(engine()->service<ViewportManager>()->aspect()));
  }

 private:
  BasicShaderManager basicShader_;
  Projection projection_;

  DebugScene* debugScene_ = nullptr;
  TextureScene* textureScene_ = nullptr;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_
