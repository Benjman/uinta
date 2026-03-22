#ifndef SRC_APP_INCLUDE_UINTA_SCENES_FBX_VIEWER_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_FBX_VIEWER_SCENE_H_

#include <absl/log/log.h>

#include <algorithm>
#include <cassert>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <limits>
#include <string>

#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/mesh.h"
#include "uinta/scene/scene.h"
#include "uinta/shader.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/texture.h"
#include "uinta/utils/fbx.h"
#include "uinta/vao.h"
#include "uinta/vbo.h"

namespace uinta {

// Displays an imported chess set: 32 pieces and a textured board, all from one .fbx file.
class FbxViewerScene : public Scene {
 public:
  explicit FbxViewerScene(Scene* parent) noexcept
      : Scene(parent),
        gl_(engine()->service<const OpenGLApi>()),
        vao_(gl_),
        vbo_(gl_),
        boardTexture_(gl_),
        bsm_(engine()->service<BasicShaderManager>()) {
    assert(bsm_ && "BasicShaderManager cannot be null!");
    uploadModel("model/chess_set.fbx");
    uploadTexture("model/chess_set_board.jpg");
  }

  void render(time_t /*unused*/) noexcept override {
    DepthTestGuard dtg(gl_);
    CullFaceGuard cfg(gl_);
    ShaderGuard sg(bsm_->shader());
    VaoGuard vg(&vao_);
    bsm_->sway(false);
    bsm_->model(fit_);
    draw(pieces_);
    {
      TextureGuard tg(&boardTexture_);
      bsm_->uv(true);
      draw(board_);
      bsm_->uv(false);
    }
    // Uniforms are shared with the scenes that render after this one.
    bsm_->model(glm::mat4(1));
  }

 private:
  struct Bounds {
    glm::vec3 min = glm::vec3(std::numeric_limits<f32>::max());
    glm::vec3 max = glm::vec3(std::numeric_limits<f32>::lowest());

    [[nodiscard]] glm::vec3 size() const noexcept { return max - min; }
    [[nodiscard]] glm::vec3 center() const noexcept { return (min + max) / 2.0f; }
  };

  struct Part {
    GLsizei indexCount = 0;
    size_t indexOffset = 0;  // Bytes
  };

  void uploadModel(const std::string& path) noexcept {
    auto meshes = loadFbx(path);
    if (!meshes.ok()) {
      LOG(FATAL) << meshes.status().message();
      return;
    }

    // The board is by far the widest mesh. Everything else is a piece.
    auto board = std::ranges::max_element(*meshes, {}, [](const Mesh& mesh) { return boundsOf(mesh).size().x; });
    const auto boardBounds = boundsOf(*board);

    Mesh model;
    for (auto mesh = meshes->begin(); mesh != meshes->end(); ++mesh) {
      if (mesh == board) {
        continue;
      }
      // The two sides face each other along Z, with white on the negative side.
      const bool isWhite = boundsOf(*mesh).center().z < boardBounds.center().z;
      mesh->color(isWhite ? glm::vec3(0.72f, 0.67f, 0.57f) : glm::vec3(0.17f, 0.16f, 0.18f));
      append(&model, *mesh);
    }
    pieces_ = {.indexCount = static_cast<GLsizei>(model.elementsc().size())};
    append(&model, *board);
    board_ = {
        .indexCount = static_cast<GLsizei>(board->elementsc().size()),
        .indexOffset = static_cast<size_t>(pieces_.indexCount) * sizeof(idx_t),
    };

    // Center the board over the origin, resting on the ground.
    constexpr f32 width = 11.0f;
    const auto center = boardBounds.center();
    fit_ = glm::scale(glm::mat4(1), glm::vec3(width / boardBounds.size().x));
    fit_ = glm::translate(fit_, -glm::vec3(center.x, boardBounds.min.y, center.z));

    VboGuard vbg(&vbo_);
    vbo_.bufferData(model.vertices().data(),
                    static_cast<GLsizeiptr>(model.vertices().size() * Vertex::ElementCount * sizeof(f32)),
                    GL_STATIC_DRAW);

    VaoGuard vag(&vao_);
    vao_.ebo(model.elements());

    bsm_->linkAttributes(&vao_);
  }

  void uploadTexture(const std::string& path) noexcept {
    if (auto status = boardTexture_.fromFile(path); !status.ok()) {
      LOG(FATAL) << status.message();
      return;
    }
    TextureGuard guard(&boardTexture_);
    boardTexture_.filtering(GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
  }

  static Bounds boundsOf(const Mesh& mesh) noexcept {
    Bounds bounds;
    for (const auto& vertex : mesh.verticesc()) {
      bounds.min = glm::min(bounds.min, vertex.position);
      bounds.max = glm::max(bounds.max, vertex.position);
    }
    return bounds;
  }

  // Merges `mesh` into `target`, shifting its indices past the vertices that are already there.
  static void append(Mesh* target, const Mesh& mesh) noexcept {
    const auto firstVertex = static_cast<idx_t>(target->verticesc().size());
    auto elements = mesh.elements();
    for (auto& element : elements) {
      element += firstVertex;
    }
    target->merge(Mesh(mesh.verticesc(), elements));
  }

  void draw(const Part& part) noexcept {
    bsm_->drawElements(GL_TRIANGLES, part.indexCount, GL_UNSIGNED_INT, reinterpret_cast<const void*>(part.indexOffset));
  }

  const OpenGLApi* gl_;
  Vao vao_;
  Vbo vbo_;
  Texture boardTexture_;
  Part pieces_;
  Part board_;
  glm::mat4 fit_ = glm::mat4(1);

  BasicShaderManager* bsm_ = nullptr;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_FBX_VIEWER_SCENE_H_
