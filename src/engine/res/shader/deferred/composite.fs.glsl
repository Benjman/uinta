#version 330 core

// Deferred composite. Tonemaps + gamma-encodes the HDR lighting result, or
// visualizes a single G-buffer channel for debugging.
//
// View modes (DeferredViewMode):
//   0 Final  1 HDR  2 Albedo  3 AO  4 Normal  5 Roughness  6 Metallic
//   7 Emissive  8 ShadingModel  9 Depth
// Tonemap operators (DeferredTonemap):
//   0 None  1 Reinhard  2 ACES (fitted)

in vec2 pUv;

layout (location = 0) out vec4 oColor;

uniform sampler2D uHdr;
uniform sampler2D uAlbedoAo;
uniform sampler2D uNormal;
uniform sampler2D uMaterial;
uniform sampler2D uDepth;

uniform int uViewMode;
uniform int uTonemap;
uniform float uExposure = 1.0;
uniform float uGamma = 2.2;
uniform float uNear = 0.1;
uniform float uFar = 100.0;

const mat3 AcesInput = mat3(
  0.59719, 0.07600, 0.02840,
  0.35458, 0.90834, 0.13383,
  0.04823, 0.01566, 0.83777);

const mat3 AcesOutput = mat3(
   1.60475, -0.10208, -0.00327,
  -0.53108,  1.10813, -0.07276,
  -0.07367, -0.00605,  1.07602);

vec3 rrtAndOdtFit(vec3 v) {
  vec3 a = v * (v + 0.0245786) - 0.000090537;
  vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
  return a / b;
}

vec3 aces(vec3 c) {
  c = AcesInput * c;
  c = rrtAndOdtFit(c);
  c = AcesOutput * c;
  return clamp(c, 0.0, 1.0);
}

vec3 reinhard(vec3 c) {
  return c / (c + vec3(1.0));
}

vec3 encode(vec3 c) {
  return pow(clamp(c, 0.0, 1.0), vec3(1.0 / uGamma));
}

float linearizeDepth(float d) {
  float z = d * 2.0 - 1.0;
  return (2.0 * uNear * uFar) / (uFar + uNear - z * (uFar - uNear));
}

void main() {
  vec3 color;

  if (uViewMode == 0) {
    vec3 hdr = max(texture(uHdr, pUv).rgb, vec3(0.0)) * uExposure;
    if (uTonemap == 1) {
      hdr = reinhard(hdr);
    } else if (uTonemap == 2) {
      hdr = aces(hdr);
    }
    color = encode(hdr);
  } else if (uViewMode == 1) {
    color = encode(texture(uHdr, pUv).rgb * uExposure);
  } else if (uViewMode == 2) {
    // RT0 is sRGB; sampling returns linear, so re-encode for display.
    color = encode(texture(uAlbedoAo, pUv).rgb);
  } else if (uViewMode == 3) {
    color = vec3(texture(uAlbedoAo, pUv).a);
  } else if (uViewMode == 4) {
    vec3 n = texture(uNormal, pUv).xyz;
    color = dot(n, n) > 0.0 ? normalize(n) * 0.5 + 0.5 : vec3(0.0);
  } else if (uViewMode == 5) {
    color = vec3(texture(uMaterial, pUv).r);
  } else if (uViewMode == 6) {
    color = vec3(texture(uMaterial, pUv).g);
  } else if (uViewMode == 7) {
    float e = max(texture(uNormal, pUv).w, 0.0);
    color = vec3(e / (1.0 + e));
  } else if (uViewMode == 8) {
    int model = int(texture(uMaterial, pUv).a * 255.0 + 0.5);
    if (model == 1) {
      color = vec3(0.2, 0.8, 0.3);
    } else if (model == 2) {
      color = vec3(0.9, 0.3, 0.8);
    } else {
      color = vec3(0.0);
    }
  } else if (uViewMode == 9) {
    float d = texture(uDepth, pUv).r;
    color = d >= 1.0 ? vec3(1.0) : vec3(clamp(linearizeDepth(d) / uFar, 0.0, 1.0));
  } else {
    color = vec3(1.0, 0.0, 1.0);
  }

  oColor = vec4(color, 1.0);
}
