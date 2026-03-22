#ifndef SRC_ENGINE_INCLUDE_UINTA_CAMERA_PROJECTION_H_
#define SRC_ENGINE_INCLUDE_UINTA_CAMERA_PROJECTION_H_

#include <cmath>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/trigonometric.hpp>
#include <string>

#include "uinta/types.h"

namespace uinta {

enum class ProjectionType : u8 {
  Perspective,
  Orthographic,
  Unknown,
};

inline std::string toString(ProjectionType projection) noexcept {
  switch (projection) {
    case ProjectionType::Orthographic:
      return "Orthographic";
    case ProjectionType::Perspective:
      return "Perspective";
    default:
      return "Unknown";
  }
}

inline ProjectionType toProjectionType(const std::string& projection) noexcept {
  if ("Perspective" == projection) {
    return ProjectionType::Perspective;
  }
  if ("Orthographic" == projection) {
    return ProjectionType::Orthographic;
  }
  return ProjectionType::Unknown;
}

// A camera's lens: how view space maps onto the viewport.
struct Projection {
  ProjectionType type = ProjectionType::Perspective;
  f32 fov = 45.0f;  // Vertical, in degrees
  f32 near = 0.1f;
  f32 far = 100.0f;
  f32 orthoSize = 5.0f;  // Half of the visible height

  bool operator==(const Projection&) const noexcept = default;

  [[nodiscard]] glm::mat4 matrix(f32 aspect) const noexcept {
    switch (type) {
      case ProjectionType::Perspective:
        return glm::perspective(glm::radians(fov), aspect, near, far);
      case ProjectionType::Orthographic: {
        const f32 halfWidth = orthoSize * aspect;
        return glm::ortho(-halfWidth, halfWidth, -orthoSize, orthoSize, near, far);
      }
      default:
        return glm::mat4(1);
    }
  }

  // World-space height that fills the viewport, at `dist` from the camera.
  [[nodiscard]] f32 visibleHeight(f32 dist) const noexcept {
    switch (type) {
      case ProjectionType::Perspective:
        return 2 * std::abs(dist) * std::tan(glm::radians(fov) / 2);
      case ProjectionType::Orthographic:
        return 2 * orthoSize;
      default:
        return 2;  // Identity projection: NDC spans [-1, 1]
    }
  }
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_CAMERA_PROJECTION_H_
