#ifndef SRC_APP_INCLUDE_UINTA_SCENES_DEFERRED_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_DEFERRED_SCENE_H_

#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/gtc/constants.hpp>

#include "uinta/camera/camera_manager.h"
#include "uinta/debug/debug_scene_ui.h"
#include "uinta/deferred/deferred_renderer.h"
#include "uinta/engine/cursor_manager.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/mesh.h"
#include "uinta/scene/scene.h"
#include "uinta/scenes/axis_viewer.h"
#include "uinta/shader.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

namespace uinta {

/*! Demo for the deferred renderer: a floor, a 5x5 grid of cubes sweeping
 *  roughness (x) and metallic (z), an unlit emissive cube and a ring of
 *  orbiting colored point lights.
 *
 *  The root sits on the Simulation layer so its `render()` feeds the
 *  G-buffer. Children are Debug-layer only (ImGui + axis viewer); `GridScene`
 *  is deliberately absent because its single-output shader would corrupt
 *  RT1/RT2.
 */
class DeferredScene : public Scene {
 public:
  static constexpr size_t kPointLightCount = 12;
  static constexpr i32 kGridSize = 5;
  static constexpr f32 kGridSpacing = 2.0;

  explicit DeferredScene(Engine* engine) noexcept
      : Scene(engine, SceneLayer::Simulation),
        camera_(engine),
        cursor_(engine),
        renderer_(engine),
        gl_(engine->service<const OpenGLApi>()),
        vao_(gl_),
        vbo_(GL_ARRAY_BUFFER, 0, gl_) {
    // Unit cube centered on the origin; every object is an instance of it.
    auto mesh = Mesh::Cube();
    {
      VaoGuard vaoGuard(&vao_);
      VboGuard vboGuard(&vbo_);
      vbo_.bufferData(mesh.vertices().data(),
                      static_cast<GLsizeiptr>(mesh.vertices().size() * Vertex::ElementCount * sizeof(f32)),
                      GL_STATIC_DRAW);
      vao_.ebo(mesh.elements());
      ShaderGuard shaderGuard(renderer_.geometryShader());
      renderer_.linkAttributes(&vao_);
    }
    indexCount_ = static_cast<GLsizei>(mesh.elements().size());

    renderer_.background(glm::vec4(0.015, 0.018, 0.025, 1.0));
    renderer_.exposure(1.0);

    for (size_t i = 0; i < kPointLightCount; ++i) {
      const f32 hue = static_cast<f32>(i) / static_cast<f32>(kPointLightCount);
      renderer_.lights()->addPointLight(PointLight{
          .position = glm::vec3(0, 1, 0),
          .radius = 6.0,
          .color = hueToRgb(hue),
          .intensity = 6.0,
      });
    }
    updateLights();

    addScene<DebugSceneUi>();
    addScene<AxisViewerScene>();
  }

  ~DeferredScene() noexcept override { children().clear(); }

  void tick(time_t delta) noexcept override {
    runtime_ += delta;
    updateLights();
  }

  void preRender(time_t delta) noexcept override {
    camera_.update(delta);
    cursor_.update(delta);
    renderer_.beginFrame();
  }

  void render(time_t /*unused*/) noexcept override {
    if (!renderer_.frameActive()) {
      return;
    }

    ShaderGuard shaderGuard(renderer_.geometryShader());
    VaoGuard vaoGuard(&vao_);

    // Floor.
    drawCube(glm::vec3(0, -0.1, 0), glm::vec3(12.5, 0.3, 12.5),
             GBufferMaterial{.albedo = glm::vec3(0.55), .roughness = 0.85, .metallic = 0});

    // Roughness (x) / metallic (z) sweep.
    const f32 offset = (static_cast<f32>(kGridSize) - 1) * kGridSpacing * 0.5f;
    for (i32 x = 0; x < kGridSize; ++x) {
      for (i32 z = 0; z < kGridSize; ++z) {
        const f32 roughness = (static_cast<f32>(x) + 0.5f) / static_cast<f32>(kGridSize);
        const f32 metallic = static_cast<f32>(z) / static_cast<f32>(kGridSize - 1);
        const glm::vec3 albedo =
            hueToRgb(static_cast<f32>((x * kGridSize) + z) / static_cast<f32>(kGridSize * kGridSize)) * 0.6f +
            glm::vec3(0.3);
        drawCube(glm::vec3((static_cast<f32>(x) * kGridSpacing) - offset, 0.5,
                           (static_cast<f32>(z) * kGridSpacing) - offset),
                 glm::vec3(1), GBufferMaterial{.albedo = albedo, .roughness = roughness, .metallic = metallic});
      }
    }

    // Emissive, unlit cube hovering above the grid.
    const f32 bob = static_cast<f32>(std::sin(runtime_ * 1.5)) * 0.25f;
    drawCube(glm::vec3(0, 3.0 + bob, 0), glm::vec3(0.6), GBufferMaterial::Unlit(glm::vec3(1.0, 0.75, 0.3), 4.0),
             static_cast<f32>(runtime_) * 0.7f);

    // Small unlit markers at each point light.
    for (const auto& light : renderer_.lights()->pointLights()) {
      drawCube(light.position, glm::vec3(0.12), GBufferMaterial::Unlit(light.color, 3.0));
    }
  }

  void postRender(time_t /*unused*/) noexcept override {
    // Fallback for frames where no UI/Debug layer triggered a resolve.
    renderer_.resolve();
  }

 private:
  // Declaration order matters: services must exist before dependents look
  // them up (DeferredRenderer subscribes to CameraManager events).
  CameraManager camera_;
  CursorManager cursor_;
  DeferredRenderer renderer_;

  const OpenGLApi* gl_;
  Vao vao_;
  Vbo vbo_;
  GLsizei indexCount_ = 0;
  time_t runtime_ = 0;

  void drawCube(const glm::vec3& position, const glm::vec3& scale, const GBufferMaterial& material,
                f32 rotation = 0) noexcept {
    glm::mat4 model = glm::translate(glm::mat4(1), position);
    if (rotation != 0) {
      model = glm::rotate(model, rotation, glm::vec3(0, 1, 0));
    }
    model = glm::scale(model, scale);
    renderer_.model(model);
    renderer_.material(material);
    gl_->drawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
  }

  void updateLights() noexcept {
    auto* lights = renderer_.lights();
    const auto count = lights->pointLights().size();
    for (size_t i = 0; i < count; ++i) {
      const f32 phase = static_cast<f32>(i) / static_cast<f32>(count) * glm::two_pi<f32>();
      const f32 ring = 3.0f + (static_cast<f32>(i % 3) * 1.75f);
      const f32 speed = 0.35f + (static_cast<f32>(i % 4) * 0.1f);
      const f32 angle = phase + (static_cast<f32>(runtime_) * speed * ((i % 2 == 0) ? 1.0f : -1.0f));
      const f32 height = 1.4f + (0.4f * std::sin((static_cast<f32>(runtime_) * 1.3f) + phase));
      if (auto* light = lights->pointLight(i)) {
        light->position = glm::vec3(std::cos(angle) * ring, height, std::sin(angle) * ring);
      }
    }
  }

  static glm::vec3 hueToRgb(f32 hue) noexcept {
    const f32 h = hue * 6.0f;
    return glm::clamp(glm::vec3(std::abs(h - 3.0f) - 1.0f, 2.0f - std::abs(h - 2.0f), 2.0f - std::abs(h - 4.0f)),
                      glm::vec3(0), glm::vec3(1));
  }
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_DEFERRED_SCENE_H_
