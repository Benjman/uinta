#version 330 core
layout (location = 0) in vec2 iPos;
layout (location = 1) in vec2 iUv;

uniform mat4 uProjection = mat4(1);

out vec2 vUv;

void main() {
  gl_Position = uProjection * vec4(iPos, -1.0, 0.5);
  vUv = iUv;
}
