#version 450
#extension GL_GOOGLE_include_directive : require
#define FW_PBR
#include "lighting.glsl"
#include "print_light.glsl"
#include "stock.glsl"
layout(set=2,binding=0) uniform sampler2D baseMap;
layout(location=0) in vec2 tex;
layout(location=1) in vec3 eyeDelta;
layout(location=2) flat in float highlight;
layout(location=3) in vec3 smoothNormal;
layout(location=0) out vec4 pixel;

#include "pigment.glsl"
void main(){
    pixel=pigment(highlight,length(eyeDelta));
}
