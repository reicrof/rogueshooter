#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"
#include "stock.glsl"
#include "inversion.glsl"
layout(location=0) out vec4 color;
void main() {
    vec2 p=2.*gl_FragCoord.xy/screen.viewport.xy-1.;
    vec3 d=screen.forward.xyz+p.x*screen.right.xyz*screen.right.w-p.y*screen.up.xyz*screen.up.w;
    color=screen.tint.x<.1 ? vec4(screen.tint.rgb,1.) : vec4(shiftSky(normalize(d),screen.tint.y),600.);
}
