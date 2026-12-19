#version 450
// Depth-aware ink resolve. No bloom or filmic curve in this palette.
layout(set=2,binding=0) uniform sampler2D scene;
layout(location=0) out vec4 pixel;

vec4 sampleAt(ivec2 p) {
    return texelFetch(scene,clamp(p,ivec2(0),textureSize(scene,0)-1),0);
}

// A fine line goes on the farther side of a depth break. A much lighter
// stroke picks out creases in the washes. Keep alpha linear so it can be
// resampled off-centre to vary pencil pressure in the next pass.
vec4 pencilResolve(ivec2 p,vec4 c) {
    float z=c.a;
    float line=0.;
    for(int j=0;j<4;j++) {
        ivec2 axis=ivec2[4](ivec2(0,1),ivec2(1,0),ivec2(1,1),ivec2(-1,1))[j];
        vec4 a=sampleAt(p-axis), b=sampleAt(p+axis);
        float closest=min(a.a,b.a);
        float scale=max(.0036,.004*min(z,closest))*length(vec2(axis));
        float bend=abs(2.*z-a.a-b.a);
        float contour=smoothstep(scale,scale*4.,min(z-closest,bend));
        float inside=smoothstep(scale*2.,scale*7.,max(a.a,b.a)-z);
        float fold=max(length(a.rgb-c.rgb),length(b.rgb-c.rgb));
        float crease=.425*smoothstep(.049,.242,fold)*float(z<590.);
        float fade=1.-.93*smoothstep(4.5,19.,min(z,closest));
        float mark=max(crease,max(contour,inside*.18));
        line=max(line,mark*fade*(j<2 ? 1. : .48));
    }
    return vec4(-1.-c.r,c.gb,line);
}

void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 c = sampleAt(p);
    if (c.r<=-1.) {
        pixel=pencilResolve(p,c);
        return;
    }
    float z = abs(c.a);
    float ink = 0.;
    const ivec2 axes[4] = ivec2[](ivec2(1,0),ivec2(0,1),ivec2(1,1),ivec2(-1,1));
    int stepSize = max(1,int(round(float(textureSize(scene,0).y)/405.)));
    for (int j=0;j<4;j++) {
        ivec2 delta = axes[j] * (j<2 ? stepSize : max(1,stepSize-1));
        vec4 a = sampleAt(p+delta), b = sampleAt(p-delta);
        float left = abs(a.a), right = abs(b.a), nearZ = min(left,right);
        // Reject the linear depth gradient on a continuous slanted surface.
        float bend = abs(left+right-2.*z);
        float k = max(.018,.014*z) * length(vec2(delta))*.55;
        float outside = smoothstep(k,2.8*k,min(z-nearZ,bend));
        float inside = smoothstep(4.*k,12.*k,max(left,right)-z);
        float silhouette = max(outside,inside*.73);
        float fade = 1.-.73*smoothstep(7.,29.,min(nearZ,z));
        ink = max(ink,silhouette*fade);
    }
    // Two disjoint alpha intervals store the ink weight plus the shadow flag.
    float packed = .46*ink + (c.a < 0. ? .54 : 0.);
    pixel = vec4(c.rgb,packed);
}
