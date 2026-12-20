#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"
#include "stock.glsl"
#include "inversion.glsl"
layout(location=0) out vec4 color;
void main() {
    vec2 p=2.*gl_FragCoord.xy/screen.viewport.xy-1.;
    vec3 d=screen.forward.xyz+p.x*screen.right.xyz*screen.right.w-p.y*screen.up.xyz*screen.up.w;
    vec3 sky=shiftSky(normalize(d),screen.tint.y);
    if(screen.tint.x>3.5) sky=sky*vec3(.60,.69,.98)+vec3(.014,.012,.073);
    else if(screen.tint.x>2.5) sky=sky*vec3(1.14,.70,.58)+vec3(.073,.012,.03);
    else if(screen.tint.x>1.5) sky=sky*vec3(.77,.98,1.08)+vec3(.012,.06,.054);
    color=screen.tint.x<.1 ? vec4(screen.tint.rgb,1.) : vec4(sky,600.);
}
