#version 450
#extension GL_GOOGLE_include_directive : require
#include "view.glsl"
#include "stock.glsl"
#include "paper.glsl"
#include "inversion.glsl"
layout(location=0) out vec4 color;
void main() {
    vec2 p=2.*gl_FragCoord.xy/screen.viewport.xy-1.;
    vec3 d=screen.forward.xyz+p.x*screen.right.xyz*screen.right.w-p.y*screen.up.xyz*screen.up.w;
    vec3 ray=normalize(d);
    vec3 sky=shiftSky(ray,screen.tint.y);
    if(screen.tint.x>3.5) sky=sky*vec3(.60,.69,.98)+vec3(.014,.012,.073);
    else if(screen.tint.x>2.5) sky=sky*vec3(1.14,.70,.58)+vec3(.073,.012,.03);
    else if(screen.tint.x>1.5) sky=sky*vec3(.77,.98,1.08)+vec3(.012,.06,.054);
    // At infinity only rotation matters. Blend axis projections so there
    // is no wrap seam at the horizon or pinching at the poles.
    float span=max(length(dFdx(ray)),length(dFdy(ray)));
    vec3 axis=ray*ray;
    PrintSettings print=printSettings(screen.tint.z);
    vec3 tooth=vec3(paperNoise(ray.yz,span,print.grainPixels),
                    paperNoise(ray.zx,span,print.grainPixels),
                    paperNoise(ray.xy,span,print.grainPixels));
    sky+=.092*dot(normalize(axis*axis),tooth)*print.intensity;
    // Fractional red selects a flat inspection backdrop. Districts begin at 1.
    color=screen.tint.x<1. ? vec4(screen.tint.rgb,1.) : vec4(sky,600.);
}
