#ifndef SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_SHADERS_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_SHADERS_H_

#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>

#include "uinta/deferred/deferred_lights.h"
#include "uinta/gl.h"
#include "uinta/shader.h"
#include "uinta/types.h"
#include "uinta/uniform.h"
#include "uinta/vao.h"

namespace uinta {

/*! Stored in RT2.a as `value / 255`. Must match the GLSL constants. */
enum class GBufferShadingModel : u8 {
  Background = 0,
  Lit = 1,
  Unlit = 2,
};

/*! Per-draw surface description written by the geometry pass.
 *
 *  `albedo` is authored in sRGB and written as-is to the sRGB RT0 (the
 *  hardware decodes it to linear when the lighting pass samples it).
 *  `emissive` is an unclamped linear multiplier of albedo. For `Unlit`
 *  surfaces the lighting pass outputs `albedo * emissive`, so `Unlit()`
 *  defaults emissive to 1. */
struct GBufferMaterial {
  glm::vec3 albedo = glm::vec3(1);
  f32 roughness = 0.5;
  f32 metallic = 0;
  f32 ao = 1;
  f32 emissive = 0;
  GBufferShadingModel shadingModel = GBufferShadingModel::Lit;
  /*! Multiply `albedo` by the per-vertex color. */
  bool useVertexColor = true;

  [[nodiscard]] static GBufferMaterial Unlit(glm::vec3 color, f32 emissive = 1) noexcept {
    return {
        .albedo = color,
        .roughness = 1,
        .metallic = 0,
        .ao = 1,
        .emissive = emissive,
        .shadingModel = GBufferShadingModel::Unlit,
        .useVertexColor = true,
    };
  }
};

/*! Geometry-pass shader writing RT0..RT2. Uses the same vertex attribute
 *  layout as `BasicShader` (position, normal, color, uv), so existing
 *  `Mesh` VBOs can be drawn with it. */
class GBufferGeometryShader : public Shader {
 public:
  explicit GBufferGeometryShader(const OpenGLApi* gl) noexcept;

  void linkAttributes(const Vao* vao) const noexcept override;

  /*! Upload the material uniforms. The shader must be bound. */
  void material(const GBufferMaterial& m) noexcept;

  UniformMatrix4fv model = {"uModel", this};
  UniformMatrix4fv view = {"uView", this};
  UniformMatrix4fv projection = {"uProjection", this};

 private:
  Uniform3f albedo_ = {"uAlbedo", this};
  Uniform1f roughness_ = {"uRoughness", this};
  Uniform1f metallic_ = {"uMetallic", this};
  Uniform1f ao_ = {"uAo", this};
  Uniform1f emissive_ = {"uEmissive", this};
  Uniform1i shadingModel_ = {"uShadingModel", this};
  Uniform1i useVertexColor_ = {"uUseVertexColor", this};
};

/*! Fullscreen lighting pass: samples RT0..RT2 + depth and accumulates
 *  directional, ambient and point lights into the HDR target. */
class DeferredLightingShader : public Shader {
 public:
  struct Units final {
    static constexpr GLint AlbedoAo = 0;
    static constexpr GLint Normal = 1;
    static constexpr GLint Material = 2;
    static constexpr GLint Depth = 3;
  };

  explicit DeferredLightingShader(const OpenGLApi* gl) noexcept;

  /*! Per-frame camera uniforms. The shader must be bound. */
  void frame(const glm::mat4& invViewProjection, const glm::vec3& cameraPosition) noexcept;

  /*! Upload all light uniforms. Point-light arrays are uploaded with a single
   *  `glUniform4fv` each (skipped at zero lights); color is premultiplied by
   *  intensity. The shader must be bound. */
  void lights(const DeferredLights& lights) noexcept;

 private:
  Uniform1i albedoAo_ = {"uAlbedoAo", this};
  Uniform1i normal_ = {"uNormal", this};
  Uniform1i material_ = {"uMaterial", this};
  Uniform1i depth_ = {"uDepth", this};
  UniformMatrix4fv invViewProjection_ = {"uInvViewProjection", this};
  Uniform3f cameraPosition_ = {"uCameraPos", this};
  Uniform3f dirLightDirection_ = {"uDirLightDir", this};
  Uniform3f dirLightRadiance_ = {"uDirLightRadiance", this};
  Uniform3f ambient_ = {"uAmbient", this};
  Uniform1i pointLightCount_ = {"uPointLightCount", this};
  Uniform4fv pointLightPosRadius_ = {"uPointLightPosRadius", this, DeferredLights::kMaxPointLights};
  Uniform4fv pointLightColor_ = {"uPointLightColor", this, DeferredLights::kMaxPointLights};
};

/*! Composite debug views. Must match `composite.fs.glsl`. */
enum class DeferredViewMode : i32 {
  Final = 0,
  Hdr,
  Albedo,
  Ao,
  Normal,
  Roughness,
  Metallic,
  Emissive,
  ShadingModel,
  Depth,
  Count,
};

/*! Composite tonemap operators. Must match `composite.fs.glsl`. */
enum class DeferredTonemap : i32 {
  None = 0,
  Reinhard,
  Aces,
  Count,
};

struct DeferredCompositeSettings {
  DeferredViewMode view = DeferredViewMode::Final;
  DeferredTonemap tonemap = DeferredTonemap::Aces;
  f32 exposure = 1;
  f32 gamma = 2.2;
  f32 near = 0.1;
  f32 far = 100;
};

/*! Fullscreen composite: tonemaps + gamma-encodes the HDR target, or
 *  visualizes a single G-buffer channel. */
class DeferredCompositeShader : public Shader {
 public:
  struct Units final {
    static constexpr GLint Hdr = 0;
    static constexpr GLint AlbedoAo = 1;
    static constexpr GLint Normal = 2;
    static constexpr GLint Material = 3;
    static constexpr GLint Depth = 4;
  };

  explicit DeferredCompositeShader(const OpenGLApi* gl) noexcept;

  /*! Upload composite uniforms. The shader must be bound. */
  void settings(const DeferredCompositeSettings& s) noexcept;

 private:
  Uniform1i hdr_ = {"uHdr", this};
  Uniform1i albedoAo_ = {"uAlbedoAo", this};
  Uniform1i normal_ = {"uNormal", this};
  Uniform1i material_ = {"uMaterial", this};
  Uniform1i depth_ = {"uDepth", this};
  Uniform1i viewMode_ = {"uViewMode", this};
  Uniform1i tonemap_ = {"uTonemap", this};
  Uniform1f exposure_ = {"uExposure", this};
  Uniform1f gamma_ = {"uGamma", this};
  Uniform1f near_ = {"uNear", this};
  Uniform1f far_ = {"uFar", this};
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEFERRED_DEFERRED_SHADERS_H_
