#ifndef SRC_APP_INCLUDE_UINTA_SCENES_TREES_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_TREES_SCENE_H_

#include <absl/random/random.h>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <limits>
#include <span>
#include <vector>

#include "uinta/debug/debug_scene_ui.h"
#include "uinta/engine/cursor_manager.h"
#include "uinta/engine/engine.h"
#include "uinta/flags.h"
#include "uinta/gl.h"
#include "uinta/math/defs.h"
#include "uinta/math/direction.h"
#include "uinta/mesh.h"
#include "uinta/platform.h"
#include "uinta/scene/scene.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

namespace uinta {

class TreeScene : public Scene {
 public:
  explicit TreeScene(Scene* parent) noexcept
      : Scene(parent),
        gl_(engine()->service<const OpenGLApi>()),
        ground_(gl_),
        shadows_(gl_),
        foliage_(gl_),
        bsm_(engine()->service<BasicShaderManager>()),
        input_(parent->engine()->service<InputSystem>()->input()) {
    assert(bsm_ && "BasicShaderManager cannot be null!");
    const auto ground = createGround();
    ground_.append(ground, bsm_);
    generateTrees();
  }

  void preRender(time_t /*unused*/) noexcept override {
    if (input_->isMousePressed(MOUSE_BUTTON_LEFT)) {
      leftMouseDownPosition = {input_->cursorx(), input_->cursory()};
    } else if (input_->isMouseReleased(MOUSE_BUTTON_LEFT)) {
      auto cursorDelta =
          glm::length(glm::vec2(input_->cursorx(), input_->cursory()) - leftMouseDownPosition) < epsilon_f;
      if (cursorDelta) {
        const auto* cursorManager = engine()->service<CursorManager>();
        addTree(cursorManager->worldPoint());
      }
    }
  }

  void onDebugUi() noexcept override {
    ImGui::Text("Trees: %zu", trees_.size());
    ImGui::Text("Render count: %zu", foliage_.indexCount);
    ImGui::PushItemWidth(50);
    ImGui::DragFloat("Trees per meter", &treesPerMeter_, 0.01, 0.0, 1, "%3.2f");
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Generate")) {
      trees_.clear();
      shadows_.clear();
      foliage_.clear();
      generateTrees();
    }
    auto flags = flags_.as<i32>();
    if (ImGui::CheckboxFlags("Sway", &flags, Flags::SwayMask)) {
      flags_.isSway((flags & Flags::SwayMask) != 0);
    }
  }

  void generateTrees() noexcept {
    for (i32 i = 0; i < treeCount(); ++i) {
      addTree(findClearing());
    }
  }

  void render(time_t /*unused*/) noexcept override {
    CullFaceGuard cfg(gl_);
    ShaderGuard sg(bsm_->shader());

    bsm_->sway(false);
    bsm_->model(glm::mat4(1));
    {
      DepthTestGuard dtg(gl_);
      draw(ground_);
    }
    {
      // Shadows multiply the ground beneath them. They go without depth testing so that overlapping ones combine, which
      // is safe because the trees are drawn on top afterwards.
      BlendGuard bg(gl_, GL_DST_COLOR, GL_ZERO);
      draw(shadows_);
    }
    {
      DepthTestGuard dtg(gl_);
      bsm_->sway(flags_.isSway());
      draw(foliage_);
    }
  }

  void addTree(const glm::vec3& position) noexcept {
    const auto mesh = Mesh::Environment::Tree(&foliage_.nextVertex, glm::translate(glm::mat4(1), position));
    const auto shadow = createShadow(mesh, position);
    foliage_.append(mesh, bsm_);
    shadows_.append(shadow, bsm_);
    trees_.push_back(position);
  }

 private:
  struct Flags final {
    using value_type = u8;

    static constexpr value_type SwayMask = 1 << 0;

    FlagsOperations(SwayMask);

    [[nodiscard]] bool isSway() const noexcept { return (flags_ & SwayMask) != 0; }
    void isSway(bool v) noexcept {
      flags_ &= ~SwayMask;
      if (v) {
        flags_ |= SwayMask;
      }
    }

    value_type flags_;
  } flags_;

  // Meshes packed into one pair of buffers, which grow as more are appended.
  struct Batch {
    explicit Batch(const OpenGLApi* gl) noexcept : vao(gl), vbo(gl) {}

    // The mesh's indices must already be offset by `nextVertex`.
    void append(Mesh mesh, const BasicShaderManager* shader) noexcept {
      const auto size = mesh.verticesc().size() * Vertex::ElementCount * sizeof(f32);
      VboGuard vbg(&vbo);
      vertexSegment =
          vbo.bufferData(mesh.verticesc().data(), static_cast<GLsizeiptr>(size), GL_STATIC_DRAW, vertexSegment);
      VaoGuard vag(&vao);
      indexSegment = vao.ebo(mesh.elements(), indexSegment);
      shader->linkAttributes(&vao);

      indexCount += mesh.elementsc().size();
    }

    void clear() noexcept {
      vertexSegment = BufferSegment();
      indexSegment = BufferSegment();
      indexCount = 0;
      nextVertex = 0;
    }

    Vao vao;
    Vbo vbo;
    BufferSegment vertexSegment;
    BufferSegment indexSegment;
    size_t indexCount = 0;
    idx_t nextVertex = 0;
  };

  void draw(const Batch& batch) noexcept {
    VaoGuard vg(&batch.vao);
    bsm_->drawElements(GL_TRIANGLES, static_cast<GLsizei>(batch.indexCount), GL_UNSIGNED_INT, nullptr);
  }

  // Picks the roomiest of a few random spots, to avoid trees growing through one another.
  glm::vec3 findClearing() noexcept {
    constexpr i32 candidates = 12;
    const auto half = distrobutionSize_ * 0.5f;
    glm::vec3 best(0);
    f32 bestDistance = -1;
    for (i32 i = 0; i < candidates; ++i) {
      const glm::vec3 candidate(absl::Uniform<f32>(random_, -half.x, half.x), 0,
                                absl::Uniform<f32>(random_, -half.y, half.y));
      f32 nearest = std::numeric_limits<f32>::max();
      for (const auto& tree : trees_) {
        nearest = std::min(nearest, glm::distance(tree, candidate));
      }
      if (nearest > bestDistance) {
        best = candidate;
        bestDistance = nearest;
      }
    }
    return best;
  }

  // Appends a flat disc of rings around `center`, one per color, stretched by `forward` and `side`.
  static Mesh createDisc(const glm::vec3& center, const glm::vec3& forward, const glm::vec3& side,
                         std::span<const f32> radii, std::span<const glm::vec3> colors, idx_t* nextVertex) noexcept {
    constexpr u32 segments = 48;
    std::vector<Vertex> vertices;
    std::vector<idx_t> elements;
    for (size_t ring = 0; ring < radii.size(); ++ring) {
      for (u32 i = 0; i < segments; ++i) {
        const f32 angle = 2 * PI * static_cast<f32>(i) / segments;
        const auto offset = forward * std::cos(angle) + side * std::sin(angle);
        vertices.push_back({.position = center + offset * radii[ring], .normal = WorldUp, .color = colors[ring]});
        if (ring == 0) {
          continue;
        }
        const auto outer = *nextVertex + static_cast<idx_t>(ring) * segments;
        const auto inner = outer - segments;
        const auto next = (i + 1) % segments;
        for (const auto index : {inner + i, outer + i, outer + next, inner + i, outer + next, inner + next}) {
          elements.push_back(index);
        }
      }
    }
    *nextVertex += static_cast<idx_t>(vertices.size());
    return {vertices, elements};
  }

  // A meadow that fades into the background. It sits just below y = 0, where the debug grid is drawn.
  Mesh createGround() noexcept {
    constexpr glm::vec3 meadow(0.42f, 0.58f, 0.30f);
    constexpr glm::vec3 horizon(0.55f, 0.594f, 0.665f);  // The clear color, once lit
    constexpr std::array<f32, 3> radii = {0, 20, 34};
    constexpr std::array<glm::vec3, 3> colors = {meadow, meadow, horizon};
    return createDisc({0, -0.02f, 0}, {1, 0, 0}, {0, 0, -1}, radii, colors, &ground_.nextVertex);
  }

  // A soft blob, sized to the tree and cast away from the light. White leaves the ground as it is.
  Mesh createShadow(const Mesh& tree, const glm::vec3& position) noexcept {
    f32 radius = 0;
    f32 height = 0;
    for (const auto& vertex : tree.verticesc()) {
      const auto offset = vertex.position - position;
      radius = std::max(radius, glm::length(glm::vec2(offset.x, offset.z)));
      height = std::max(height, offset.y);
    }
    const auto light = bsm_->lightDir();
    const auto forward = glm::normalize(glm::vec3(light.x, 0, light.z));
    const auto side = glm::cross(WorldUp, forward);
    const f32 reach = height * 0.3f;
    constexpr std::array<f32, 4> radii = {0, 0.45f, 0.8f, 1.15f};
    constexpr std::array<glm::vec3, 4> colors = {glm::vec3(0.42f), glm::vec3(0.5f), glm::vec3(0.75f), glm::vec3(1)};
    return createDisc(position + forward * reach, forward * (radius + reach), side * radius, radii, colors,
                      &shadows_.nextVertex);
  }

  const OpenGLApi* gl_;
  Batch ground_;
  Batch shadows_;
  Batch foliage_;
  std::vector<glm::vec3> trees_;  // Positions
  absl::BitGen random_;
  f32 treesPerMeter_ = 0.05;
  glm::vec2 distrobutionSize_ = {32, 32};
  glm::vec2 leftMouseDownPosition;
  BasicShaderManager* bsm_;
  const Input* input_;

  i32 treeCount() const noexcept {
    return static_cast<i32>(std::round(treesPerMeter_ * distrobutionSize_.x * distrobutionSize_.y));
  }
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_TREES_SCENE_H_
