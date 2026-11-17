#include "uinta/deferred/deferred_lights.h"

#include <gtest/gtest.h>

#include <vector>

namespace uinta {

TEST(DeferredLightsTest, Defaults) {
  DeferredLights lights;
  EXPECT_TRUE(lights.pointLights().empty());
  EXPECT_TRUE(lights.isDirty());
  EXPECT_NEAR(glm::length(lights.directional().direction), 1.0f, 1e-5f);
  EXPECT_LT(lights.directional().direction.y, 0.0f);
  EXPECT_GT(lights.directional().intensity, 0.0f);
  EXPECT_GT(lights.ambient().intensity, 0.0f);
}

TEST(DeferredLightsTest, AddUntilFull) {
  DeferredLights lights;
  for (size_t i = 0; i < DeferredLights::kMaxPointLights; ++i) {
    EXPECT_TRUE(lights.addPointLight(PointLight{.position = glm::vec3(static_cast<f32>(i))}));
  }
  EXPECT_EQ(lights.pointLights().size(), DeferredLights::kMaxPointLights);
  lights.markClean();
  EXPECT_FALSE(lights.addPointLight(PointLight{}));
  EXPECT_EQ(lights.pointLights().size(), DeferredLights::kMaxPointLights);
  EXPECT_FALSE(lights.isDirty()) << "a rejected add must not dirty the set";
}

TEST(DeferredLightsTest, ReplaceClampsTo32) {
  DeferredLights lights;
  std::vector<PointLight> many(40);
  for (size_t i = 0; i < many.size(); ++i) {
    many[i].intensity = static_cast<f32>(i);
  }
  lights.pointLights(many);
  ASSERT_EQ(lights.pointLights().size(), 32u);
  EXPECT_FLOAT_EQ(lights.pointLights().back().intensity, 31.0f);
}

TEST(DeferredLightsTest, DirtyTracking) {
  DeferredLights lights;
  lights.markClean();
  EXPECT_FALSE(lights.isDirty());

  lights.directional(DirectionalLight{});
  EXPECT_TRUE(lights.isDirty());
  lights.markClean();

  lights.ambient(AmbientLight{});
  EXPECT_TRUE(lights.isDirty());
  lights.markClean();

  lights.addPointLight(PointLight{});
  EXPECT_TRUE(lights.isDirty());
  lights.markClean();

  ASSERT_NE(lights.pointLight(0), nullptr);
  EXPECT_TRUE(lights.isDirty());
  lights.markClean();

  EXPECT_EQ(lights.pointLight(5), nullptr);
  EXPECT_FALSE(lights.isDirty());

  // Read-only access stays clean.
  (void)lights.pointLights();
  (void)lights.directional();
  EXPECT_FALSE(lights.isDirty());
}

TEST(DeferredLightsTest, Clear) {
  DeferredLights lights;
  lights.addPointLight(PointLight{});
  lights.addPointLight(PointLight{});
  lights.markClean();
  lights.clearPointLights();
  EXPECT_TRUE(lights.pointLights().empty());
  EXPECT_TRUE(lights.isDirty());

  lights.markClean();
  lights.clearPointLights();
  EXPECT_FALSE(lights.isDirty()) << "clearing an empty set is not a change";
}

TEST(DeferredLightsTest, RemovePointLight) {
  DeferredLights lights;
  lights.addPointLight(PointLight{.intensity = 1});
  lights.addPointLight(PointLight{.intensity = 2});
  lights.removePointLight(0);
  ASSERT_EQ(lights.pointLights().size(), 1u);
  EXPECT_FLOAT_EQ(lights.pointLights()[0].intensity, 2.0f);
}

}  // namespace uinta
