#version 450
#extension GL_GOOGLE_include_directive : require
#define FW_PBR
#include "lighting.glsl"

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
#include "pigment.glsl"
#include "forge.glsl"
#include "storybook.glsl"
#include "astral.glsl"

void main() {
    vec3 V = viewDirection(eyeDelta);
    vec3 face = cross(dFdx(eyeDelta), dFdy(eyeDelta));
    face = faceforward(face, -V, face);
    vec3 N = normalize(dot(smoothNormal,smoothNormal) < 1e-8 ? face : smoothNormal);
    if (dot(N,face) < 0.) N = -N;

    vec3 base = pow(max(vec3(0.), texture(baseMap,tex).rgb * material.color.rgb),vec3(1./2.2));
    float metal = material.factors.x, rough = material.factors.y;
    float value = max(max(base.r,base.g),base.b);
    float facing = max(0.,dot(N,V));
    float nl = dot(N,env.toSun.xyz);
    float visibility = env.sunlight.w > 0. ? sunlightAt(env.eye-eyeDelta) : 1.;
    int mode = int(env.atmosphereTint.x)-1;
    if (mode==ASTRAL) {
        bool lamp;
        vec3 paint=astralPaint(base,N,V,depth,visibility,tex,lamp);
        pixel=vec4(paint,lamp ? -depth : depth);
        return;
    }
    if (mode==STORYBOOK) {
        vec3 paint=pageWash(base,N,V,depth,visibility,tex);
        pixel=pageSample(paint,depth);
        return;
    }
    if (env.atmosphereTint.z>1.5 && mode<=1) {
        bool shadow;
        vec3 paint=forgeFinish(base,N,V,tex,visibility,shadow);
        pixel=vec4(paint,shadow ? -depth : depth);
        return;
    }
    if(mode>=KILN){
        vec3 pigmentColor = pigment(mode,base,N,V,depth,visibility,tex);
        pixel = vec4(pigmentColor, nl<.14 || visibility<.48 ? -depth : depth);
        return;
    }
    bool occluded = visibility < .48;
    bool shaded = nl < .14 || occluded;
    bool steel = metal > .43 && base.b >= base.r;
    bool warm = base.r > base.g*1.32;
    vec3 paint = base;
    if (steel) {
        // A narrow reflected strip breaks up the cylindrical barrel.
        paint = vec3(.34,.62,.82) * clamp(value*1.83,.68,1.27);
    } else if (metal > .65 && warm) {
        paint = vec3(1.,.69,.08);
    } else if (warm && rough < .45 && metal < .08) {
        paint = min(vec3(1.),base*vec3(1.58,1.32,1.02));
    }
    vec3 night = paint * vec3(.44,.43,.7) + vec3(.044,.027,.107);
    if (warm) night = paint * vec3(.73,.26,.35) + vec3(.045,.023,.126);
    vec3 lit = shaded ? night : paint;
    if (shaded && (nl < -.48 || (occluded && nl < -.05)))
        lit = night*vec3(.39,.44,.68);
    if (!shaded && nl > .78)
        lit = paint*1.08 + vec3(.08,.055,.023);

    vec3 H = normalize(V + env.toSun.xyz);
    float spec = dot(N,H);
    if (steel && !occluded) {
        float reflection = reflect(-V,N).y;
        if (reflection > .57) lit = mix(paint,vec3(.83,.98,1.),.55);
        if (reflection > .78 && reflection < .89) lit = vec3(.98,1.,1.);
        if (reflection < -.48) lit = vec3(.075,.082,.18);
    }
    if (!shaded && rough < .55 && spec > .966 + .038*rough)
        lit = warm ? vec3(1.,.88,.54) : vec3(.91,1.,1.);
    if (rough < .55 && facing < .20 && nl > -.12 && !occluded)
        lit = mix(paint,vec3(1.,.98,.74),.78);
    if (value < .21) lit = shaded ? vec3(.043,.036,.118) : paint*.77;
    if (rough < .15 && value > .8) { lit = vec3(1.,.98,.45); shaded = false; }

    // Separate planes of scenery and reserve the widest tonal range for the subject.
    float mist = smoothstep(10.,46.,depth);
    lit = mix(lit, vec3(1.,.73,.58), .66*mist);
    if (depth > 17.) shaded = false;
    // Opaque half-float alpha carries signed view depth until the resolve.
    pixel = vec4(clamp(lit,0.,1.), shaded ? -depth : depth);
}
