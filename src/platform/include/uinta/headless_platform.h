#ifndef SRC_PLATFORM_INCLUDE_UINTA_HEADLESS_PLATFORM_H_
#define SRC_PLATFORM_INCLUDE_UINTA_HEADLESS_PLATFORM_H_

#include <atomic>
#include <chrono>

#include "uinta/platform.h"
#include "uinta/status.h"
#include "uinta/types.h"

namespace uinta {

// Platform for programs with no window, display, or GPU, such as servers. `window()` is always null, `monitors()` is
// always empty, and `Engine` never runs its render stages.
class HeadlessPlatform final : public Platform {
 public:
  HeadlessPlatform() noexcept = default;

  ~HeadlessPlatform() noexcept = default;
  HeadlessPlatform(const HeadlessPlatform&) noexcept = delete;
  HeadlessPlatform& operator=(const HeadlessPlatform&) noexcept = delete;
  HeadlessPlatform(HeadlessPlatform&&) noexcept = delete;
  HeadlessPlatform& operator=(HeadlessPlatform&&) noexcept = delete;

  // Makes the next `pollEvents()` dispatch `OnCloseRequest`. Safe to call from a signal handler or another thread.
  void requestClose() noexcept { isCloseRequested_.store(true); }

  Status pollEvents() const noexcept override;

  // Seconds since construction.
  time_t runtime() const noexcept override;

  [[nodiscard]] bool canRender() const noexcept override { return false; }

  void getAndUpdateWindowSize(i32* w, i32* h) const noexcept override {
    *w = 0;
    *h = 0;
  }

  Status registerInputHandlers(Input* /*unused*/) const noexcept override { return OkStatus(); }

  Status swapBuffers() const noexcept override { return OkStatus(); }

  void makeFullscreen(bool /*unused*/, Window* /*unused*/, const Monitor* /*unused*/ = nullptr) noexcept override {}

 private:
  using Clock = std::chrono::steady_clock;

  const Clock::time_point startTime_ = Clock::now();
  mutable std::atomic<bool> isCloseRequested_ = false;

  static_assert(std::atomic<bool>::is_always_lock_free, "requestClose() must be safe to call from a signal handler");
};

}  // namespace uinta

#endif  // SRC_PLATFORM_INCLUDE_UINTA_HEADLESS_PLATFORM_H_
