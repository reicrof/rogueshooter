#version 450
#extension GL_GOOGLE_include_directive : require
#include "closeup.glsl"
#include "pigment.glsl"
void main(){
    // Roughness .713 marks the palette material created by fracture.py.
    if(abs(material.factors.y-.714)<.0001 && textureSize(baseMap,0)==ivec2(256,8)) {
        vec3 dye=pow(max(textureLod(baseMap,tex,0.).rgb,vec3(0)),vec3(1./2.2));
        float sheen=max(0.,dot(normalize(smoothNormal),normalize(vec3(-.6,.72,.38))));
        int slot=int(16.*tex.x);
        pixel=vec4(dye*(.87+.18*sheen),slot>=3?-depth:depth);
    } else if(abs(material.factors.y-.713)<.0001 && textureSize(baseMap,0)==ivec2(256,8))
        pixel=pigment(0.,depth);
    else
        backdrop();
}
