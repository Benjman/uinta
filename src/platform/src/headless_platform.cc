#include "uinta/headless_platform.h"

namespace uinta {

Status HeadlessPlatform::pollEvents() const noexcept {
  if (isCloseRequested_.exchange(false)) {
    dispatch<PlatformEvent::OnCloseRequest>(OnCloseRequestEvent(nullptr));
  }
  return OkStatus();
}

time_t HeadlessPlatform::runtime() const noexcept {
  return std::chrono::duration<time_t>(Clock::now() - startTime_).count();
}

}  // namespace uinta
