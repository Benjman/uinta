#version 330 core

uniform mat4 uProjection = mat4(1);
uniform vec2 uOffset = vec2(0);
uniform float uRotation = 0;

layout(location = 0) in vec2 iPos;
layout(location = 1) in vec3 iColor;

out vec3 vColor;

void main() {
  float s = sin(uRotation);
  float c = cos(uRotation);
  vec2 pos = mat2(c, s, -s, c) * iPos + uOffset;
  gl_Position = uProjection * vec4(pos, 0.0, 1.0);
  vColor = iColor;
}
