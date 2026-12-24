#version 450

layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2, binding=0) uniform sampler2D previous;
layout(set=3, binding=0, std140) uniform Grade {
    float mixAmount;
    float desaturation;
    float exposure;
    float edgeDarkening;
} grade;

void main() {
    vec3 scene = texture(previous, uv).rgb;
    float luminance = dot(scene, vec3(0.2126, 0.7152, 0.0722));
    vec3 toned = mix(scene, vec3(luminance), grade.desaturation);
    toned = toned * vec3(0.87, 0.98, 1.03) * grade.exposure + vec3(0.009, 0.023, 0.028);

    float edge = smoothstep(0.22, 1.30, length(2.0 * uv - 1.0));
    toned *= 1.0 - grade.edgeDarkening * edge;
    pixel = vec4(mix(scene, toned, grade.mixAmount), 1.0);
}
