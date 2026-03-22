#version 330 core

layout (location = 0) in vec3 iPos;
layout (location = 1) in vec2 iUv;
layout (location = 2) in vec4 iColor;

uniform mat4 uViewProjection;

out vec2 pUv;
out vec4 pColor;

void main() {
  gl_Position = uViewProjection * vec4(iPos, 1.0);
  pUv = iUv;
  pColor = iColor;
}
