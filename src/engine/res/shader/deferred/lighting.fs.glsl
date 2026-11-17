#version 330 core

// Deferred lighting pass. Reconstructs world position from depth, then
// accumulates a Cook-Torrance (GGX / Smith / Schlick) BRDF for one directional
// light and up to kMaxPointLights point lights into the HDR target.
//
// Albedo arrives already linear: RT0 is an sRGB texture, so sampling decodes
// it. Do not apply a manual gamma decode here.

in vec2 pUv;

layout (location = 0) out vec4 oColor;

uniform sampler2D uAlbedoAo;
uniform sampler2D uNormal;
uniform sampler2D uMaterial;
uniform sampler2D uDepth;

uniform mat4 uInvViewProjection;
uniform vec3 uCameraPos;

uniform vec3 uDirLightDir;       // normalized, points from the light into the scene
uniform vec3 uDirLightRadiance;  // color * intensity
uniform vec3 uAmbient;           // color * intensity

// Must match DeferredLights::kMaxPointLights.
const int kMaxPointLights = 32;
uniform int uPointLightCount;
uniform vec4 uPointLightPosRadius[kMaxPointLights];  // xyz = position, w = radius
uniform vec4 uPointLightColor[kMaxPointLights];      // rgb = color * intensity

const int kShadingBackground = 0;
const int kShadingLit = 1;
const int kShadingUnlit = 2;

const float PI = 3.14159265359;

float distributionGgx(float nDotH, float roughness) {
  float a = roughness * roughness;
  float a2 = a * a;
  float d = nDotH * nDotH * (a2 - 1.0) + 1.0;
  return a2 / max(PI * d * d, 1e-7);
}

float geometrySchlickGgx(float nDotX, float k) {
  return nDotX / (nDotX * (1.0 - k) + k);
}

float geometrySmith(float nDotV, float nDotL, float roughness) {
  float r = roughness + 1.0;
  float k = (r * r) / 8.0;
  return geometrySchlickGgx(nDotV, k) * geometrySchlickGgx(nDotL, k);
}

vec3 fresnelSchlick(float cosTheta, vec3 f0) {
  return f0 + (1.0 - f0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Outgoing radiance for unit incoming radiance from direction L.
vec3 brdf(vec3 N, vec3 V, vec3 L, vec3 albedo, vec3 f0, float roughness, float metallic) {
  float nDotL = max(dot(N, L), 0.0);
  if (nDotL <= 0.0) {
    return vec3(0.0);
  }
  vec3 H = normalize(V + L);
  float nDotV = max(dot(N, V), 1e-4);
  float nDotH = max(dot(N, H), 0.0);
  float hDotV = max(dot(H, V), 0.0);

  float D = distributionGgx(nDotH, roughness);
  float G = geometrySmith(nDotV, nDotL, roughness);
  vec3 F = fresnelSchlick(hDotV, f0);

  vec3 specular = (D * G * F) / max(4.0 * nDotV * nDotL, 1e-4);
  vec3 kd = (vec3(1.0) - F) * (1.0 - metallic);
  return (kd * albedo / PI + specular) * nDotL;
}

void main() {
  float depth = texture(uDepth, pUv).r;
  if (depth >= 1.0) {
    discard;  // Background: keep the lighting target's clear color.
  }

  vec4 albedoAo = texture(uAlbedoAo, pUv);
  vec4 normalEmissive = texture(uNormal, pUv);
  vec4 material = texture(uMaterial, pUv);

  int shadingModel = int(material.a * 255.0 + 0.5);
  if (shadingModel == kShadingBackground) {
    discard;
  }

  vec3 albedo = albedoAo.rgb;
  float emissive = normalEmissive.w;

  if (shadingModel == kShadingUnlit) {
    oColor = vec4(albedo * emissive, 1.0);
    return;
  }

  float ao = albedoAo.a;
  vec3 N = normalize(normalEmissive.xyz);
  float roughness = clamp(material.r, 0.04, 1.0);
  float metallic = clamp(material.g, 0.0, 1.0);

  vec4 ndc = vec4(pUv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
  vec4 world = uInvViewProjection * ndc;
  vec3 P = world.xyz / world.w;
  vec3 V = normalize(uCameraPos - P);

  vec3 f0 = mix(vec3(0.04), albedo, metallic);

  vec3 color = brdf(N, V, -uDirLightDir, albedo, f0, roughness, metallic) * uDirLightRadiance;

  int count = min(uPointLightCount, kMaxPointLights);
  for (int i = 0; i < count; ++i) {
    vec3 toLight = uPointLightPosRadius[i].xyz - P;
    float radius = uPointLightPosRadius[i].w;
    float dist2 = dot(toLight, toLight);
    if (dist2 >= radius * radius) {
      continue;
    }
    float dist = sqrt(dist2);
    vec3 L = toLight / max(dist, 1e-4);
    // Windowed inverse-square falloff (Karis 2013): reaches zero at radius.
    float ratio = dist / radius;
    float ratio2 = ratio * ratio;
    float window = clamp(1.0 - ratio2 * ratio2, 0.0, 1.0);
    float attenuation = (window * window) / (dist2 + 1.0);
    color += brdf(N, V, L, albedo, f0, roughness, metallic) * uPointLightColor[i].rgb * attenuation;
  }

  color += uAmbient * albedo * ao;
  color += albedo * emissive;

  oColor = vec4(color, 1.0);
}
