#ifndef SRC_APP_INCLUDE_UINTA_SCENES_MANIFOLD_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_MANIFOLD_SCENE_H_

#include <manifold/manifold.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <vector>

#include "uinta/color.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/manifold_mesh.h"
#include "uinta/math/easing.h"
#include "uinta/mesh.h"
#include "uinta/scene/scene.h"
#include "uinta/shader.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

namespace uinta {

// A carved puzzle ball: hollow shells nested around a core, all cut from primitives with boolean operations.
//
// Every shell shares one pattern of windows. Turning a shell by a fifth about any window maps the pattern onto itself,
// so the shells drift apart mid-turn, then line up again to reveal the core.
class ManifoldScene : public Scene {
 public:
  static constexpr f32 Radius = 1.5f;

  explicit ManifoldScene(Scene* parent) noexcept
      : Scene(parent),
        gl_(engine()->service<const OpenGLApi>()),
        vao_(gl_),
        vbo_(gl_),
        bsm_(engine()->service<BasicShaderManager>()) {
    auto mesh = createParts();

    VboGuard vbg(&vbo_);
    vbo_.bufferData(mesh.vertices().data(),
                    static_cast<GLsizeiptr>(mesh.vertices().size() * Vertex::ElementCount * sizeof(f32)),
                    GL_STATIC_DRAW);

    VaoGuard vg(&vao_);
    vao_.ebo(mesh.elements());

    ShaderGuard sg(bsm_->shader());
    bsm_->linkAttributes(&vao_);
  }

  void render(time_t delta) noexcept override {
    runtime_ += delta;

    ShaderGuard sg(bsm_->shader());
    CullFaceGuard cfg(gl_);
    DepthTestGuard dtg(gl_);
    VaoGuard vg(&vao_);

    const auto spin = static_cast<f32>(runtime_);
    draw(core_, glm::rotate(glm::mat4(1), spin, glm::normalize(glm::vec3(1, 2, 0.5))));
    for (size_t i = 0; i < shells_.size(); ++i) {
      draw(shells_.at(i), shellTransform(i));
    }

    // Uniforms are shared with the scenes that render after this one.
    bsm_->model(glm::mat4(1));
  }

 private:
  using Manifold = manifold::Manifold;

  struct Part {
    GLsizei indexCount = 0;
    size_t indexOffset = 0;  // Bytes
  };

  static constexpr size_t WindowCount = 12;

  // The corners of an icosahedron: twelve evenly spaced directions, each with five-fold symmetry.
  static std::array<glm::vec3, WindowCount> windowDirections() noexcept {
    const f32 phi = (1.0f + std::sqrt(5.0f)) / 2.0f;
    std::array<glm::vec3, WindowCount> directions;
    size_t i = 0;
    for (const f32 a : {-1.0f, 1.0f}) {
      for (const f32 b : {-phi, phi}) {
        directions.at(i++) = glm::normalize(glm::vec3(0, a, b));
        directions.at(i++) = glm::normalize(glm::vec3(a, b, 0));
        directions.at(i++) = glm::normalize(glm::vec3(b, 0, a));
      }
    }
    return directions;
  }

  // Union: twelve cones that radiate from the center, used to cut the windows out of every shell.
  static Manifold createDrill() noexcept {
    constexpr f64 height = Radius * 1.2;
    const f64 radius = height * std::tan(glm::radians(24.0));
    const auto cone = Manifold::Cylinder(height, 0.01, radius, 64);

    std::vector<Manifold> cones;
    for (const auto& direction : windowDirections()) {
      const f64 polar = glm::degrees(std::acos(direction.z));
      const f64 azimuth = glm::degrees(std::atan2(direction.y, direction.x));
      cones.push_back(cone.Rotate(0, polar, azimuth));
    }
    return Manifold::BatchBoolean(cones, manifold::OpType::Add);
  }

  // Difference: a ball, minus a smaller ball, minus the windows.
  static Manifold createShell(const Manifold& drill, f64 radius) noexcept {
    return Manifold::Sphere(radius, 128) - Manifold::Sphere(radius * 0.88, 128) - drill;
  }

  // Intersection: a cube rounded off by a ball, then bored through along each axis.
  static Manifold createCore(f64 size) noexcept {
    const auto bore = Manifold::Cylinder(size * 2, size * 0.28, size * 0.28, 48, true);
    return (Manifold::Cube(manifold::vec3(size), true) ^ Manifold::Sphere(size * 0.66, 96)) - bore -
           bore.Rotate(90, 0, 0) - bore.Rotate(0, 90, 0);
  }

  Mesh createParts() noexcept {
    struct Style {
      color::Color surface;
      color::Color cut;
    };
    constexpr std::array<Style, ShellCount> styles = {
        Style{color::DeepPurple500, color::DeepPurple300},
        Style{color::Teal500, color::Teal200},
        Style{color::Amber500, color::Amber200},
    };

    Mesh result;
    const auto drill = createDrill();
    for (size_t i = 0; i < shells_.size(); ++i) {
      const f64 radius = Radius * (1.0 - 0.21 * static_cast<f64>(i));
      auto mesh = ToMesh(createShell(drill, radius), SharpAngle);
      for (auto& vertex : mesh.vertices()) {
        // Only the walls of the windows face across the radius, so pick them out in a lighter tone.
        const bool isCut = std::abs(glm::dot(vertex.normal, glm::normalize(vertex.position))) < 0.5f;
        vertex.color = glm::vec3(isCut ? styles.at(i).cut : styles.at(i).surface);
      }
      shells_.at(i) = append(&result, mesh);
    }

    auto core = ToMesh(createCore(Radius * 0.5), SharpAngle);
    core.color(glm::vec3(color::DeepOrange500));
    core_ = append(&result, core);
    return result;
  }

  // Merges `mesh` into `target`, returning the range of indices that draws it.
  static Part append(Mesh* target, const Mesh& mesh) noexcept {
    const auto firstVertex = static_cast<idx_t>(target->verticesc().size());
    const auto firstIndex = target->elementsc().size();
    auto elements = mesh.elements();
    for (auto& element : elements) {
      element += firstVertex;
    }
    target->merge(Mesh(mesh.verticesc(), elements));
    return {
        .indexCount = static_cast<GLsizei>(elements.size()),
        .indexOffset = firstIndex * sizeof(idx_t),
    };
  }

  [[nodiscard]] glm::mat4 shellTransform(size_t shell) const noexcept {
    constexpr time_t cycleDuration = 4.5;  // Seconds
    constexpr f32 turnDuration = 3.0f;     // Seconds
    constexpr f32 stagger = 0.25f;         // Seconds between each shell setting off

    const auto cycle = static_cast<size_t>(runtime_ / cycleDuration);
    const auto elapsed = static_cast<f32>(runtime_ - static_cast<time_t>(cycle) * cycleDuration);
    const f32 progress = std::clamp((elapsed - stagger * static_cast<f32>(shell)) / turnDuration, 0.0f, 1.0f);

    // Each turn ends on a symmetry of the windows, so starting the next one from scratch is seamless.
    const f32 fifths = shell % 2 == 0 ? 2.0f : -3.0f;
    const auto axis = windowDirections().at((cycle * 5 + shell * 4) % WindowCount);
    return glm::rotate(glm::mat4(1), glm::radians(72.0f * fifths * easeInOutCubic(progress)), axis);
  }

  void draw(const Part& part, const glm::mat4& model) noexcept {
    bsm_->model(model);
    bsm_->drawElements(GL_TRIANGLES, part.indexCount, GL_UNSIGNED_INT, reinterpret_cast<const void*>(part.indexOffset));
  }

  static constexpr size_t ShellCount = 3;
  static constexpr f64 SharpAngle = 25;  // Degrees; keeps every cut edge crisp

  const OpenGLApi* gl_;
  Vao vao_;
  Vbo vbo_;
  BasicShaderManager* bsm_;
  std::array<Part, ShellCount> shells_;
  Part core_;
  time_t runtime_ = 0;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_MANIFOLD_SCENE_H_
