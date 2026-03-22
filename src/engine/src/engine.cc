#include "uinta/engine/engine.h"

#include <absl/log/log.h>
#include <absl/strings/str_cat.h>
#include <absl/strings/str_format.h>

#include <algorithm>
#include <cassert>
#include <string>
#include <utility>

#include "uinta/app_config.h"
#include "uinta/args.h"
#include "uinta/gl.h"
#include "uinta/input/input_frame_gurad.h"
#include "uinta/input/input_system.h"
#include "uinta/localization/locale.h"
#include "uinta/localization/localization_system.h"
#include "uinta/viewport/viewport_manager.h"

namespace uinta {

namespace {

Locale resolveLocale(const ArgsProcessor* args) noexcept {
  assert(args && "Engine::Engine(): ArgsProcessor cannot be null!");
  Locale fallback;
  if (const auto tag = args->get(args::Locale)) {
    if (auto locale = Locale::Parse(*tag)) {
      return *std::move(locale);
    }
    LOG(ERROR) << absl::StrFormat("Invalid locale '%s', using '%s'.", *tag, fallback.tag());
  }
  return fallback;
}

}  // namespace

time_t frameInterval(const Monitor* monitor) noexcept {
  if (monitor == nullptr || monitor->hz() == 0) {
    LOG(WARNING) << "Monitor refresh rate unavailable, defaulting frame interval to 60hz";
    return 1.0 / 60;
  }
  return 1.0 / monitor->hz();
}

namespace _ {

void registerService(Engine* engine, std::type_index type, void* service, bool isConst) noexcept {
  engine->registerService(type, service, isConst);
}

void unregisterService(Engine* engine, std::type_index type) noexcept { engine->unregisterService(type); }

}  // namespace _

Engine::Engine(const EngineDependencies& deps) noexcept
    : localization_(this, resolveLocale(deps.args)), inputSystem_(this), scenes_(this) {
  assert(deps.appConfig && "Engine::Engine(): AppConfig cannot be null!");
  registerService<AppConfig>(deps.appConfig);
  assert(deps.args && "Engine::Engine(): ArgsProcessor cannot be null!");
  registerService<const ArgsProcessor>(deps.args);
  assert(deps.gl && "Engine::Engine(): OpenGLApi cannot be null!");
  registerService<const OpenGLApi>(deps.gl);
  assert(deps.platform && "Engine::Engine(): Platform cannot be null!");
  registerService<Platform>(deps.platform);
  assert(deps.viewport && "Engine::Engine(): ViewportManager cannot be null!");
  registerService<ViewportManager>(deps.viewport);

  auto* platform = service<Platform>();
  platform->engine(this);
  platform->addListener<PlatformEvent::OnCloseRequest>([this](const auto&) { state_.isClosing(true); });
  platform->addListener<PlatformEvent::OnError>(
      [](const auto& event) { LOG(FATAL) << absl::StrFormat("%i: %s", event.code, event.description); });

  platform->addListener<PlatformEvent::OnDebugMessage>([](const auto& event) {
    std::string message(event.message, event.length);
    message = absl::StrCat(message, "\n\tID: ", event.id);
    message = absl::StrCat(message, "\n\tSeverity: ", OpenGLApi::GetSeverityString(event.severity));
    message = absl::StrCat(message, "\n\tSource: ", event.source, "\t", OpenGLApi::GetSourceString(event.source));
    message = absl::StrCat(message, "\n\tType: ", event.type, "\t", OpenGLApi::GetTypeString(event.type));
    switch (event.severity) {
      case GL_DEBUG_SEVERITY_NOTIFICATION:
        LOG(INFO) << message;
        break;
      case GL_DEBUG_SEVERITY_LOW:
        LOG(WARNING) << message;
        break;
      case GL_DEBUG_SEVERITY_MEDIUM:
        LOG(ERROR) << message;
        break;
      default:
        LOG(FATAL) << message;
        break;
    }
  });

  platform->addListener<PlatformEvent::OnViewportSizeChange>([this, platform](const auto&) {
    auto width = platform->window()->width();
    auto height = platform->window()->height();
    const auto* gl = service<const OpenGLApi>();
    gl->viewport(0, 0, static_cast<i32>(width), static_cast<i32>(height));
    dispatchers_.dispatch<EngineEvent::ViewportSizeChange>(ViewportSizeChange(width, height));
    LOG(INFO) << absl::StrFormat("Event: Viewport size change (%u, %u)", width, height);
  });

  state_.frameInterval(frameInterval(platform->primaryMonitor().value_or(nullptr)));

  // Resizes are only reported as they happen, so start from the window's current size.
  if (const auto* window = platform->window(); window != nullptr) {
    deps.viewport->size(window->width(), window->height());
  }
  dispatchers_.addListener<EngineEvent::ViewportSizeChange>(
      [viewport = deps.viewport](const auto& event) { viewport->size(event.width, event.height); });

  platform->addListener<PlatformEvent::OnMonitorChange>(
      [this](const auto& event) { state_.frameInterval(frameInterval(event.monitor)); });

  if (auto status = platform->registerInputHandlers(inputSystem_.input()); !status.ok()) {
    LOG(FATAL) << status.message();
  }
}

void Engine::run() noexcept {
  if (auto step = state_.tickInterval(); step.has_value()) {
    runFixed(*step);
  } else {
    runVariable();
  }
}

void Engine::runVariable() noexcept {
  const auto* platform = service<Platform>();
  time_t startTime = platform->runtime();
  while (!state_.isClosing()) {
    scenes_.flush();
    InputFrameGuard inputGuard(this, state().delta());
    do {
      state_.updateRuntime(platform->runtime() - startTime);
      advance<EngineStage::PreTick>();
      advance<EngineStage::Tick>();
      advance<EngineStage::PostTick>();
      state_.addTick();
    } while (state_.runtime() < state_.nextFrame());
    state_.updateRuntime(platform->runtime() - startTime);
    if (platform->canRender()) {
      renderFrame();
    }
    state_.scheduleNextFrame();
  }
}

void Engine::runFixed(time_t step) noexcept {
  const auto* platform = service<Platform>();
  // Continue from the current runtime, so that calling `run()` again doesn't produce a negative delta.
  const time_t startTime = platform->runtime() - state_.runtime();
  time_t accumulator = 0;

  while (!state_.isClosing()) {
    scenes_.flush();
    // Once per iteration only: `delta()` must cover all of the time since the previous iteration.
    state_.updateRuntime(platform->runtime() - startTime);
    InputFrameGuard inputGuard(this, state_.delta());

    // The loop sleeps for up to a full tick, so with a long step an ordinary frame could exceed `maxFrameTime`.
    const time_t maxFrameTime = std::max(state_.maxFrameTime(), 2 * step);
    if (state_.delta() > maxFrameTime) {
      LOG(WARNING) << absl::StrFormat("Frame took %.3fs; dropping %.3fs of simulation time.", state_.delta(),
                                      state_.delta() - maxFrameTime);
    }
    accumulator += std::min(state_.delta(), maxFrameTime);

    while (accumulator >= step && !state_.isClosing()) {
      scenes_.advance<EngineStage::PreTick>(step);
      scenes_.advance<EngineStage::Tick>(step);
      scenes_.advance<EngineStage::PostTick>(step);
      state_.addTick();
      accumulator -= step;
    }
    if (state_.isClosing()) {
      break;
    }

    const bool canRender = platform->canRender();
    if (canRender && state_.runtime() >= state_.nextFrame()) {
      state_.tickAlpha(accumulator / step);
      renderFrame();
      state_.scheduleNextFrame();
    }

    // Sleep until the next tick or frame is due, whichever comes first. Waking late is fine: the accumulator picks up
    // the difference.
    const time_t now = platform->runtime() - startTime;
    time_t wakeAt = state_.runtime() + (step - accumulator);
    if (canRender) {
      wakeAt = std::min(wakeAt, state_.nextFrame());
    }
    if (!state_.isClosing() && wakeAt > now) {
      platform->sleepFor(wakeAt - now);
    }
  }
}

void Engine::renderFrame() noexcept {
  service<const OpenGLApi>()->clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  advance<EngineStage::PreRender>();
  advance<EngineStage::Render>();
  advance<EngineStage::PostRender>();
  if (auto status = service<Platform>()->swapBuffers(); !status.ok()) {
    LOG(FATAL) << status.message();
  }
  state_.addFrame();
}

}  // namespace uinta
