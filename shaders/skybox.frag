#version 450
layout(location = 0) in vec3 texDir;
layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outEmissive;

layout(set = 1, binding = 0) uniform samplerCube skybox;

void main() {
    vec3 color = texture(skybox, normalize(texDir)).rgb;

    const float exposure = 0.5;
    color *= exposure;
    color = clamp((color * (2.51 * color + 0.03)) / (color * (2.43 * color + 0.59) + 0.14), 0.0, 1.0);

    outColor = vec4(color, 1.0);
    outEmissive = vec4(0.0, 0.0, 0.0, 1.0);
}
