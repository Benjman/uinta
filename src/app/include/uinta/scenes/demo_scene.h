#ifndef SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_

#include <absl/log/log.h>

#include <utility>

#include "uinta/debug/debug_scene.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/scene/scene.h"
#include "uinta/shader.h"
#include "uinta/uniform.h"

namespace uinta {

class DemoScene : public Scene {
 public:
  explicit DemoScene(Engine* engine) noexcept : Scene(engine), shader_(engine->service<const OpenGLApi>()) {
    auto clearColor = glm::vec3(0.62, 0.67, 0.75);
    engine->service<const OpenGLApi>()->clearColor(clearColor.r, clearColor.g, clearColor.b, 1.0);

    engine->dispatchers()->addListener<EngineEvent::ViewportSizeChange>([&](const auto& event) {
      ShaderGuard guard(&shader_);
      shader_.projection = glm::perspective<f32>(45, event.aspect(), 0.1, 4);
    });

    debugScene_ = addScene<DebugScene>();
  }

 private:
  struct DemoShader : Shader {
    explicit DemoShader(const OpenGLApi* gl) noexcept : Shader(LoadSources(), gl) {}

    UniformMatrix4fv projection = UniformMatrix4fv("uProjection", this);

   private:
    static ShaderSources LoadSources() noexcept {
      auto sources = LoadShaderSources({
          {GL_VERTEX_SHADER, "shader.vs.glsl"},
          {GL_FRAGMENT_SHADER, "shader.fs.glsl"},
      });
      if (!sources.ok()) {
        LOG(FATAL) << sources.status().message();
      }
      return std::move(sources).value();
    }
  } shader_;

  DebugScene* debugScene_ = nullptr;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_DEMO_SCENE_H_
