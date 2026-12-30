#include "uinta/math/spatial.h"

#include <gtest/gtest.h>

#include <cmath>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>

namespace uinta {
namespace {

class SpatialTest : public ::testing::Test {};

// getForward tests
TEST(SpatialTest, GetForwardAtZeroPitchZeroYaw) {
  auto forward = getForward(0.0f, 0.0f);
  // At pitch=0, yaw=0, should point along positive Z (cos(0)*cos(0) = 1)
  EXPECT_NEAR(0.0f, forward.x, 1e-5);
  EXPECT_NEAR(0.0f, forward.y, 1e-5);
  EXPECT_NEAR(1.0f, forward.z, 1e-5);
}

TEST(SpatialTest, GetForwardAtZeroPitch90Yaw) {
  auto forward = getForward(0.0f, 90.0f);
  // At pitch=0, yaw=90, should point along positive X
  EXPECT_NEAR(1.0f, forward.x, 1e-5);
  EXPECT_NEAR(0.0f, forward.y, 1e-5);
  EXPECT_NEAR(0.0f, forward.z, 1e-5);
}

TEST(SpatialTest, GetForwardAt90PitchZeroYaw) {
  auto forward = getForward(90.0f, 0.0f);
  // At pitch=90 (looking down), should point along negative Y
  EXPECT_NEAR(0.0f, forward.x, 1e-5);
  EXPECT_NEAR(-1.0f, forward.y, 1e-5);
  EXPECT_NEAR(0.0f, forward.z, 1e-5);
}

TEST(SpatialTest, GetForwardIsUnitVector) {
  auto forward = getForward(30.0f, 45.0f);
  EXPECT_NEAR(1.0f, glm::length(forward), 1e-5);
}

// getRight tests
TEST(SpatialTest, GetRightAtZeroYaw) {
  auto right = getRight(0.0f);
  // At yaw=0, right should point along positive X
  EXPECT_NEAR(1.0f, right.x, 1e-5);
  EXPECT_NEAR(0.0f, right.y, 1e-5);
  EXPECT_NEAR(0.0f, right.z, 1e-5);
}

TEST(SpatialTest, GetRightAt90Yaw) {
  auto right = getRight(90.0f);
  // At yaw=90, right should point along negative Z
  EXPECT_NEAR(0.0f, right.x, 1e-5);
  EXPECT_NEAR(0.0f, right.y, 1e-5);
  EXPECT_NEAR(-1.0f, right.z, 1e-5);
}

TEST(SpatialTest, GetRightIsUnitVector) {
  auto right = getRight(45.0f);
  EXPECT_NEAR(1.0f, glm::length(right), 1e-5);
}

TEST(SpatialTest, GetRightIsHorizontal) {
  auto right = getRight(60.0f);
  EXPECT_FLOAT_EQ(0.0f, right.y);  // Y component should always be 0
}

// getUp tests
TEST(SpatialTest, GetUpWithPitchYaw) {
  auto up = getUp(0.0f, 0.0f);
  // At pitch=0, yaw=0, up should be perpendicular to forward and right
  auto forward = getForward(0.0f, 0.0f);
  auto right = getRight(0.0f);
  EXPECT_NEAR(0.0f, glm::dot(up, forward), 1e-5);
  EXPECT_NEAR(0.0f, glm::dot(up, right), 1e-5);
}

TEST(SpatialTest, GetUpFromForwardRight) {
  glm::vec3 forward(0, 0, 1);
  glm::vec3 right(1, 0, 0);
  auto up = getUp(forward, right);
  // Cross product of forward and right: (0,0,1) x (1,0,0) = (0,1,0)
  EXPECT_FLOAT_EQ(0.0f, up.x);
  EXPECT_FLOAT_EQ(1.0f, up.y);
  EXPECT_FLOAT_EQ(0.0f, up.z);
}

// getPointOnRay tests
TEST(SpatialTest, GetPointOnRayAtZeroDist) {
  glm::vec3 pos(1, 2, 3);
  glm::vec3 dir(1, 0, 0);
  auto point = getPointOnRay(pos, dir, 0.0f);
  EXPECT_FLOAT_EQ(pos.x, point.x);
  EXPECT_FLOAT_EQ(pos.y, point.y);
  EXPECT_FLOAT_EQ(pos.z, point.z);
}

TEST(SpatialTest, GetPointOnRayPositiveDist) {
  glm::vec3 pos(0, 0, 0);
  glm::vec3 dir(1, 0, 0);
  auto point = getPointOnRay(pos, dir, 5.0f);
  EXPECT_FLOAT_EQ(5.0f, point.x);
  EXPECT_FLOAT_EQ(0.0f, point.y);
  EXPECT_FLOAT_EQ(0.0f, point.z);
}

TEST(SpatialTest, GetPointOnRayNegativeDist) {
  glm::vec3 pos(0, 0, 0);
  glm::vec3 dir(1, 0, 0);
  auto point = getPointOnRay(pos, dir, -3.0f);
  EXPECT_FLOAT_EQ(-3.0f, point.x);
  EXPECT_FLOAT_EQ(0.0f, point.y);
  EXPECT_FLOAT_EQ(0.0f, point.z);
}

TEST(SpatialTest, GetPointOnRayDiagonalDirection) {
  glm::vec3 pos(0, 0, 0);
  glm::vec3 dir = glm::normalize(glm::vec3(1, 1, 1));
  auto point = getPointOnRay(pos, dir, std::numbers::sqrt3_v<float>);
  EXPECT_NEAR(1.0f, point.x, 1e-5);
  EXPECT_NEAR(1.0f, point.y, 1e-5);
  EXPECT_NEAR(1.0f, point.z, 1e-5);
}

// getPlaneInterceptDist tests
TEST(SpatialTest, GetPlaneInterceptDistRayHitsPlane) {
  glm::vec3 planePos(0, 0, 0);
  glm::vec3 planeNormal(0, 1, 0);  // Horizontal plane
  glm::vec3 rayPos(0, 5, 0);
  glm::vec3 rayDir(0, -1, 0);  // Pointing down
  auto dist = getPlaneInterceptDist(planePos, planeNormal, rayPos, rayDir);
  EXPECT_FLOAT_EQ(5.0f, dist);
}

TEST(SpatialTest, GetPlaneInterceptDistRayParallelToPlane) {
  glm::vec3 planePos(0, 0, 0);
  glm::vec3 planeNormal(0, 1, 0);
  glm::vec3 rayPos(0, 5, 0);
  glm::vec3 rayDir(1, 0, 0);  // Parallel to plane
  auto dist = getPlaneInterceptDist(planePos, planeNormal, rayPos, rayDir);
  EXPECT_FLOAT_EQ(0.0f, dist);  // Returns 0 when parallel
}

TEST(SpatialTest, GetPlaneInterceptDistRayPointsAway) {
  glm::vec3 planePos(0, 0, 0);
  glm::vec3 planeNormal(0, 1, 0);
  glm::vec3 rayPos(0, 5, 0);
  glm::vec3 rayDir(0, 1, 0);  // Pointing away from plane
  auto dist = getPlaneInterceptDist(planePos, planeNormal, rayPos, rayDir);
  EXPECT_LT(dist, 0.0f);  // Negative distance when pointing away
}

// getPlaneInterceptPoint tests
TEST(SpatialTest, GetPlaneInterceptPointHitsPlane) {
  glm::vec3 planePos(0, 0, 0);
  glm::vec3 planeNormal(0, 1, 0);
  glm::vec3 rayPos(3, 10, 4);
  glm::vec3 rayDir(0, -1, 0);
  auto point = getPlaneInterceptPoint(planePos, planeNormal, rayPos, rayDir);
  EXPECT_FLOAT_EQ(3.0f, point.x);
  EXPECT_FLOAT_EQ(0.0f, point.y);
  EXPECT_FLOAT_EQ(4.0f, point.z);
}

TEST(SpatialTest, GetPlaneInterceptPointReturnsInfinityWhenNoHit) {
  glm::vec3 planePos(0, 0, 0);
  glm::vec3 planeNormal(0, 1, 0);
  glm::vec3 rayPos(0, 5, 0);
  glm::vec3 rayDir(0, 1, 0);  // Pointing away
  auto point = getPlaneInterceptPoint(planePos, planeNormal, rayPos, rayDir);
  EXPECT_TRUE(std::isinf(point.x));
  EXPECT_TRUE(std::isinf(point.y));
  EXPECT_TRUE(std::isinf(point.z));
}

// getWorldRay tests
TEST(SpatialTest, GetWorldRayCenterOfScreen) {
  glm::vec2 viewport(800, 600);
  glm::vec2 cursor(400, 300);  // Center
  glm::mat4 view = glm::lookAt(glm::vec3(0, 0, 5), glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));
  glm::mat4 proj = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);

  auto ray = getWorldRay(cursor, viewport, view, proj);

  // At center of screen, ray should point roughly along -Z (toward target)
  EXPECT_NEAR(0.0f, ray.x, 0.01f);
  EXPECT_NEAR(0.0f, ray.y, 0.01f);
  EXPECT_LT(ray.z, 0.0f);  // Pointing into the screen
}

TEST(SpatialTest, GetWorldRayIsNormalized) {
  glm::vec2 viewport(800, 600);
  glm::vec2 cursor(200, 150);
  glm::mat4 view = glm::lookAt(glm::vec3(0, 0, 5), glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));
  glm::mat4 proj = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);

  auto ray = getWorldRay(cursor, viewport, view, proj);
  EXPECT_NEAR(1.0f, glm::length(ray), 1e-5);
}

// getWorldPoint tests
TEST(SpatialTest, GetWorldPointOnGroundPlane) {
  glm::vec2 viewport(800, 600);
  glm::vec2 cursor(400, 300);
  glm::vec3 origin(0, 10, 0);  // Camera above ground
  glm::mat4 view = glm::lookAt(origin, glm::vec3(0, 0, 0), glm::vec3(0, 1, 0));
  glm::mat4 proj = glm::perspective(glm::radians(45.0f), 800.0f / 600.0f, 0.1f, 100.0f);
  glm::vec3 plane(0, 0, 0);  // Ground plane at y=0

  auto point = getWorldPoint(viewport, cursor, view, proj, plane);

  // The point should be on the ground plane
  // Due to perspective, exact values depend on camera setup
  EXPECT_FALSE(std::isinf(point.x));
  EXPECT_FALSE(std::isinf(point.y));
  EXPECT_FALSE(std::isinf(point.z));
}

// Where a point in the world is drawn, in the same units as the viewport.
glm::vec2 toScreen(glm::vec3 point, glm::vec2 viewport, const glm::mat4& view, const glm::mat4& proj) {
  const auto clip = proj * view * glm::vec4(point, 1);
  return {(clip.x / clip.w + 1) / 2 * viewport.x, (1 - clip.y / clip.w) / 2 * viewport.y};
}

// Expects points on the ground, all over the screen, to be found again from where they are drawn.
void expectRoundTrips(const glm::mat4& view, const glm::mat4& proj, glm::vec3 center) {
  constexpr glm::vec2 Viewport(1600, 900);
  for (f32 x = -4; x <= 4; x += 2) {
    for (f32 z = -4; z <= 4; z += 2) {
      const auto expected = center + glm::vec3(x, 0, z);
      const auto cursor = toScreen(expected, Viewport, view, proj);
      const auto point = getWorldPoint(Viewport, cursor, view, proj);
      EXPECT_NEAR(point.x, expected.x, 0.01f) << x << ", " << z;
      EXPECT_NEAR(point.y, 0, 0.01f) << x << ", " << z;
      EXPECT_NEAR(point.z, expected.z, 0.01f) << x << ", " << z;
    }
  }
}

TEST(SpatialTest, GetWorldPointRoundTripPerspective) {
  constexpr glm::vec3 Center(32, 0, 32);
  const auto view = glm::lookAt(Center + glm::vec3(-6, 8, 6), Center, glm::vec3(0, 1, 0));
  expectRoundTrips(view, glm::perspective(glm::radians(60.0f), 16.0f / 9, 0.1f, 100.0f), Center);
}

TEST(SpatialTest, GetWorldPointRoundTripOrthographic) {
  constexpr glm::vec3 Center(32, 0, 32);
  const auto view = glm::lookAt(Center + glm::vec3(-20, 20, 20), Center, glm::vec3(0, 1, 0));
  expectRoundTrips(view, glm::ortho(-10.7f, 10.7f, -6.0f, 6.0f, 0.1f, 100.0f), Center);
}

TEST(SpatialTest, GetCursorRayStartsAtTheNearPlane) {
  constexpr glm::vec2 Viewport(800, 600);
  const glm::mat4 view = glm::lookAt(glm::vec3(0, 0, 5), glm::vec3(0), glm::vec3(0, 1, 0));

  // Parallel rays that start side by side
  const auto ortho = glm::ortho(-4.0f, 4.0f, -3.0f, 3.0f, 1.0f, 10.0f);
  const auto left = getCursorRay({0, 300}, Viewport, view, ortho);
  const auto right = getCursorRay({800, 300}, Viewport, view, ortho);
  EXPECT_NEAR(glm::distance(left.origin, glm::vec3(-4, 0, 4)), 0, 1e-4);
  EXPECT_NEAR(glm::distance(right.origin, glm::vec3(4, 0, 4)), 0, 1e-4);
  EXPECT_NEAR(glm::distance(left.direction, glm::vec3(0, 0, -1)), 0, 1e-4);
  EXPECT_NEAR(glm::distance(right.direction, glm::vec3(0, 0, -1)), 0, 1e-4);

  // Rays that meet at the camera
  const auto perspective = glm::perspective(glm::radians(45.0f), 800.0f / 600, 1.0f, 10.0f);
  const auto corner = getCursorRay({0, 0}, Viewport, view, perspective);
  EXPECT_NEAR(corner.origin.z, 4, 1e-4);
  const auto camera = corner.origin - corner.direction * glm::distance(corner.origin, glm::vec3(0, 0, 5));
  EXPECT_NEAR(glm::distance(camera, glm::vec3(0, 0, 5)), 0, 1e-3);
}

}  // namespace
}  // namespace uinta
