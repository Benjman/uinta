#include "uinta/deferred/deferred_shaders.h"

#include <algorithm>
#include <array>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "uinta/mesh.h"

namespace uinta {

GBufferGeometryShader::GBufferGeometryShader(const OpenGLApi* gl) noexcept
    : Shader(
          {
              {GL_VERTEX_SHADER, "shader/deferred/gbuffer.vs.glsl"},
              {GL_FRAGMENT_SHADER, "shader/deferred/gbuffer.fs.glsl"},
          },
          gl) {
  ShaderGuard guard(this);
  model = glm::mat4(1);
  view = glm::mat4(1);
  projection = glm::mat4(1);
  material(GBufferMaterial{});
}

void GBufferGeometryShader::linkAttributes(const Vao* vao) const noexcept {
  // Identical to BasicShader so the same Mesh / Vbo layout can be reused.
  constexpr Attribute position(0, 3, GL_FLOAT, GL_FALSE, Vertex::ElementCount * sizeof(GLfloat), 0 * sizeof(GLfloat));
  constexpr Attribute normal(1, 3, GL_FLOAT, GL_FALSE, Vertex::ElementCount * sizeof(GLfloat), 3 * sizeof(GLfloat));
  constexpr Attribute color(2, 3, GL_FLOAT, GL_FALSE, Vertex::ElementCount * sizeof(GLfloat), 6 * sizeof(GLfloat));
  constexpr Attribute uv(3, 2, GL_FLOAT, GL_FALSE, Vertex::ElementCount * sizeof(GLfloat), 9 * sizeof(GLfloat));
  vao->linkAttribute(position);
  vao->linkAttribute(normal);
  vao->linkAttribute(color);
  vao->linkAttribute(uv);
}

void GBufferGeometryShader::material(const GBufferMaterial& m) noexcept {
  albedo_ = m.albedo;
  roughness_ = std::clamp(m.roughness, 0.0f, 1.0f);
  metallic_ = std::clamp(m.metallic, 0.0f, 1.0f);
  ao_ = std::clamp(m.ao, 0.0f, 1.0f);
  emissive_ = std::max(m.emissive, 0.0f);
  shadingModel_ = static_cast<GLint>(m.shadingModel);
  useVertexColor_ = m.useVertexColor ? 1 : 0;
}

DeferredLightingShader::DeferredLightingShader(const OpenGLApi* gl) noexcept
    : Shader(
          {
              {GL_VERTEX_SHADER, "shader/deferred/fullscreen.vs.glsl"},
              {GL_FRAGMENT_SHADER, "shader/deferred/lighting.fs.glsl"},
          },
          gl) {
  ShaderGuard guard(this);
  albedoAo_ = Units::AlbedoAo;
  normal_ = Units::Normal;
  material_ = Units::Material;
  depth_ = Units::Depth;
}

void DeferredLightingShader::frame(const glm::mat4& invViewProjection, const glm::vec3& cameraPosition) noexcept {
  invViewProjection_ = invViewProjection;
  cameraPosition_ = cameraPosition;
}

void DeferredLightingShader::lights(const DeferredLights& lights) noexcept {
  const auto& dir = lights.directional();
  const f32 dirLen = glm::length(dir.direction);
  dirLightDirection_ = dirLen > 0 ? dir.direction / dirLen : glm::vec3(0, -1, 0);
  dirLightRadiance_ = dir.color * dir.intensity;

  const auto& amb = lights.ambient();
  ambient_ = amb.color * amb.intensity;

  const auto points = lights.pointLights();
  const auto count = static_cast<GLsizei>(std::min(points.size(), DeferredLights::kMaxPointLights));
  pointLightCount_ = count;
  if (count == 0) {
    return;
  }

  std::array<glm::vec4, DeferredLights::kMaxPointLights> posRadius{};
  std::array<glm::vec4, DeferredLights::kMaxPointLights> color{};
  for (GLsizei i = 0; i < count; ++i) {
    const auto& p = points[static_cast<size_t>(i)];
    posRadius.at(static_cast<size_t>(i)) = glm::vec4(p.position, std::max(p.radius, 1e-4f));
    color.at(static_cast<size_t>(i)) = glm::vec4(p.color * p.intensity, 0);
  }

  // The Uniform*fv wrappers upload a single element; arrays go straight to GL.
  if (pointLightPosRadius_.location() != -1) {
    gl()->uniform4fv(pointLightPosRadius_.location(), count, glm::value_ptr(posRadius.front()));
  }
  if (pointLightColor_.location() != -1) {
    gl()->uniform4fv(pointLightColor_.location(), count, glm::value_ptr(color.front()));
  }
}

DeferredCompositeShader::DeferredCompositeShader(const OpenGLApi* gl) noexcept
    : Shader(
          {
              {GL_VERTEX_SHADER, "shader/deferred/fullscreen.vs.glsl"},
              {GL_FRAGMENT_SHADER, "shader/deferred/composite.fs.glsl"},
          },
          gl) {
  ShaderGuard guard(this);
  hdr_ = Units::Hdr;
  albedoAo_ = Units::AlbedoAo;
  normal_ = Units::Normal;
  material_ = Units::Material;
  depth_ = Units::Depth;
  settings(DeferredCompositeSettings{});
}

void DeferredCompositeShader::settings(const DeferredCompositeSettings& s) noexcept {
  viewMode_ = static_cast<GLint>(s.view);
  tonemap_ = static_cast<GLint>(s.tonemap);
  exposure_ = std::max(s.exposure, 0.0f);
  gamma_ = std::max(s.gamma, 0.01f);
  near_ = s.near;
  far_ = s.far;
}

}  // namespace uinta
