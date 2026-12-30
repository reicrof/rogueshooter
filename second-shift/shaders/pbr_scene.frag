#version 450
#extension GL_GOOGLE_include_directive : require
#define FW_PBR
#include "lighting.glsl"
#include "print_light.glsl"
#include "stock.glsl"
#include "paper.glsl"
layout(location=0) in vec3 n;
layout(location=1) in vec2 tex;
layout(location=2) flat in vec4 paint;
layout(location=3) in float depth;
layout(location=4) in vec3 world;
layout(location=0) out vec4 pixel;

void main(){
    // The encounter supplies the two safety shutters and moving objective.
    vec3 normal=normalize(n);
    float key=max(0.,dot(normal,env.toSun.xyz));
    bool glow=paint.w>2.5;
    vec3 c;
    if(glow) {
        c=paint.g>paint.r ? vec3(.459,1.,.866) : vec3(1.,.769,.31);
    } else {
        vec2 panel=abs(normal.x)>.8 ? world.zy : world.xy;
        float seam=smoothstep(.4,.48,abs(fract(panel.y*4.)-.5));
        float band=1.-smoothstep(.18,.19,abs(world.y-1.49));
        float hazard=step(.5,fract((panel.x+panel.y)*1.3));
        c=mix(vec3(.627,.241,.221),mix(vec3(.97,.76,.47),vec3(.214,.15,.219),hazard),band);
        c*=.763+.21*key-.16*seam+.14*fibre(panel*vec2(14.,2.));
    }
    c+=surfaceGrain(tex,depth,printSettings(env.atmosphereTint.z))*(glow ? .35 : 1.);
    if (!glow) c=c*mix(.48,1.,printOutdoor(world,normal))+printLamps(c,world,normal,viewDirection(env.eye-world));
    pixel=vec4(c,glow ? -depth : depth);
}
