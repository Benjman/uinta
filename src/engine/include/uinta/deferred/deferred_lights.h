#ifndef SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_LIGHTS_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_LIGHTS_H_

#include <absl/log/log.h>

#include <algorithm>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <span>
#include <vector>

#include "uinta/types.h"

namespace uinta {

/*! Directional light. `direction` points *from* the light toward the scene.
 *  Colors are linear; `intensity` is a radiance multiplier. */
struct DirectionalLight {
  glm::vec3 direction = glm::normalize(glm::vec3(-0.4, -1.0, -0.3));
  glm::vec3 color = glm::vec3(1.0, 0.96, 0.9);
  f32 intensity = 2.0;
};

/*! Constant ambient term, modulated by albedo and AO. */
struct AmbientLight {
  glm::vec3 color = glm::vec3(0.6, 0.7, 1.0);
  f32 intensity = 0.05;
};

/*! Point light with windowed inverse-square falloff that reaches zero at
 *  `radius`. */
struct PointLight {
  glm::vec3 position = glm::vec3(0);
  f32 radius = 5.0;
  glm::vec3 color = glm::vec3(1);
  f32 intensity = 1.0;
};

/*! CPU-side light list for the deferred lighting pass. Any mutation marks the
 *  set dirty; the renderer uploads uniforms only when dirty. */
class DeferredLights {
 public:
  /*! Must match `kMaxPointLights` in `shader/deferred/lighting.fs.glsl`. */
  static constexpr size_t kMaxPointLights = 32;

  DeferredLights() noexcept { pointLights_.reserve(kMaxPointLights); }

  [[nodiscard]] const DirectionalLight& directional() const noexcept { return directional_; }
  void directional(const DirectionalLight& light) noexcept {
    directional_ = light;
    dirty_ = true;
  }

  [[nodiscard]] const AmbientLight& ambient() const noexcept { return ambient_; }
  void ambient(const AmbientLight& light) noexcept {
    ambient_ = light;
    dirty_ = true;
  }

  /*! Appends a point light. Returns false (and changes nothing) when full. */
  bool addPointLight(const PointLight& light) noexcept {
    if (pointLights_.size() >= kMaxPointLights) {
      return false;
    }
    pointLights_.push_back(light);
    dirty_ = true;
    return true;
  }

  /*! Replaces all point lights. Input beyond `kMaxPointLights` is dropped
   *  with a one-time warning. */
  void pointLights(std::span<const PointLight> lights) noexcept {
    if (lights.size() > kMaxPointLights) {
      LOG_FIRST_N(WARNING, 1) << "DeferredLights: " << lights.size() << " point lights supplied; clamping to "
                              << kMaxPointLights;
      lights = lights.first(kMaxPointLights);
    }
    pointLights_.assign(lights.begin(), lights.end());
    dirty_ = true;
  }

  [[nodiscard]] std::span<const PointLight> pointLights() const noexcept { return pointLights_; }

  /*! Mutable access to a single point light; marks the set dirty. Returns
   *  nullptr when `index` is out of range. */
  PointLight* pointLight(size_t index) noexcept {
    if (index >= pointLights_.size()) {
      return nullptr;
    }
    dirty_ = true;
    return &pointLights_[index];
  }

  void removePointLight(size_t index) noexcept {
    if (index < pointLights_.size()) {
      pointLights_.erase(pointLights_.begin() + static_cast<std::ptrdiff_t>(index));
      dirty_ = true;
    }
  }

  void clearPointLights() noexcept {
    if (!pointLights_.empty()) {
      pointLights_.clear();
      dirty_ = true;
    }
  }

  [[nodiscard]] bool isDirty() const noexcept { return dirty_; }
  void markDirty() noexcept { dirty_ = true; }
  void markClean() noexcept { dirty_ = false; }

 private:
  DirectionalLight directional_;
  AmbientLight ambient_;
  std::vector<PointLight> pointLights_;
  bool dirty_ = true;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_LIGHTS_H_
