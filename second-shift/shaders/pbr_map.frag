#version 450
#extension GL_GOOGLE_include_directive : require
#define FW_PBR
#include "lighting.glsl"
#include "print_light.glsl"

// Same material and varying layout as the engine's non-probe part pipeline.
// Albedo is linear. Art direction below works in display values.
layout(set=2,binding=0) uniform sampler2D baseMap;
layout(set=3,binding=1,std140) uniform Material {
    vec4 color;
    vec4 factors;
    vec3 emission;
    uint flags;
} material;
layout(location=0) in vec2 tex;
layout(location=1) in vec3 eyeDelta;
layout(location=2) in float depth;
layout(location=3) in vec3 smoothNormal;
layout(location=0) out vec4 pixel;
#include "stock.glsl"
#include "paper.glsl"
#include "shift.glsl"
#include "courier.glsl"
#include "frontier.glsl"

void main() {
    vec3 V = viewDirection(eyeDelta);
    vec3 face = cross(dFdx(eyeDelta), dFdy(eyeDelta));
    face = faceforward(face, -V, face);
    vec3 N = normalize(dot(smoothNormal,smoothNormal) < 1e-8 ? face : smoothNormal);
    if (dot(N,face) < 0.) N = -N;

    vec3 paint = texture(baseMap,tex).rgb;
    if (abs(material.factors.y-.727)<.0001) {
        vec3 pigment = pow(material.color.rgb,vec3(1./2.2));
        pixel=vec4(frontierPaint(pigment,N,V,tex,material.factors.x,paint.r),depth);
        return;
    }
    if (abs(material.factors.y-.715)<.0001) {
        vec3 pigment = pow(material.color.rgb,vec3(1./2.2));
        pixel=vec4(courierPaint(pigment,N,V,tex,material.factors.x,paint.r),depth);
        return;
    }
    vec3 base = pow(max(vec3(0.), paint * material.color.rgb),vec3(1./2.2));
    if (abs(material.factors.y-.719)<.0001) {
        pixel=vec4(courierCloth(base,N,V,tex,material.factors.x),depth);
        return;
    }
    float visibility = env.sunlight.w > 0. ? sunlightAt(env.eye-eyeDelta) : 1.;
    bool emit;
    vec3 color=shiftPaint(base,N,V,visibility,tex,emit);
    if (!emit) color *= mix(.48,1.,printOutdoor(env.eye-eyeDelta,N));
    // Paper UVs move with the geometry, including the train and Inspectors.
    color+=surfaceGrain(tex,depth,printSettings(env.atmosphereTint.z))*(emit ? .35 : 1.);
    pixel=vec4(color,emit ? -depth : depth);
}
