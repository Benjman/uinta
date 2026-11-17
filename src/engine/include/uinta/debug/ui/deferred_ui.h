#ifndef SRC_ENGINE_INCLUDE_UINTA_DEBUG_UI_DEFERRED_UI_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEBUG_UI_DEFERRED_UI_H_

#include <imgui.h>

#include <array>
#include <glm/gtc/type_ptr.hpp>

#include "uinta/deferred/deferred_renderer.h"

namespace uinta {

inline void RenderDeferredUi(DeferredRenderer* renderer) noexcept {
  if (renderer == nullptr) {
    return;
  }
  if (!ImGui::TreeNode("Deferred Renderer")) {
    return;
  }

  const auto* gbuffer = renderer->gbuffer();
  ImGui::Text("G-buffer: %u x %u (%s)", gbuffer->width(), gbuffer->height(),
              gbuffer->isComplete() ? "complete" : (gbuffer->isAllocated() ? "INCOMPLETE" : "unallocated"));
  ImGui::Separator();

  constexpr std::array<const char*, static_cast<size_t>(DeferredViewMode::Count)> viewNames = {
      "Final", "HDR", "Albedo", "AO", "Normal", "Roughness", "Metallic", "Emissive", "Shading model", "Depth",
  };
  int view = static_cast<int>(renderer->view());
  if (ImGui::Combo("View", &view, viewNames.data(), static_cast<int>(viewNames.size()))) {
    renderer->view(static_cast<DeferredViewMode>(view));
  }

  constexpr std::array<const char*, static_cast<size_t>(DeferredTonemap::Count)> tonemapNames = {
      "None",
      "Reinhard",
      "ACES",
  };
  int tonemap = static_cast<int>(renderer->tonemap());
  if (ImGui::Combo("Tonemap", &tonemap, tonemapNames.data(), static_cast<int>(tonemapNames.size()))) {
    renderer->tonemap(static_cast<DeferredTonemap>(tonemap));
  }

  f32 exposure = renderer->exposure();
  if (ImGui::SliderFloat("Exposure", &exposure, 0.0f, 8.0f)) {
    renderer->exposure(exposure);
  }

  f32 gamma = renderer->gamma();
  if (ImGui::SliderFloat("Gamma", &gamma, 1.0f, 3.0f)) {
    renderer->gamma(gamma);
  }

  glm::vec4 background = renderer->background();
  if (ImGui::ColorEdit3("Background (linear)", glm::value_ptr(background), ImGuiColorEditFlags_Float)) {
    renderer->background(background);
  }

  bool composite = renderer->compositeEnabled();
  if (ImGui::Checkbox("Composite enabled", &composite)) {
    renderer->compositeEnabled(composite);
  }

  auto* lights = renderer->lights();

  if (ImGui::TreeNode("Directional light")) {
    auto light = lights->directional();
    bool changed = ImGui::SliderFloat3("Direction", glm::value_ptr(light.direction), -1.0f, 1.0f);
    changed |= ImGui::ColorEdit3("Color", glm::value_ptr(light.color));
    changed |= ImGui::SliderFloat("Intensity", &light.intensity, 0.0f, 20.0f);
    if (changed) {
      lights->directional(light);
    }
    ImGui::TreePop();
  }

  if (ImGui::TreeNode("Ambient light")) {
    auto light = lights->ambient();
    bool changed = ImGui::ColorEdit3("Color", glm::value_ptr(light.color));
    changed |= ImGui::SliderFloat("Intensity", &light.intensity, 0.0f, 2.0f);
    if (changed) {
      lights->ambient(light);
    }
    ImGui::TreePop();
  }

  const auto pointCount = lights->pointLights().size();
  if (ImGui::TreeNode("Point lights", "Point lights (%zu / %zu)", pointCount, DeferredLights::kMaxPointLights)) {
    if (ImGui::Button("Add") && pointCount < DeferredLights::kMaxPointLights) {
      lights->addPointLight(
          PointLight{.position = glm::vec3(0, 2, 0), .radius = 6, .color = glm::vec3(1), .intensity = 4});
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear")) {
      lights->clearPointLights();
    }

    for (size_t i = 0; i < lights->pointLights().size(); ++i) {
      ImGui::PushID(static_cast<int>(i));
      if (ImGui::TreeNode("light", "Light %zu", i)) {
        auto light = lights->pointLights()[i];
        bool changed = ImGui::DragFloat3("Position", glm::value_ptr(light.position), 0.05f);
        changed |= ImGui::SliderFloat("Radius", &light.radius, 0.1f, 50.0f);
        changed |= ImGui::ColorEdit3("Color", glm::value_ptr(light.color));
        changed |= ImGui::SliderFloat("Intensity", &light.intensity, 0.0f, 50.0f);
        if (changed) {
          *lights->pointLight(i) = light;
        }
        bool removed = ImGui::Button("Remove");
        ImGui::TreePop();
        if (removed) {
          lights->removePointLight(i);
          ImGui::PopID();
          break;
        }
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }

  ImGui::TreePop();
}

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEBUG_UI_DEFERRED_UI_H_
