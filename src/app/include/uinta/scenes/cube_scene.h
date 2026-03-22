#ifndef SRC_APP_INCLUDE_UINTA_SCENES_CUBE_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_CUBE_SCENE_H_

#include <absl/random/random.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <glm/ext/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <vector>

#include "uinta/camera/camera_manager.h"
#include "uinta/color.h"
#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/math/defs.h"
#include "uinta/math/direction.h"
#include "uinta/math/easing.h"
#include "uinta/mesh.h"
#include "uinta/scene/scene.h"
#include "uinta/shader.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"
#include "uinta/viewport/viewport_manager.h"

namespace uinta {

// A puzzle cube that endlessly scrambles itself, one eased quarter turn at a time.
class CubeScene : public Scene {
 public:
  explicit CubeScene(Scene* parent) noexcept
      : Scene(parent),
        gl_(engine()->service<const OpenGLApi>()),
        vao_(gl_),
        vbo_(gl_),
        bsm_(engine()->service<BasicShaderManager>()),
        camera_(engine()->service<CameraManager>()),
        viewport_(engine()->service<ViewportManager>()) {
    assert(camera_ && "CameraManager cannot be null!");
    auto mesh = createPieces();

    VboGuard vbg(&vbo_);
    vbo_.bufferData(mesh.vertices().data(),
                    static_cast<GLsizeiptr>(mesh.vertices().size() * Vertex::ElementCount * sizeof(f32)),
                    GL_STATIC_DRAW);

    VaoGuard vg(&vao_);
    vao_.ebo(mesh.elements());

    ShaderGuard sg(bsm_->shader());
    bsm_->linkAttributes(&vao_);

    nextTurn();
  }

  void render(time_t delta) noexcept override {
    runtime_ += static_cast<f32>(delta);
    turnTime_ += static_cast<f32>(delta);
    if (turnTime_ >= TurnDuration + TurnPause) {
      finishTurn();
      nextTurn();
    }

    ShaderGuard sg(bsm_->shader());
    CullFaceGuard cfg(gl_);
    DepthTestGuard dtg(gl_);
    VaoGuard vg(&vao_);

    const f32 orbit = runtime_ * 0.4f;
    const f32 pitch = 0.45f + 0.2f * std::sin(runtime_ * 0.6f);
    const glm::vec3 eye(std::sin(orbit) * std::cos(pitch), std::sin(pitch), std::cos(orbit) * std::cos(pitch));
    bsm_->view(glm::lookAt(eye * viewDistance(), glm::vec3(0), WorldUp));

    const f32 progress = std::min(turnTime_ / TurnDuration, 1.0f);
    const auto turn = turnTransform(easeInOutBack(progress));

    // The layers part along the turn's axis, then close up as it lands.
    glm::vec3 spread(PieceSize);
    spread[turn_.axis] *= 1.0f + 0.2f * std::sin(PI * progress);

    for (const auto& piece : pieces_) {
      const auto transform = isTurning(piece) ? turn * piece.transform : piece.transform;
      auto model = glm::translate(glm::mat4(1), glm::vec3(transform[3]) * spread);
      model *= glm::mat4(glm::mat3(transform));
      bsm_->model(glm::scale(model, glm::vec3(PieceSize)));
      bsm_->drawElements(GL_TRIANGLES, piece.indexCount, GL_UNSIGNED_INT,
                         reinterpret_cast<const void*>(piece.indexOffset));
    }

    // Uniforms are shared with the scenes that render after this one.
    bsm_->model(glm::mat4(1));
  }

 private:
  static constexpr f32 PieceSize = 0.62f;
  static constexpr f32 TurnDuration = 0.65f;  // Seconds
  static constexpr f32 TurnPause = 0.15f;     // Seconds

  struct Piece {
    glm::mat4 transform;  // Grid-space orientation and position; coordinates are in [-1, 1]
    GLsizei indexCount;
    size_t indexOffset;  // Bytes
  };

  struct Turn {
    i32 axis = 0;       // 0: x, 1: y, 2: z
    i32 layer = 0;      // Position along `axis`, in [-1, 1]
    i32 direction = 1;  // 1 or -1
  };

  // Bakes every piece into one mesh, recording each piece's range of indices.
  Mesh createPieces() noexcept {
    struct Side {
      glm::vec3 normal;
      f32 angle;
      glm::vec3 axis;
      color::Color color;
    };
    const std::array<Side, 6> sides = {
        Side{{0, 0, 1}, 0, WorldUp, color::Red400},        Side{{0, 0, -1}, 180, WorldUp, color::Orange400},
        Side{{1, 0, 0}, 90, WorldUp, color::LightBlue400}, Side{{-1, 0, 0}, 270, WorldUp, color::Teal400},
        Side{{0, 1, 0}, 270, WorldRight, color::Amber400}, Side{{0, -1, 0}, 90, WorldRight, color::DeepPurple400},
    };
    constexpr glm::vec3 bodyColor(0.09f, 0.10f, 0.13f);
    constexpr f32 bodySize = 0.97f;
    constexpr f32 stickerSize = 0.82f;
    constexpr f32 stickerHeight = bodySize / 2 + 0.004f;  // Sits just above the body to avoid z-fighting

    Mesh result;
    idx_t nextVertex = 0;
    for (i32 i = 0; i < 27; ++i) {
      const glm::vec3 slot(i % 3 - 1, i / 3 % 3 - 1, i / 9 - 1);
      const auto firstIndex = result.elementsc().size();

      auto body = Mesh::Cube(&nextVertex, glm::scale(glm::mat4(1), glm::vec3(bodySize)));
      body.color(bodyColor);
      result.merge(body);

      for (const auto& side : sides) {
        if (glm::dot(slot, side.normal) < 0.5f) {
          continue;  // Faces the inside of the puzzle
        }
        auto transform = glm::rotate(glm::mat4(1), glm::radians(side.angle), side.axis);
        transform = glm::translate(transform, glm::vec3(-stickerSize / 2, -stickerSize / 2, stickerHeight));
        auto sticker = Mesh::Plane(&nextVertex, glm::scale(transform, glm::vec3(stickerSize)));
        sticker.color(glm::vec3(side.color));
        result.merge(sticker);
      }

      pieces_.push_back({
          .transform = glm::translate(glm::mat4(1), slot),
          .indexCount = static_cast<GLsizei>(result.elementsc().size() - firstIndex),
          .indexOffset = firstIndex * sizeof(idx_t),
      });
    }
    return result;
  }

  // How far back the camera must be for the whole puzzle to fit the narrower side of the viewport.
  [[nodiscard]] f32 viewDistance() const noexcept {
    constexpr f32 radius = 3.1f * PieceSize;  // Bounding sphere, with room for the layers to spread
    const f32 halfHeight = std::tan(glm::radians(camera_->camera()->projection().fov) / 2);
    const f32 halfAngle = std::atan(halfHeight * std::min(viewport_->aspect(), 1.0f));
    return radius / std::sin(halfAngle);
  }

  [[nodiscard]] bool isTurning(const Piece& piece) const noexcept {
    return std::lround(piece.transform[3][turn_.axis]) == turn_.layer;
  }

  [[nodiscard]] glm::mat4 turnTransform(f32 progress) const noexcept {
    glm::vec3 axis(0);
    axis[turn_.axis] = 1;
    return glm::rotate(glm::mat4(1), glm::radians(90.0f * static_cast<f32>(turn_.direction) * progress), axis);
  }

  void finishTurn() noexcept {
    const auto turn = turnTransform(1);
    for (auto& piece : pieces_) {
      if (!isTurning(piece)) {
        continue;
      }
      piece.transform = turn * piece.transform;
      // Quarter turns only ever produce whole numbers, so round away any floating point drift.
      for (i32 column = 0; column < 4; ++column) {
        piece.transform[column] = glm::round(piece.transform[column]);
      }
    }
  }

  void nextTurn() noexcept {
    turnTime_ = 0;
    // Always change axis so that a turn never undoes the previous one.
    turn_.axis = (turn_.axis + absl::Uniform(absl::IntervalClosed, random_, 1, 2)) % 3;
    turn_.layer = absl::Uniform(absl::IntervalClosed, random_, -1, 1);
    turn_.direction = absl::Bernoulli(random_, 0.5) ? 1 : -1;
  }

  const OpenGLApi* gl_;
  Vao vao_;
  Vbo vbo_;
  BasicShaderManager* bsm_;
  const CameraManager* camera_;
  const ViewportManager* viewport_;
  std::vector<Piece> pieces_;
  absl::BitGen random_;
  Turn turn_;
  f32 turnTime_ = 0;
  f32 runtime_ = 0;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_CUBE_SCENE_H_
