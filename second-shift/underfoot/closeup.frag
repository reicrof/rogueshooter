#version 450
#extension GL_GOOGLE_include_directive : require
// Reuse the game's paint shader. In this viewer each local light also
// supplies a soft contact shadow under the animal on nearby flat surfaces.
#define FW_MATERIAL
#include "base.glsl"
void main(){
    paintScene();
    vec3 pos=env.eye-eyeDelta;
    vec3 n=normalize(cross(dFdx(eyeDelta),dFdy(eyeDelta)));
    if(abs(n.y)<.97 || pixel.a<0.)return;
    float shade=0.;
    vec3 spill=vec3(0.);
    // Contact shadows extend beyond the light radius, so visit the full list.
    for(int i=0;i<env.count;i++){
        LocalLight lamp=lights[i];
        vec3 v=pos-lamp.positionRadius.xyz;
        if(v.y>-.003)continue;
        float radius=lamp.positionRadius.w;
        float drop=-v.y/radius;
        float u=length(v.xz)/radius;
        shade=max(shade,.67*exp(-u*u*9./(1.+drop*3.)-2.67*drop));
        spill+=lamp.colorOuter.xyz*exp(-10.*dot(v,v)/(radius*radius));
    }
    pixel.rgb=mix(pixel.rgb,vec3(.091,.054,.123),shade)+spill;
}
