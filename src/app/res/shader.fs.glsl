#version 330 core
in vec2 vUv;

out vec4 oColor;

uniform sampler2D uTexture;

void main() {
  oColor = texture(uTexture, vUv);
}
