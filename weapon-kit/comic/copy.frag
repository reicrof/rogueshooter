#version 450
// Capture only. Keep the completed ink pass available for readback.
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2,binding=0) uniform sampler2D scene;
void main() { pixel = texture(scene,uv); }
