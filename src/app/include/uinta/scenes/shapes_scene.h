#ifndef SRC_APP_INCLUDE_UINTA_SCENES_SHAPES_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_SHAPES_SCENE_H_

#include <absl/log/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <span>
#include <vector>

#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/platform.h"
#include "uinta/scene/scene.h"
#include "uinta/shader.h"
#include "uinta/types.h"
#include "uinta/uniform.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"
#include "uinta/window.h"

namespace uinta {

// Draws a triangle, a square, and a circle from a single interleaved VBO.
class ShapesScene : public Scene {
 public:
  explicit ShapesScene(Engine* engine) noexcept
      : Scene(engine), shader_(engine), vao_(shader_.gl()), vbo_(shader_.gl()) {
    LOG(INFO) << "Shapes scene constructing...";
    shader_.gl()->clearColor(0.07f, 0.08f, 0.11f, 1.0f);

    constexpr glm::vec3 coral(1.00f, 0.42f, 0.42f);
    constexpr glm::vec3 amber(1.00f, 0.79f, 0.34f);
    constexpr glm::vec3 teal(0.18f, 0.80f, 0.74f);
    constexpr glm::vec3 violet(0.55f, 0.42f, 0.95f);

    std::vector<Vertex> vertices;
    shapes_ = {
        addPolygon(&vertices, 3, 0.48f, std::array{coral, amber, violet}, {.x = -1.05f, .spin = 0.4f}),
        addPolygon(&vertices, 4, 0.46f, std::array{teal, violet, coral, amber}, {.x = 0.0f, .spin = -0.3f}),
        addPolygon(&vertices, 96, 0.40f, std::array{teal, amber, coral, violet}, {.x = 1.05f, .spin = 0.5f}),
    };

    VaoGuard vag(&vao_);
    VboGuard vbg(&vbo_);
    vbo_.bufferData(vertices.data(), static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), GL_STATIC_DRAW);
    vao_.linkAttribute({
        .index = 0,
        .size = 2,
        .type = GL_FLOAT,
        .normalized = GL_FALSE,
        .stride = sizeof(Vertex),
        .offset = offsetof(Vertex, position),
    });
    vao_.linkAttribute({
        .index = 1,
        .size = 3,
        .type = GL_FLOAT,
        .normalized = GL_FALSE,
        .stride = sizeof(Vertex),
        .offset = offsetof(Vertex, color),
    });
    LOG(INFO) << "Shapes scene constructed";
  }

  ~ShapesScene() noexcept override { LOG(INFO) << "Shapes scene destructed"; }

  void render(time_t dt) noexcept override {
    runtime_ += dt;
    const auto t = static_cast<f32>(runtime_);
    ShaderGuard shaderGuard(&shader_);
    VaoGuard vaoGuard(&vao_);
    for (const auto& shape : shapes_) {
      // Phase the bobbing by position so it travels across the row as a wave.
      shader_.offset = glm::vec2(shape.motion.x, 0.06f * std::sin(1.5f * t - shape.motion.x));
      shader_.rotation = shape.motion.spin * t;
      shader_.gl()->drawArrays(GL_TRIANGLE_FAN, shape.first, shape.count);
    }
  }

 private:
  struct Vertex {
    glm::vec2 position;
    glm::vec3 color;
  };

  struct Motion {
    f32 x;
    f32 spin;  // Radians per second
  };

  struct Shape {
    GLint first;
    GLsizei count;
    Motion motion;
  };

  // Appends a regular polygon as a triangle fan, blending `colors` around its rim.
  static Shape addPolygon(std::vector<Vertex>* vertices, u32 sides, f32 radius, std::span<const glm::vec3> colors,
                          Motion motion) noexcept {
    const auto first = vertices->size();

    glm::vec3 average(0);
    for (const auto& color : colors) {
      average += color / static_cast<f32>(colors.size());
    }
    vertices->push_back({.position = glm::vec2(0), .color = average});

    // `<=` repeats the first rim vertex to close the fan.
    for (u32 i = 0; i <= sides; ++i) {
      const f32 turn = static_cast<f32>(i % sides) / static_cast<f32>(sides);
      const f32 angle = glm::half_pi<f32>() + turn * glm::two_pi<f32>();
      const f32 slot = turn * static_cast<f32>(colors.size());
      const auto from = static_cast<size_t>(slot);
      const auto color =
          glm::mix(colors[from % colors.size()], colors[(from + 1) % colors.size()], slot - static_cast<f32>(from));
      vertices->push_back({.position = radius * glm::vec2(std::cos(angle), std::sin(angle)), .color = color});
    }

    return {
        .first = static_cast<GLint>(first),
        .count = static_cast<GLsizei>(vertices->size() - first),
        .motion = motion,
    };
  }

  struct ShapesShader : Shader {
    explicit ShapesShader(Engine* engine) noexcept
        : Shader({{GL_VERTEX_SHADER, "shapes.vs.glsl"}, {GL_FRAGMENT_SHADER, "shapes.fs.glsl"}},
                 engine->service<const OpenGLApi>()) {
      // The first size event only arrives on a resize, so start from the window's current size.
      const auto* window = engine->service<Platform>()->window();
      updateProjection(static_cast<f32>(window->width()) / static_cast<f32>(window->height()));
      engine->dispatchers()->addListener<EngineEvent::ViewportSizeChange>(
          [this](const auto& event) { updateProjection(event.aspect()); });
    }

    void updateProjection(f32 aspect) noexcept {
      // Zoom out in narrow windows so that the whole row stays visible.
      constexpr f32 minHalfWidth = 1.6f;
      const f32 halfHeight = std::max(1.0f, minHalfWidth / aspect);
      const f32 halfWidth = halfHeight * aspect;
      ShaderGuard guard(this);
      projection = glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1.0f, 1.0f);
      LOG(INFO) << "Set projection matrix according to aspect ratio: " << aspect;
    }

    UniformMatrix4fv projection = UniformMatrix4fv("uProjection", this);
    Uniform2f offset = Uniform2f("uOffset", this);
    Uniform1f rotation = Uniform1f("uRotation", this);
  } shader_;
  Vao vao_;
  Vbo vbo_;
  std::array<Shape, 3> shapes_{};
  time_t runtime_ = 0;
};
}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_SHAPES_SCENE_H_
