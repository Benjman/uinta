#ifndef SRC_APP_INCLUDE_UINTA_SCENES_CAMERA_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_CAMERA_SCENE_H_

#include <manifold/manifold.h>

#include <array>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

#include "uinta/color.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/manifold_mesh.h"
#include "uinta/math/defs.h"
#include "uinta/mesh.h"
#include "uinta/scene/scene.h"
#include "uinta/shader.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

namespace uinta {

// A sculpture garden to move the camera around. Everything stands still, so any motion on screen is the camera's.
//
// The checkered floor shows tilt and height, the two rings give parallax, and the colors and archway show which way the
// camera is facing. The space above the plinth, around the origin, is left clear for a centerpiece.
class CameraScene : public Scene {
 public:
  explicit CameraScene(Scene* parent) noexcept
      : Scene(parent),
        gl_(engine()->service<const OpenGLApi>()),
        vao_(gl_),
        vbo_(gl_),
        bsm_(engine()->service<BasicShaderManager>()) {
    auto mesh = createGarden();

    VboGuard vbg(&vbo_);
    vbo_.bufferData(mesh.vertices().data(),
                    static_cast<GLsizeiptr>(mesh.vertices().size() * Vertex::ElementCount * sizeof(f32)),
                    GL_STATIC_DRAW);

    VaoGuard vg(&vao_);
    vao_.ebo(mesh.elements());

    indexCount_ = static_cast<GLsizei>(mesh.elements().size());

    ShaderGuard sg(bsm_->shader());
    bsm_->linkAttributes(&vao_);
  }

  void render(time_t /*unused*/) noexcept override {
    ShaderGuard sg(bsm_->shader());
    CullFaceGuard cfg(gl_);
    DepthTestGuard dtg(gl_);
    VaoGuard vg(&vao_);

    bsm_->drawElements(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr);
  }

 private:
  using Manifold = manifold::Manifold;

  static constexpr f32 FloorHeight = -2.4f;
  static constexpr f64 SharpAngle = 25;  // Degrees

  static Mesh createGarden() noexcept {
    const glm::vec3 stone(0.62f, 0.62f, 0.66f);
    Mesh garden;
    addFloor(&garden);
    add(&garden, createPlinth(), glm::vec3(0), stone);

    // The archway stands in for the first pillar, marking north (-Z).
    constexpr i32 pillarCount = 12;
    constexpr f32 pillarRadius = 5.4f;
    add(&garden, createArchway(), onRing(0, pillarRadius), glm::vec3(0.86f, 0.84f, 0.80f));
    constexpr std::array<f64, 4> heights = {1.8, 3.0, 2.3, 3.6};
    for (i32 i = 1; i < pillarCount; ++i) {
      const f32 turn = static_cast<f32>(i) / pillarCount;
      add(&garden, createPillar(heights.at(i % heights.size())), onRing(turn, pillarRadius), wheelColor(turn));
    }

    constexpr i32 bollardCount = 8;
    for (i32 i = 0; i < bollardCount; ++i) {
      const f32 turn = (static_cast<f32>(i) + 0.5f) / bollardCount;
      add(&garden, createBollard(), onRing(turn, 3.0f), stone);
    }
    return garden;
  }

  static void addFloor(Mesh* garden) noexcept {
    constexpr i32 extent = 7;
    constexpr f32 thickness = 0.2f;
    auto nextVertex = static_cast<idx_t>(garden->verticesc().size());
    for (i32 x = -extent; x <= extent; ++x) {
      for (i32 z = -extent; z <= extent; ++z) {
        if (x * x + z * z > extent * extent) {
          continue;
        }
        const glm::vec3 center(x, FloorHeight - thickness / 2, z);
        const auto transform = glm::translate(glm::mat4(1), center);
        auto tile = Mesh::Cube(&nextVertex, glm::scale(transform, glm::vec3(1, thickness, 1)));
        tile.color((x + z) % 2 == 0 ? glm::vec3(0.34f, 0.38f, 0.46f) : glm::vec3(0.46f, 0.51f, 0.60f));
        garden->merge(tile);
      }
    }
  }

  // Adds `solid` to the garden with its base standing on the floor at `position`.
  static void add(Mesh* garden, const Manifold& solid, const glm::vec3& position, const glm::vec3& color) noexcept {
    auto mesh = ToMesh(solid.Translate({position.x, FloorHeight, position.z}), SharpAngle);
    mesh.color(color);
    const auto firstVertex = static_cast<idx_t>(garden->verticesc().size());
    for (auto& element : mesh.elements()) {
      element += firstVertex;
    }
    garden->merge(mesh);
  }

  // A point on a circle around the origin. Turns run clockwise from north when seen from above.
  static glm::vec3 onRing(f32 turn, f32 radius) noexcept {
    const f32 angle = turn * 2.0f * PI;
    return {radius * std::sin(angle), 0, -radius * std::cos(angle)};
  }

  static glm::vec3 wheelColor(f32 turn) noexcept {
    constexpr std::array<color::Color, 6> wheel = {
        color::Red400, color::Orange400, color::Amber400, color::Teal400, color::LightBlue400, color::DeepPurple400,
    };
    const f32 slot = turn * static_cast<f32>(wheel.size());
    const auto from = static_cast<size_t>(slot);
    return glm::mix(glm::vec3(wheel.at(from % wheel.size())), glm::vec3(wheel.at((from + 1) % wheel.size())),
                    slot - static_cast<f32>(from));
  }

  // Manifold builds cylinders along +Z, so stand them up along +Y.
  static Manifold column(f64 height, f64 bottomRadius, f64 topRadius, i32 segments = 64) noexcept {
    return Manifold::Cylinder(height, bottomRadius, topRadius, segments).Rotate(-90, 0, 0);
  }

  static Manifold createPlinth() noexcept {
    return column(0.15, 1.3, 1.3) + column(0.3, 1.0, 1.0) + column(0.45, 0.7, 0.7);
  }

  static Manifold createPillar(f64 height) noexcept {
    constexpr i32 fluteCount = 12;
    auto shaft = column(height, 0.32, 0.28);
    for (i32 i = 0; i < fluteCount; ++i) {
      shaft -= column(height, 0.06, 0.06, 16).Translate({0.33, 0, 0}).Rotate(0, 360.0 * i / fluteCount, 0);
    }
    const auto slab = Manifold::Cube({0.86, 0.16, 0.86}, true);
    return shaft + slab.Translate({0, 0.08, 0}) + slab.Translate({0, height, 0});
  }

  static Manifold createArchway() noexcept {
    const auto wall = Manifold::Cube({2.6, 3.8, 0.7}, true).Translate({0, 1.9, 0});
    const auto doorway =
        Manifold::Cube({1.5, 4.4, 2}, true) + Manifold::Cylinder(2, 0.75, 0.75, 64, true).Translate({0, 2.2, 0});
    const auto lintel = Manifold::Cube({3.0, 0.25, 0.95}, true).Translate({0, 3.8, 0});
    return wall - doorway + lintel;
  }

  static Manifold createBollard() noexcept {
    return column(0.5, 0.16, 0.13, 32) + Manifold::Sphere(0.17, 32).Translate({0, 0.55, 0});
  }

  const OpenGLApi* gl_;
  Vao vao_;
  Vbo vbo_;
  BasicShaderManager* bsm_;
  GLsizei indexCount_ = 0;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_CAMERA_SCENE_H_
