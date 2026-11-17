#include "uinta/debug/debug_scene_ui.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <string>

#include "uinta/debug/ui/basic_shader_ui.h"
#include "uinta/debug/ui/camera_ui.h"
#include "uinta/debug/ui/deferred_ui.h"
#include "uinta/debug/ui/engine_ui.h"
#include "uinta/debug/ui/imgui_ui.h"
#include "uinta/debug/ui/input_ui.h"
#include "uinta/debug/ui/platform_ui.h"
#include "uinta/debug/ui/post_process_ui.h"
#include "uinta/debug/ui/scene_ui.h"
#include "uinta/deferred/deferred_renderer.h"
#include "uinta/engine/cursor_manager.h"
#include "uinta/engine/engine.h"
#include "uinta/engine/engine_events.h"
#include "uinta/gl.h"
#include "uinta/platform.h"
#include "uinta/post_process/post_processor.h"
#include "uinta/shaders/basic_shader.h"

namespace uinta {

f32 UiSpacing = 0;
f32 UiWidth = 300;
f32 UiHalfWidth = static_cast<f32>(UiWidth / 2.0);
f32 UiOneThirdsWidth = static_cast<f32>(UiWidth * 1.0 / 3.0);
f32 UiTwoThirdsWidth = static_cast<f32>(UiWidth * 2.0 / 3.0);
f32 UiOneQuartersWidth = static_cast<f32>(UiWidth * 1.0 / 4.0);
f32 UiOneFifthsWidth = static_cast<f32>(UiWidth * 1.0 / 5.0);
f32 UiThreeQuartersWidth = static_cast<f32>(UiWidth * 3.0 / 4.0);

static EngineUiInfo engineUiInfo_;

DebugSceneUi::DebugSceneUi(Scene* parent) noexcept : Scene(parent, SceneLayer::Debug) {
  camera_ = engine()->service<CameraManager>();
  cursorManager_ = engine()->service<CursorManager>();
  gl_ = engine()->service<const OpenGLApi>();
  input_ = engine()->service<InputSystem>()->input();
  platform_ = engine()->service<Platform>();
  shader_ = engine()->service<BasicShaderManager>();
  viewport_ = engine()->service<ViewportManager>();

  static time_t prevRenderComplete = 0;
  engineUiInfo_.engine = engine();
  engine()->dispatchers()->addListener<EngineEvent::RenderComplete>([](const RenderComplete& event) {
    engineUiInfo_.render.push(static_cast<f32>(event.runtime - prevRenderComplete));
    prevRenderComplete = event.runtime;
  });

  static time_t prevTickComplete = 0;
  engine()->dispatchers()->addListener<EngineEvent::TickComplete>([](const TickComplete& event) {
    engineUiInfo_.tick.push(static_cast<f32>(event.runtime - prevTickComplete));
    engineUiInfo_.delta.push(static_cast<f32>(event.state->delta()));
    prevTickComplete = event.runtime;
  });

  if (!flags_.isImGuiInitialized()) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    auto& style = ImGui::GetStyle();
    style.WindowMinSize = ImVec2(UiWidth + (style.DisplayWindowPadding.x * 2) + style.ScrollbarSize, 400);
    style.WindowRounding = 8;
    style.ScrollbarRounding = 4;

    UiSpacing = style.ItemSpacing.x;
    UiOneThirdsWidth -= static_cast<f32>(UiSpacing * (1.0 / 3.0));
    UiTwoThirdsWidth -= static_cast<f32>(UiSpacing * (2.0 / 3.0));
    UiOneQuartersWidth -= static_cast<f32>(UiSpacing * (1.0 / 4.0));
    UiOneFifthsWidth -= static_cast<f32>(UiSpacing * (1.0 / 5.0));
    UiThreeQuartersWidth -= static_cast<f32>(UiSpacing * (3.0 / 4.0));

    ImGui_ImplGlfw_InitForOpenGL(static_cast<GLFWwindow*>(platform_->window()->userData()), true);
    ImGui_ImplOpenGL3_Init();
    flags_.isImGuiInitialized(true);
  }
}

void DebugSceneUi::postRender(time_t delta) noexcept {
  fpsFrameCount_++;
  runtime_ += delta;
  if (auto currentSecond = static_cast<size_t>(runtime_); currentSecond > fpsPrevSecond_) {
    fpsPrevSecond_ = currentSecond;
    engineUiInfo_.fps.push(static_cast<f32>(fpsFrameCount_));
    fpsFrameCount_ = 0;
  }
}

void DebugSceneUi::preTick(time_t /*unused*/) noexcept {
  if (flags_.isImGuiDeinitialized()) {
    return;
  }
  auto& io = ImGui::GetIO();
  if (io.WantCaptureMouse) {
    input_->resetMouse();
  }
  if (io.WantCaptureKeyboard) {
    input_->resetKeyboard();
  }
}

void DebugSceneUi::render(time_t /*unused*/) noexcept {
  if (flags_.isImGuiNewFrame() && flags_.isImGuiDeinitialized()) {
    return;
  }

  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
  ImGui::Begin(std::string("Menu: " + name()).c_str());

  flags_.isImGuiNewFrame(true);
  flags_.isImGuiRendered(false);

  if (flags_.isImGuiRendered() && flags_.isImGuiDeinitialized()) {
    return;
  }

  if (shader_ != nullptr) {
    RenderBasicShaderUi(shader_, gl_);
  }

  if (camera_ != nullptr) {
    RenderCameraUi(camera_, viewport_);
  }

  RenderEngineUi(engineUiInfo_);
  RenderImGuiUi(platform_->window());
  RenderInputUi(input_, platform_->window(), cursorManager_);
  RenderPlatformUi(platform_);
  if (auto* processor = engine()->service<PostProcessor>()) {
    RenderPostProcessUi(processor);
  }
  if (auto* deferred = engine()->service<DeferredRenderer>()) {
    RenderDeferredUi(deferred);
  }
  RenderSceneUi(engine());

  if (flags_.isImGuiDeinitialized()) {
    return;
  }
  ImGui::End();
  ImGui::Render();
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  flags_.isImGuiRendered(true);
  flags_.isImGuiNewFrame(false);
}

DebugSceneUi::~DebugSceneUi() noexcept {
  if (flags_.isImGuiDeinitialized()) {
    return;
  }
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  flags_.isImGuiDeinitialized(true);
}

}  // namespace uinta
