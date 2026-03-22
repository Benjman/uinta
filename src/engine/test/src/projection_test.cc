#include "uinta/camera/projection.h"

#include <gtest/gtest.h>

#include <glm/ext/vector_float4.hpp>

namespace uinta {

// A point half of the visible height above the center must land on the top edge of the viewport.
void expectVisibleHeightMatchesMatrix(const Projection& projection, f32 dist) {
  const auto top = projection.visibleHeight(dist) / 2;
  const auto clip = projection.matrix(16.0f / 9) * glm::vec4(0, top, -dist, 1);
  EXPECT_NEAR(1, clip.y / clip.w, 1e-5) << toString(projection.type) << " at " << dist;
}

TEST(ProjectionTest, VisibleHeightMatchesMatrix) {
  for (auto type : {ProjectionType::Perspective, ProjectionType::Orthographic, ProjectionType::Unknown}) {
    for (f32 dist : {1.0f, 13.0f, 90.0f}) {
      expectVisibleHeightMatchesMatrix({.type = type, .fov = 60, .orthoSize = 7}, dist);
    }
  }
}

TEST(ProjectionTest, TypeRoundTripsThroughString) {
  for (auto type : {ProjectionType::Perspective, ProjectionType::Orthographic, ProjectionType::Unknown}) {
    EXPECT_EQ(type, toProjectionType(toString(type)));
  }
}

}  // namespace uinta
