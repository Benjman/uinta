#ifndef SRC_PLATFORM_INCLUDE_UINTA_PLATFORM_H_
#define SRC_PLATFORM_INCLUDE_UINTA_PLATFORM_H_

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "uinta/monitor.h"
#include "uinta/platform_events.h"
#include "uinta/status.h"
#include "uinta/types.h"
#include "uinta/window.h"

namespace uinta {

class ArgsProcessor;
class Engine;
class Input;

class Platform {
 public:
  template <PlatformEvent E, typename... Args>
  void addListener(Args&&... args) noexcept {
    dispatchers_.template addListener<E>(std::forward<Args>(args)...);
  }

  template <PlatformEvent E, typename... Args>
  void dispatch(Args&&... args) const noexcept {
    dispatchers_.template dispatch<E>(std::forward<Args>(args)...);
  }

  const Window* window() const noexcept { return window_.get(); }

  Window* window() noexcept { return window_.get(); }

  Monitor* addMonitor(const Monitor& monitor) noexcept { return &monitors_.emplace_back(monitor); }

  std::span<const Monitor> monitors() const noexcept { return monitors_; }

  std::optional<Monitor*> findMonitor(void* monitorPtr) noexcept {
    const auto& itr = std::ranges::find_if(monitors_.begin(), monitors_.end(),
                                           [monitorPtr](auto& monitor) { return monitor.userData() == monitorPtr; });
    if (itr == monitors_.end()) {
      return std::nullopt;
    }
    return &(*itr);
  }

  std::optional<const Monitor*> primaryMonitor() const noexcept {
    for (const auto& monitor : monitors_) {
      if (monitor.flags().isPrimary()) {
        return &monitor;
      }
    }
    return std::nullopt;
  }

  virtual void getAndUpdateWindowSize(i32* w, i32* h) const noexcept = 0;

  virtual Status registerInputHandlers(Input*) const noexcept = 0;

  virtual Status pollEvents() const noexcept = 0;

  virtual time_t runtime() const noexcept = 0;

  virtual Status swapBuffers() const noexcept = 0;

  // False when there is nothing to draw to. `Engine` then skips the render stages.
  [[nodiscard]] virtual bool canRender() const noexcept { return true; }

  // Blocks the calling thread. Virtual so tests can advance a fake clock.
  virtual void sleepFor(time_t seconds) const noexcept;

  virtual void makeFullscreen(bool makeFullscreen, Window*, const Monitor* = nullptr) noexcept = 0;

  Engine* engine() const noexcept { return engine_; }

  void engine(Engine* engine) noexcept {
    assert(engine_ == nullptr && "Unexpected attempt to overwrite engine pointer");
    engine_ = engine;
  }

 protected:
  std::vector<Monitor> monitors_;
  std::unique_ptr<Window> window_;
  PlatformDispatchers dispatchers_;

  Engine* engine_ = nullptr;
};

}  // namespace uinta

#endif  // SRC_PLATFORM_INCLUDE_UINTA_PLATFORM_H_
