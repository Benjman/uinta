#include "uinta/platform.h"

#include <chrono>
#include <thread>

namespace uinta {

void Platform::sleepFor(time_t seconds) const noexcept {
  std::this_thread::sleep_for(std::chrono::duration<time_t>(seconds));
}

}  // namespace uinta
