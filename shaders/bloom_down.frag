#version 330 core
// =============================================================================
//  BLOOM step 1 - halve the image size with a wide 13-sample filter.
//  The first pass also extracts the glow: colour * self-illumination (alpha).
// =============================================================================
in vec2 vUv;
out vec4 FragColor;

uniform sampler2D uSource;
uniform vec2 uTexel;       // 1 / size of the source
uniform int  uExtract;     // 1 in the first pass

vec3 fetch(vec2 offset) {
    vec4 c = texture(uSource, vUv + offset * uTexel);
    if (uExtract == 0) return c.rgb;
    return pow(c.rgb, vec3(2.2)) * c.a * 8.0;      // linear colour; 8 = GLOW_RANGE in common_frag.glsl
}

// Average of four samples. In the first pass bright samples get less weight, so
// that a distant bulb smaller than a pixel does not flicker while moving.
vec3 group(vec3 a, vec3 b, vec3 c, vec3 d) {
    if (uExtract == 0) return 0.25 * (a + b + c + d);
    const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
    vec4 w = 1.0 / (1.0 + 0.15 * vec4(dot(a, LUMA), dot(b, LUMA), dot(c, LUMA), dot(d, LUMA)));
    return (a * w.x + b * w.y + c * w.z + d * w.w) / (w.x + w.y + w.z + w.w);
}

void main() {
    vec3 a = fetch(vec2(-2, -2)), b = fetch(vec2(0, -2)), c = fetch(vec2(2, -2));
    vec3 d = fetch(vec2(-2,  0)), e = fetch(vec2(0,  0)), f = fetch(vec2(2,  0));
    vec3 g = fetch(vec2(-2,  2)), h = fetch(vec2(0,  2)), i = fetch(vec2(2,  2));
    vec3 j = fetch(vec2(-1, -1)), k = fetch(vec2(1, -1)), l = fetch(vec2(-1, 1)), m = fetch(vec2(1, 1));
    vec3 sum = 0.5 * group(j, k, l, m)
             + 0.125 * (group(a, b, d, e) + group(b, c, e, f) + group(d, e, g, h) + group(e, f, h, i));
    FragColor = vec4(sum, 1.0);
}
