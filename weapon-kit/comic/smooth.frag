#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2,binding=0) uniform sampler2D source;
float luma(vec3 c) { return dot(c,vec3(.299,.587,.114)); }

void main() {
    vec2 texel = 1. / vec2(textureSize(source,0));
    vec3 c = texture(source,uv).rgb;
    vec3 n = textureOffset(source,uv,ivec2(0,-1)).rgb;
    vec3 s = textureOffset(source,uv,ivec2(0, 1)).rgb;
    vec3 w = textureOffset(source,uv,ivec2(-1,0)).rgb;
    vec3 e = textureOffset(source,uv,ivec2(1,0)).rgb;
    vec2 slope = vec2(luma(e-w),luma(s-n));
    float strength = length(slope);
    pixel = vec4(c,1.);
    if (strength < .15) return;

    // Trace along a diagonal stair step. At a one-pixel detail or a corner
    // the long taps can hit unrelated surfaces, so limit them by local contrast.
    vec2 along = vec2(-slope.y,slope.x)*texel/strength;
    vec3 soft = .5*(textureLod(source,uv+along*.68,0.).rgb+textureLod(source,uv-along*.68,0.).rgb);
    vec3 span = .5*(textureLod(source,uv+along*1.56,0.).rgb+textureLod(source,uv-along*1.56,0.).rgb);
    float agree = 1.-smoothstep(.12,.36,abs(luma(span-soft)));
    vec3 blended = mix(soft,span,agree*.42);
    pixel.rgb = mix(c,blended,.82*smoothstep(.15,.42,strength));
}
