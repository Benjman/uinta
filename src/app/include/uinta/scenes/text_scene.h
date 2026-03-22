#ifndef SRC_APP_INCLUDE_UINTA_SCENES_TEXT_SCENE_H_
#define SRC_APP_INCLUDE_UINTA_SCENES_TEXT_SCENE_H_

#include <absl/log/log.h>

#include <glm/ext/matrix_clip_space.hpp>
#include <memory>
#include <utility>

#include "uinta/engine/engine.h"
#include "uinta/gl.h"
#include "uinta/scene/scene.h"
#include "uinta/text/font.h"
#include "uinta/text/text_layout.h"
#include "uinta/text/text_renderer.h"
#include "uinta/viewport/viewport_manager.h"

namespace uinta {

class TextScene : public Scene {
 public:
  explicit TextScene(Scene* parent) noexcept
      : Scene(parent),
        viewport_(engine()->service<ViewportManager>()),
        renderer_(engine()->service<const OpenGLApi>()) {
    auto font = Font::Load(engine()->service<const OpenGLApi>(), "font/JetBrainsMono.json");
    if (!font.ok()) {
      LOG(FATAL) << font.status().message();
    }
    font_ = *std::move(font);
    layout_ = LayoutText(font_->data(), "Translation - edsf\nYaw - wr\nPitch - qa\nDist - cv", {.size = 24});
  }

  void renderUi(time_t /*unused*/) noexcept override {
    renderer_.draw(font_.get(), layout_, {50, 50});
    renderer_.flush(glm::ortho<f32>(0, static_cast<f32>(viewport_->width()), static_cast<f32>(viewport_->height()), 0));
  }

 private:
  const ViewportManager* viewport_;
  TextRenderer renderer_;
  std::unique_ptr<Font> font_;
  TextLayout layout_;
};

}  // namespace uinta

#endif  // SRC_APP_INCLUDE_UINTA_SCENES_TEXT_SCENE_H_
