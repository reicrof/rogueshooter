#version 450
#extension GL_GOOGLE_include_directive : require
// Reuse the game's paint shader. Only the near-black point lights supplied
// by the animal and freight draw calls stand in for contact shadows.
#define FW_MATERIAL
#include "base.glsl"
void main(){
    paintScene();
    vec3 pos=env.eye-eyeDelta;
    vec3 n=normalize(cross(dFdx(eyeDelta),dFdy(eyeDelta)));
    if(pixel.a<0. || env.count==0)return;
    vec3 vEye=viewDirection(eyeDelta);
    n=faceforward(n,-vEye,n);
    Surface s=surface(pixel.rgb,n,vEye,material.factors.xy,1.);
    float shade=0.;
    vec3 spill=vec3(0.);
    // Contact shadows extend beyond the light radius, so visit the full list.
    for(int i=0;i<env.count;i++){
        LocalLight lamp=lights[i];
        if(lamp.type!=0 || lamp.colorOuter.rgb!=vec3(.001)){
            if(lamp.type==4) spill+=rectLight(lamp,pos,n,s);
            else if(lamp.type==3) spill+=lineLight(lamp,pos,n,s);
            else spill+=punctualLight(lamp,pos,n,s);
            continue;
        }
        if(abs(n.y)<.97)continue;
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
