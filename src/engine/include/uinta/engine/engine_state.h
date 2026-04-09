#ifndef SRC_ENGINE_INCLUDE_UINTA_ENGINE_ENGINE_STATE_H_
#define SRC_ENGINE_INCLUDE_UINTA_ENGINE_ENGINE_STATE_H_

#include <absl/log/log.h>

#include <array>
#include <atomic>
#include <cmath>
#include <optional>

#include "uinta/engine/engine_stage.h"
#include "uinta/flags.h"
#include "uinta/types.h"

namespace uinta {

class EngineState {
 public:
  EngineState() noexcept = default;
  ~EngineState() noexcept = default;

  void updateRuntime(time_t runtime) noexcept {
    delta_ = runtime - runtime_;
    runtime_ = runtime;
  }

  time_t updateStageDelta(EngineStage stage, time_t currentRuntime) noexcept {
    auto index = static_cast<size_t>(stage);
    auto delta = currentRuntime - stageRuntimes_[index];
    stageRuntimes_[index] = currentRuntime;
    return delta;
  }

  void addTick(i32 count = 1) noexcept { tickCount_ += count; }

  void addFrame(i32 count = 1) noexcept { frameCount_ += count; }

  [[nodiscard]] auto tick() const noexcept { return tickCount_; }

  [[nodiscard]] auto frame() const noexcept { return frameCount_; }

  [[nodiscard]] auto delta() const noexcept { return delta_; }

  [[nodiscard]] auto runtime() const noexcept { return runtime_; }

  [[nodiscard]] bool isClosing() const noexcept { return flags_.isClosing(); }

  void isClosing(bool v) noexcept { flags_.isClosing(v); }

  // Runs one tick per frame. Has no effect when `tickInterval` is set.
  [[nodiscard]] bool syncTicksToFrames() const noexcept { return flags_.syncTicksToFrames(); }

  void syncTicksToFrames(bool v) noexcept { flags_.syncTicksToFrames(v); }

  [[nodiscard]] auto frameInterval() const noexcept { return frameInterval_; }

  void frameInterval(time_t v) noexcept { frameInterval_ = v; }

  [[nodiscard]] auto nextFrame() const noexcept { return nextFrame_; }

  void scheduleNextFrame() noexcept {
    nextFrame_ = runtime_ + (syncTicksToFrames() && !tickInterval_ ? 0 : frameInterval_);
  }

  // Fixed simulation step, in seconds. When unset, ticks run back to back with a variable delta. `Engine::run()` reads
  // this once, when it starts.
  [[nodiscard]] std::optional<time_t> tickInterval() const noexcept { return tickInterval_; }

  void tickInterval(std::optional<time_t> v) noexcept {
    if (v.has_value() && !isPositive(*v)) {
      LOG(FATAL) << "Tick interval must be positive and finite, got " << *v;
    }
    tickInterval_ = v;
  }

  // Longest frame, in seconds, that a fixed timestep catches up on. Time beyond it is dropped, so that a stall can't
  // cause an ever-growing backlog of ticks. The engine always allows at least two ticks.
  [[nodiscard]] time_t maxFrameTime() const noexcept { return maxFrameTime_; }

  void maxFrameTime(time_t v) noexcept {
    if (!isPositive(v)) {
      LOG(FATAL) << "Max frame time must be positive and finite, got " << v;
    }
    maxFrameTime_ = v;
  }

  // How far the current frame is between two ticks, in [0, 1), for render interpolation. Always 0 when `tickInterval`
  // is unset.
  [[nodiscard]] time_t tickAlpha() const noexcept { return tickAlpha_; }

  void tickAlpha(time_t v) noexcept { tickAlpha_ = v; }

 private:
  struct Flags final {
    using value_type = u8;

    AtomicFlagsOperations(SyncTicksToFramesMask);

    [[nodiscard]] bool isClosing() const noexcept { return (flags_ & ClosingMask) != 0; }
    void isClosing(bool v) noexcept {
      flags_ &= ~ClosingMask;
      if (v) {
        flags_ |= ClosingMask;
      }
    }

    [[nodiscard]] bool syncTicksToFrames() const noexcept { return (flags_ & SyncTicksToFramesMask) != 0; }

    void syncTicksToFrames(bool v) noexcept {
      flags_ &= ~SyncTicksToFramesMask;
      if (v) {
        flags_ |= SyncTicksToFramesMask;
      }
    }

   private:
    static constexpr value_type ClosingMask = 1 << 0;
    static constexpr value_type SyncTicksToFramesMask = 1 << 2;

    std::atomic<value_type> flags_;
  } flags_;

  time_t runtime_ = 0;
  time_t delta_ = 0;
  time_t frameInterval_ = 1.0 / 60;
  time_t nextFrame_ = 0;
  std::optional<time_t> tickInterval_;
  time_t maxFrameTime_ = 0.25;
  time_t tickAlpha_ = 0;
  std::array<time_t, 6> stageRuntimes_ = {0, 0, 0, 0, 0, 0};
  count_t frameCount_ = 0;
  count_t tickCount_ = 0;

  static bool isPositive(time_t v) noexcept { return std::isfinite(v) && v > 0; }
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_ENGINE_ENGINE_STATE_H_
