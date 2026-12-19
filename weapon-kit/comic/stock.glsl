// The view and lighting blocks both carry the scene's private atmosphere triplet.
const int KILN = 3, DRYPOINT = 4, NIGHT = 5, FROST = 6, FAULT = 7, STORYBOOK = 8, ASTRAL = 9;
const vec3 pageColor = vec3(.941,.882,.816);
// The isolated HDR pass needs a style tag for subpixel pencil strokes.
// Reserve negative red for this page only, preserving signed depth precision.
vec4 pageSample(vec3 paint,float depth) {
    return vec4(-1.-paint.r,paint.gb,depth);
}
float grain(vec2 p) {
    vec3 q = fract(p.xyx*vec3(.1093,.1031,.0973));
    q += dot(q,q.zyx+33.33);
    return fract((q.x+q.y)*q.z);
}
float wash(vec2 p) {
    vec2 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(grain(i),grain(i+vec2(1,0)),f.x),mix(grain(i+vec2(0,1)),grain(i+1.),f.x),f.y);
}
float fibre(vec2 p) {
    return .55*wash(p) + .30*wash(p*2.71) + .15*wash(p*8.22);
}
float square(float v) { return v*v; }
float sat(float v) { return clamp(v,0.,1.); }

// The two closest seeds are equidistant along a fracture.
float faultLine(vec2 cell) {
    float a=9.,b=9.;
    for(int j=-1;j<=1;j++) for(int k=-1;k<=1;k++){
        vec2 f=vec2(j,k), n=floor(cell)+f;
        vec2 delta=f-fract(cell)+vec2(grain(n),grain(n+3.1));
        float dist = dot(delta,delta);
        b=min(b,max(a,dist)); a=min(a,dist);
    }
    return b-a;
}
