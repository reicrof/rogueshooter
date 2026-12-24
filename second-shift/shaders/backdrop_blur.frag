#version 450

layout(location=0) in vec2 uv;
layout(location=0) out vec4 pixel;
layout(set=2, binding=0) uniform sampler2D previous;
layout(set=3, binding=0, std140) uniform Blur {
    vec2 axis;
    float strength;
    float unused;
} blur;

void main() {
    vec2 size = vec2(textureSize(previous, 0));
    vec2 stepUV = blur.axis * blur.strength * (size.y / 720.0) / size;

    // Gaussian with sigma 4.2 at 720p. Each bilinear tap combines two neighbors.
    const float offsets[6] = float[](1.478754, 3.450559, 5.422678, 7.395280, 9.368525, 11.342555);
    const float weights[6] = float[](0.177643, 0.134335, 0.081233, 0.039279, 0.015186, 0.004694);
    vec3 color = texture(previous, uv).rgb * 0.095258;
    for (int i = 0; i < 6; ++i) {
        vec2 delta = offsets[i] * stepUV;
        color += (texture(previous, uv + delta).rgb + texture(previous, uv - delta).rgb) * weights[i];
    }

    pixel = vec4(color, 1.0);
}
