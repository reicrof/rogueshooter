#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2,binding=0) uniform sampler2D source;
struct Wire { vec4 bounds; vec4 v[8]; };
layout(set=3,binding=0,std140) uniform Colliders {
    vec4 camera; // half width and height, orthographic flag, live shape count
    Wire shapes[54];
};

void main() {
    vec2 size = vec2(textureSize(source,0));
    vec2 p = uv*size;
    float width = clamp(size.y/850.,.8,1.8);
    vec3 ink = texture(source,uv).rgb;
    float box = 0., hidden = 0., ball = 0., shadow = 0.;
    for (int j=0; j<int(camera.w); ++j) {
        vec4 b = shapes[j].bounds;
        if (any(lessThan(p,b.xy*size-4.)) || any(greaterThan(p,b.zw*size+4.))) continue;
        vec4 core = shapes[j].v[0];
        if (core.w > 0.) {
            // Tangent contour plus two great circles on the near hemisphere.
            vec2 pt = (uv*2.-1.)*vec2(1.,-1.)*camera.xy;
            vec3 ray = camera.z>0. ? vec3(0.,0.,1.) : normalize(vec3(pt,1.));
            vec3 c = core.xyz - (camera.z>0. ? vec3(pt,0.) : vec3(0.));
            vec3 radial = ray*dot(c,ray)-c;
            float r = length(radial);
            float px = (2.*camera.y/size.y)*(camera.z>0. ? 1. : c.z);
            float d = abs(r-core.w)/px;
            float ring = 1.-smoothstep(width*.75,width*1.95,d);
            if (r < core.w) {
                vec3 f = radial-ray*sqrt(max(0.,core.w*core.w-r*r));
                float arc = min(abs(dot(f,shapes[j].v[1].xyz)),abs(dot(f,shapes[j].v[2].xyz)))/px;
                ring = max(ring,.74*(1.-smoothstep(.2*width,1.2*width,arc)));
                shadow = max(shadow,.65*(1.-smoothstep(width,2.5*width,arc)));
            }
            ball = max(ball,ring);
            shadow = max(shadow,1.-smoothstep(1.7*width,3.*width,d));
        } else {
            // Each edge toggles one corner bit. If the endpoints share no
            // camera-facing plane the edge is on the far side of the box.
            for (int axis=1; axis<=4; axis*=2)
            for (int i=0; i<8; ++i) {
                if ((i&axis)!=0) continue;
                vec3 v = shapes[j].v[i].xyz, w = shapes[j].v[i+axis].xyz;
                vec2 edge = (w.xy-v.xy)*size;
                vec2 a = p-v.xy*size;
                float t = clamp(dot(edge,a)/max(dot(edge,edge),.0001),0.,1.);
                float d = length(a-t*edge);
                if ((int(v.z)&int(w.z))!=0) {
                    box = max(box,1.-smoothstep(.35*width,1.45*width,d));
                    shadow = max(shadow,1.-smoothstep(width,2.6*width,d));
                } else if (fract(t*length(edge)/(8.*width))<.55) {
                    hidden = max(hidden,1.-smoothstep(.1*width,1.2*width,d));
                }
            }
        }
    }
    ink = mix(ink,vec3(.021,.048,.11),shadow*.78);
    ink = mix(ink,vec3(.27,1.,.86),max(box,.57*hidden));
    pixel = vec4(mix(ink,vec3(1.,.82,.25),ball),1.);
}
