#ifndef SRC_ENGINE_INCLUDE_UINTA_VIEWPORT_VIEWPORT_MANAGER_H_
#define SRC_ENGINE_INCLUDE_UINTA_VIEWPORT_VIEWPORT_MANAGER_H_

#include "uinta/types.h"

namespace uinta {

// The rectangle being drawn to. `Engine` keeps it in sync with the window, and dispatches
// `EngineEvent::ViewportSizeChange` when it changes. How the world is projected onto it is up to each `Camera`.
class ViewportManager {
 public:
  ViewportManager() noexcept = default;

  ~ViewportManager() noexcept = default;

  ViewportManager(const ViewportManager&) = delete;
  ViewportManager(ViewportManager&&) = delete;
  ViewportManager& operator=(const ViewportManager&) = delete;
  ViewportManager& operator=(ViewportManager&&) = delete;

  [[nodiscard]] u32 width() const noexcept { return width_; }

  [[nodiscard]] u32 height() const noexcept { return height_; }

  void size(u32 width, u32 height) noexcept {
    width_ = width;
    height_ = height;
  }

  // Zero when there's nothing to draw to, e.g. when minimized or headless.
  [[nodiscard]] f32 aspect() const noexcept {
    if (height_ == 0) {
      return 0;
    }
    return static_cast<f32>(width_) / static_cast<f32>(height_);
  }

 private:
  u32 width_ = 0;
  u32 height_ = 0;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_VIEWPORT_VIEWPORT_MANAGER_H_
