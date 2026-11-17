#version 330 core

// Deferred geometry pass. Attribute layout matches basic.vs.glsl so existing
// Mesh VBOs can be reused.

layout (location = 0) in vec3 iPos;
layout (location = 1) in vec3 iNorm;
layout (location = 2) in vec3 iColor;
layout (location = 3) in vec2 iUv;

out vec3 pColor;
out vec3 pNormal;
out vec2 pUv;

uniform mat4 uModel = mat4(1);
uniform mat4 uView = mat4(1);
uniform mat4 uProjection = mat4(1);

void main() {
  vec4 world = uModel * vec4(iPos, 1.0);
  pNormal = mat3(transpose(inverse(uModel))) * iNorm;
  pColor = iColor;
  pUv = iUv;
  gl_Position = uProjection * uView * world;
}
