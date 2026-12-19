#version 450
#extension GL_GOOGLE_include_directive : require
#include "stock.glsl"
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2,binding=0) uniform sampler2D scene;
layout(set=3,binding=0,std140) uniform Print { float flash; } settings;
vec3 glow(vec2 p) {
    vec4 src=texture(scene,p);
    return src.rgb*smoothstep(.47,.56,src.a);
}
void main() {
    vec4 src=texture(scene,uv);
    vec2 size=vec2(textureSize(scene,0)),px=size.y/830./size;
    vec2 p=gl_FragCoord.xy;
    float seed=grain(floor(p));
    vec2 d=vec2(cos(seed*6.283),sin(seed*6.283));
    vec3 light=vec3(0.);
    for(int i=0;i<16;i++){
        float t=(float(i)+.4)/16.;
        d=mat2(-.73737,.67549,-.67549,-.73737)*d;
        light+=glow(uv+d*px*(1.2+32.*t*t))*(1.-.68*t);
    }
    float edge=src.a>=.5 ? 0. : src.a/.46;
    vec3 c=mix(src.rgb,vec3(.122,.086,.147),.32*smoothstep(.32,.98,edge));
    c+=light*vec3(.071,.056,.043)*(1.-.82*c);
    float fleck=grain(floor(p.yx)+18.7),dust=wash(p*.52);
    float ink=seed+.58*fleck+.41*dust-.995;
    c+=ink*(.082+.049*smoothstep(.1,.78,c.g));
    c+=vec3(.171,.136,.131)*smoothstep(.971,.998,seed)*smoothstep(.6,.93,fleck);
    c*=1.-.29*dot(uv-.5,uv-.5);
    if(settings.flash>0.) c+=vec3(.57,.273,.1)*settings.flash*exp(-6.*length(uv-vec2(.555,.557)));
    pixel=vec4(c,1.);
}
