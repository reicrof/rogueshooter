#version 450
#extension GL_GOOGLE_include_directive : require
#include "closeup.glsl"
#include "pigment.glsl"
// The new debris atlas reserves the first 5% for the existing palette.
// Below it are continuous UVs for the exposed globe and the recessed husk.
vec4 tissue(){
    vec3 n=normalize(smoothNormal), v=normalize(eyeDelta);
    if(dot(n,v)<0.) n=-n;
    vec3 key=normalize(vec3(-.61,.83,.29));
    vec3 base=pow(max(texture(baseMap,tex).rgb,vec3(0)),vec3(1./2.2));
    float sun=dot(n,key);
    float light=.45*smoothstep(-.08,.19,sun)+.55*max(sun,0.);
    vec3 color=vec3(.021,.011,.033)+base*(vec3(.62,.52,.67)+light*vec3(.57,.55,.45));
    // Keep bright reflected flecks on the raised fibres. Nothing here emits.
    float wet=smoothstep(.26,.78,max(base.r,max(base.g,base.b)));
    float spec=pow(max(0.,dot(n,normalize(v+key))),26.);
    float glaze=smoothstep(.5,.84,max(base.r,max(base.g,base.b)));
    color+=glaze*glaze*vec3(.12,.12,.13);
    float rim=1.-smoothstep(.05,.46,dot(n,v));
    color+=vec3(1.,.85,.76)*(.47*spec+.12*rim)*wet;
    vec3 world=env.eye-eyeDelta;
    color=color*mix(.48,1.,printOutdoor(world,n))+printLamps(base,world,n,v);
    return vec4(color,depth);
}
void main(){
    // Roughness .713 marks the palette material created by fracture.py.
    if(abs(material.factors.y-.714)<.0001 && textureSize(baseMap,0)==ivec2(256,8)) {
        vec3 dye=pow(max(textureLod(baseMap,tex,0.).rgb,vec3(0)),vec3(1./2.2));
        float sheen=max(0.,dot(normalize(smoothNormal),normalize(vec3(-.6,.72,.38))));
        int slot=int(16.*tex.x);
        pixel=vec4(dye*(.87+.18*sheen),slot>=3?-depth:depth);
    } else if(abs(material.factors.y-.713)<.0001 && textureSize(baseMap,0)==ivec2(384,768))
        pixel=tex.y<.05 ? pigment(0.,depth) : tissue();
    else if(abs(material.factors.y-.713)<.0001 && textureSize(baseMap,0)==ivec2(256,8))
        pixel=pigment(0.,depth);
    else
        backdrop();
}
