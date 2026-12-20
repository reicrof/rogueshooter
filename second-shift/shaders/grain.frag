#version 450
// Surface grain is applied before the ink resolve, while depth is available.
// This pass receives ink and emission in alpha and finishes the print.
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
    vec2 d=vec2(1.,0.);
    vec3 light=vec3(0.);
    for(int i=0;i<16;i++){
        float t=(float(i)+.4)/16.;
        d=mat2(-.73737,.67549,-.67549,-.73737)*d;
        light+=glow(uv+d*px*(1.2+32.*t*t))*(1.-.68*t);
    }
    float edge=src.a>=.5 ? 0. : src.a/.46;
    vec3 c=mix(src.rgb,vec3(.122,.086,.147),.32*smoothstep(.32,.98,edge));
    c+=light*vec3(.071,.056,.043)*(1.-.82*c);
    c*=1.-.29*dot(uv-.5,uv-.5);
    if(settings.flash>0.) c+=vec3(.57,.273,.1)*settings.flash*exp(-6.*length(uv-vec2(.555,.557)));
    pixel=vec4(c,1.);
}
