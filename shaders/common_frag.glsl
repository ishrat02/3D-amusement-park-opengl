// =============================================================================
//  common_frag.glsl  -  shadow mapping, fog and tone mapping (fragment stage)
//  Shared by gouraud.frag and phong.frag.
// =============================================================================

uniform sampler2DShadow uShadowMap;
uniform float uShadowBias;
uniform float uShadowTexel;      // 1 / shadow map resolution
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uEmissiveScale;
uniform float uExposure;
uniform vec3  uHighlight;

// SHADOW MAPPING
// lightSpacePos = LightProjection * LightView * worldPos  (computed per vertex)
// 1. perspective divide + map from [-1,1] to [0,1] -> shadow-map UV and depth
// 2. compare depth with the depth stored in the shadow map
// 3. PCF: average 3x3 neighbouring comparisons for soft edges
float shadowFactor(vec4 lightSpacePos) {
    vec3 p = lightSpacePos.xyz / lightSpacePos.w;
    p = p * 0.5 + 0.5;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 1.0;
    float current = p.z - uShadowBias;
    float lit = 0.0;
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            lit += texture(uShadowMap, vec3(p.xy + vec2(x, y) * uShadowTexel, current));
    return lit / 9.0;
}

// Exponential-squared distance fog:  f = 1 - exp(-(d * density)^2)
float fogAmount(vec3 worldPos, vec3 viewPos) {
    float d = length(worldPos - viewPos);
    return clamp(1.0 - exp(-(d * uFogDensity) * (d * uFogDensity)), 0.0, 1.0);
}

// Alpha channel of the scene = self-illumination of the surface (0 for everything
// that only reflects light). Bloom uses it to find the light sources.
const float GLOW_RANGE = 8.0;
float glowMask(float emission, float fog) { return clamp(emission / GLOW_RANGE, 0.0, 1.0) * (1.0 - fog); }

// ACES filmic tone-mapping curve + gamma correction (linear -> sRGB)
vec3 toneMap(vec3 c) {
    c *= uExposure;
    c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    c = clamp(c, 0.0, 1.0);
    return pow(c, vec3(1.0 / 2.2));
}
