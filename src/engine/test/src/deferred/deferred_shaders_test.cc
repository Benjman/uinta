#include "uinta/deferred/deferred_shaders.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "uinta/mock/mock_gl.h"
#include "uinta/shaders/basic_shader.h"
#include "uinta/vao.h"

namespace uinta {

struct DeferredShadersTest : public testing::Test {
 protected:
  MockOpenGLApi gl;
  std::map<std::string, GLint> locations;
  std::map<GLint, GLint> uniform1i;
  std::map<GLint, GLfloat> uniform1f;

  struct ArrayUpload {
    GLint location;
    GLsizei count;
    std::vector<GLfloat> data;
  };
  std::vector<ArrayUpload> uniform4fv;

  void SetUp() override {
    // Unique location per uniform name so uploads can be attributed.
    gl.onGetUniformLocation = [this](GLuint, const GLchar* name) -> GLint {
      auto [it, inserted] = locations.try_emplace(name, static_cast<GLint>(locations.size() + 1));
      return it->second;
    };
    gl.onUniform1i = [this](GLint loc, GLint v) { uniform1i[loc] = v; };
    gl.onUniform1f = [this](GLint loc, GLfloat v) { uniform1f[loc] = v; };
    gl.onUniform4fv = [this](GLint loc, GLsizei count, const GLfloat* v) {
      uniform4fv.push_back({loc, count, std::vector<GLfloat>(v, v + static_cast<ptrdiff_t>(count) * 4)});
    };
  }

  GLint loc(const std::string& name) const { return locations.at(name); }

  /*! Value uploaded for an int uniform; 0 (the GLSL default) if never set. */
  GLint intValue(const std::string& name) const {
    auto it = uniform1i.find(loc(name));
    return it == uniform1i.end() ? 0 : it->second;
  }
};

TEST_F(DeferredShadersTest, GeometryAttributeLayoutMatchesBasicShader) {
  using Attr = std::tuple<GLuint, GLint, GLenum, GLboolean, GLsizei, const void*>;
  std::vector<Attr> attrs;
  gl.onVertexAttribPointer = [&](GLuint i, GLint s, GLenum t, GLboolean n, GLsizei st, const void* p) {
    attrs.emplace_back(i, s, t, n, st, p);
  };
  Vao vao(&gl);

  BasicShader basic(&gl);
  basic.linkAttributes(&vao);
  const auto expected = attrs;
  attrs.clear();

  GBufferGeometryShader geometry(&gl);
  geometry.linkAttributes(&vao);

  ASSERT_EQ(expected.size(), 4u);
  EXPECT_EQ(attrs, expected);
}

TEST_F(DeferredShadersTest, GeometryMaterialUniforms) {
  GBufferGeometryShader shader(&gl);
  shader.material(GBufferMaterial{
      .albedo = glm::vec3(1),
      .roughness = 0.25,
      .metallic = 0.75,
      .ao = 0.5,
      .emissive = 3,
      .shadingModel = GBufferShadingModel::Unlit,
      .useVertexColor = false,
  });
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uRoughness")), 0.25f);
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uMetallic")), 0.75f);
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uAo")), 0.5f);
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uEmissive")), 3.0f);
  EXPECT_EQ(intValue("uShadingModel"), 2);
  EXPECT_EQ(intValue("uUseVertexColor"), 0);
}

TEST_F(DeferredShadersTest, UnlitMaterialDefaultsEmissiveToOne) {
  const auto m = GBufferMaterial::Unlit(glm::vec3(1, 0, 0));
  EXPECT_EQ(m.shadingModel, GBufferShadingModel::Unlit);
  EXPECT_FLOAT_EQ(m.emissive, 1.0f);
}

TEST_F(DeferredShadersTest, LightingSamplerUnits) {
  DeferredLightingShader shader(&gl);
  EXPECT_EQ(intValue("uAlbedoAo"), DeferredLightingShader::Units::AlbedoAo);
  EXPECT_EQ(intValue("uNormal"), DeferredLightingShader::Units::Normal);
  EXPECT_EQ(intValue("uMaterial"), DeferredLightingShader::Units::Material);
  EXPECT_EQ(intValue("uDepth"), DeferredLightingShader::Units::Depth);
}

TEST_F(DeferredShadersTest, CompositeSamplerUnits) {
  DeferredCompositeShader shader(&gl);
  EXPECT_EQ(intValue("uHdr"), DeferredCompositeShader::Units::Hdr);
  EXPECT_EQ(intValue("uAlbedoAo"), DeferredCompositeShader::Units::AlbedoAo);
  EXPECT_EQ(intValue("uNormal"), DeferredCompositeShader::Units::Normal);
  EXPECT_EQ(intValue("uMaterial"), DeferredCompositeShader::Units::Material);
  EXPECT_EQ(intValue("uDepth"), DeferredCompositeShader::Units::Depth);
}

TEST_F(DeferredShadersTest, PointLightArraysUploadedOnce) {
  DeferredLightingShader shader(&gl);
  DeferredLights lights;
  lights.addPointLight(PointLight{.position = {1, 2, 3}, .radius = 4, .color = {1, 0.5, 0.25}, .intensity = 2});
  lights.addPointLight(PointLight{.position = {5, 6, 7}, .radius = 8, .color = {0, 1, 0}, .intensity = 3});
  lights.addPointLight(PointLight{.position = {9, 10, 11}, .radius = 12, .color = {0, 0, 1}, .intensity = 1});

  shader.lights(lights);

  EXPECT_EQ(intValue("uPointLightCount"), 3);
  ASSERT_EQ(uniform4fv.size(), 2u);

  const auto& posRadius = uniform4fv[0];
  EXPECT_EQ(posRadius.location, loc("uPointLightPosRadius"));
  EXPECT_EQ(posRadius.count, 3);
  EXPECT_EQ(posRadius.data, (std::vector<GLfloat>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}));

  const auto& color = uniform4fv[1];
  EXPECT_EQ(color.location, loc("uPointLightColor"));
  EXPECT_EQ(color.count, 3);
  // Premultiplied by intensity.
  EXPECT_EQ(color.data, (std::vector<GLfloat>{2, 1, 0.5, 0, 0, 3, 0, 0, 0, 0, 1, 0}));
}

TEST_F(DeferredShadersTest, ZeroPointLightsSkipsArrayUpload) {
  DeferredLightingShader shader(&gl);
  DeferredLights lights;
  shader.lights(lights);
  EXPECT_TRUE(uniform4fv.empty());
  EXPECT_EQ(intValue("uPointLightCount"), 0);
}

TEST_F(DeferredShadersTest, PointLightCountClamped) {
  DeferredLightingShader shader(&gl);
  DeferredLights lights;
  std::vector<PointLight> many(40);
  lights.pointLights(many);
  shader.lights(lights);
  EXPECT_EQ(intValue("uPointLightCount"), 32);
  ASSERT_EQ(uniform4fv.size(), 2u);
  EXPECT_EQ(uniform4fv[0].count, 32);
  EXPECT_EQ(uniform4fv[1].count, 32);
}

TEST_F(DeferredShadersTest, DirectionalAndAmbientPremultiplied) {
  std::map<GLint, glm::vec3> uniform3f;
  gl.onUniform3f = [&](GLint l, GLfloat x, GLfloat y, GLfloat z) { uniform3f[l] = {x, y, z}; };
  DeferredLightingShader shader(&gl);
  DeferredLights lights;
  lights.directional(DirectionalLight{.direction = {0, -2, 0}, .color = {1, 0.5, 0.25}, .intensity = 4});
  lights.ambient(AmbientLight{.color = {0.5, 0.5, 1}, .intensity = 0.5});
  shader.lights(lights);

  EXPECT_EQ(uniform3f.at(loc("uDirLightDir")), glm::vec3(0, -1, 0));
  EXPECT_EQ(uniform3f.at(loc("uDirLightRadiance")), glm::vec3(4, 2, 1));
  EXPECT_EQ(uniform3f.at(loc("uAmbient")), glm::vec3(0.25, 0.25, 0.5));
}

TEST_F(DeferredShadersTest, CompositeUniforms) {
  DeferredCompositeShader shader(&gl);
  shader.settings(DeferredCompositeSettings{
      .view = DeferredViewMode::Depth,
      .tonemap = DeferredTonemap::Reinhard,
      .exposure = 2,
      .gamma = 2.4,
      .near = 0.5,
      .far = 250,
  });
  EXPECT_EQ(intValue("uViewMode"), static_cast<GLint>(DeferredViewMode::Depth));
  EXPECT_EQ(intValue("uTonemap"), static_cast<GLint>(DeferredTonemap::Reinhard));
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uExposure")), 2.0f);
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uGamma")), 2.4f);
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uNear")), 0.5f);
  EXPECT_FLOAT_EQ(uniform1f.at(loc("uFar")), 250.0f);
}

}  // namespace uinta
