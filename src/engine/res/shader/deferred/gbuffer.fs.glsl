#version 330 core

// Deferred geometry pass. Writes three render targets:
//
//   RT0 (SRGB8_ALPHA8): albedo.rgb, a = ambient occlusion
//   RT1 (RGBA16F):      world normal.xyz, w = emissive intensity
//   RT2 (RGBA8):        roughness, metallic, reserved, shadingModel / 255
//
// GL_FRAMEBUFFER_SRGB is off during this pass, so albedo (authored in sRGB)
// is stored as-is and decoded to linear by the hardware when sampled.

in vec3 pColor;
in vec3 pNormal;
in vec2 pUv;

layout (location = 0) out vec4 oAlbedoAo;
layout (location = 1) out vec4 oNormal;
layout (location = 2) out vec4 oMaterial;

uniform vec3 uAlbedo = vec3(1.0);
uniform float uRoughness = 0.5;
uniform float uMetallic = 0.0;
uniform float uAo = 1.0;
uniform float uEmissive = 0.0;
uniform int uShadingModel = 1;
uniform int uUseVertexColor = 1;

void main() {
  vec3 albedo = uAlbedo;
  if (uUseVertexColor != 0) {
    albedo *= pColor;
  }
  vec3 n = normalize(pNormal);
  if (!gl_FrontFacing) {
    n = -n;
  }
  oAlbedoAo = vec4(clamp(albedo, 0.0, 1.0), uAo);
  oNormal = vec4(n, uEmissive);
  oMaterial = vec4(uRoughness, uMetallic, 0.0, float(uShadingModel) / 255.0);
}
