#include <absl/log/log.h>
#include <absl/strings/str_format.h>

#include <atomic>
#include <csignal>
#include <cstdlib>

#include "uinta/app_config_yaml.h"
#include "uinta/args.h"
#include "uinta/engine/engine.h"
#include "uinta/headless_platform.h"
#include "uinta/null_gl.h"
#include "uinta/viewport/viewport_manager.h"

namespace {

constexpr uinta::time_t TickInterval = 1.0 / 20;

// Read by the signal handler, so it must be lock-free.
std::atomic<uinta::HeadlessPlatform*> signalPlatform = nullptr;
static_assert(decltype(signalPlatform)::is_always_lock_free);

void onSignal(int /*unused*/) {
  if (auto* platform = signalPlatform.load()) {
    platform->requestClose();
  }
}

// Logs the measured tick rate once per simulated second. Replace with a real simulation.
class ServerScene : public uinta::Scene {
 public:
  explicit ServerScene(uinta::Engine* engine) noexcept : Scene(engine) {}

  void tick(uinta::time_t delta) noexcept override {
    simulated_ += delta;
    ++ticks_;
    if (simulated_ >= nextReport_) {
      const auto runtime = engine()->state().runtime();
      LOG(INFO) << absl::StrFormat("%d ticks in %.2fs (%.2f per second)", ticks_, runtime,
                                   static_cast<uinta::time_t>(ticks_) / runtime);
      ++nextReport_;
    }
  }

 private:
  uinta::time_t simulated_ = 0;
  uinta::time_t nextReport_ = 1;
  uinta::u64 ticks_ = 0;
};

}  // namespace

int main(int argc, const char** argv) {
  uinta::ArgsProcessor args(argc, argv);
  uinta::AppConfigYamlImpl appConfig(&args);

  uinta::HeadlessPlatform platform;
  signalPlatform = &platform;
  std::signal(SIGINT, onSignal);
  std::signal(SIGTERM, onSignal);

  {
    uinta::ViewportManager viewport;
    uinta::Engine engine({
        .platform = &platform,
        .gl = uinta::NullOpenGLApi::Instance(),
        .appConfig = &appConfig,
        .args = &args,
        .viewport = &viewport,
    });
    engine.state().tickInterval(TickInterval);
    engine.addScene<ServerScene>();
    engine.run();
  }

  // `appConfig` isn't flushed: by default it's the file that desktop programs use.

  signalPlatform = nullptr;
  LOG(INFO) << "Exiting";
  return EXIT_SUCCESS;
}
