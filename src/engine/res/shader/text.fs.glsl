#version 330 core

in vec2 pUv;
in vec4 pColor;

uniform sampler2D uAtlas;
uniform float uDistanceRange;  // In texels.

out vec4 oColor;

// The atlas is a multi-channel signed distance field: the median of its channels is the distance to the glyph's edge,
// where 0.5 is the edge itself and more is inside.
float median(vec3 v) {
  return max(min(v.r, v.g), min(max(v.r, v.g), v.b));
}

void main() {
  // How many screen pixels the distance field spans here. Below one, there's too little left to anti-alias with.
  vec2 texelsPerPixel = fwidth(pUv) * vec2(textureSize(uAtlas, 0));
  float pixelRange = max(0.5 * dot(vec2(uDistanceRange), 1.0 / texelsPerPixel), 1.0);

  float pixelsInside = pixelRange * (median(texture(uAtlas, pUv).rgb) - 0.5);
  oColor = vec4(pColor.rgb, pColor.a * clamp(pixelsInside + 0.5, 0.0, 1.0));
}
