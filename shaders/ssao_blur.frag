#version 330 core
// Removes the noise of the ambient-occlusion pass. Neighbours at another distance
// belong to a different object and get no weight, so silhouettes stay sharp.
in vec2 vUv;
out vec4 FragColor;

uniform sampler2D uSource;     // r = visibility, g = distance
uniform vec2 uStep;            // one texel along x or y

void main() {
    vec2 center = texture(uSource, vUv).rg;
    float sum = center.r, weight = 1.0;
    for (int i = -3; i <= 3; ++i) {
        if (i == 0) continue;
        vec2 s = texture(uSource, vUv + float(i) * uStep).rg;
        float w = max(1.0 - abs(s.g - center.g) / (0.05 + 0.03 * center.g), 0.0) * (1.0 - abs(float(i)) * 0.2);
        sum += s.r * w;
        weight += w;
    }
    FragColor = vec4(sum / weight, center.g, 0.0, 1.0);
}
