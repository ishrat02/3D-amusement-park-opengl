// =============================================================================
//  common_frag.glsl  -  shadow mapping, fog and tone mapping (fragment stage)
//  Shared by gouraud.frag and phong.frag.
// =============================================================================

uniform sampler2DShadow uShadowMap;       // whole park
uniform sampler2DShadow uNearShadowMap;   // around the viewer
uniform float uNearShadowTexel;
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
// 3. PCF: average of neighbouring comparisons for soft edges. The nine places and weights make up
//    a 5x5 tent filter: every read already blends four texels, so no steps are left at the edge.
// A surface that the sun only grazes falls quickly from texel to texel. slope = depth change
// of the surface per unit of the map; it keeps a surface from shading itself in stripes.
// Two maps: a small one with fine texels around the viewer and a large one for the whole park.
// It comes from the smooth normal: with the triangle itself every facet of a face would be
// lit differently.
uniform mat4 uLightSpace;
vec2 depthSlope(mat4 light, vec3 N) {
    mat3 rows = transpose(mat3(light));
    vec3 n = vec3(dot(rows[0], N) / dot(rows[0], rows[0]), dot(rows[1], N) / dot(rows[1], rows[1]), dot(rows[2], N) / dot(rows[2], rows[2]));
    return n.z < -1e-6 ? -n.xy / n.z : vec2(0.0);
}

float shadowLookup(sampler2DShadow map, vec3 p, float bias, float texel, vec2 slope, float most) {
    slope = clamp(slope * texel, -most, most);                       // per texel
    vec2 at = p.xy / texel, base = floor(at + 0.5), f = at + 0.5 - base;
    base = (base - 0.5) * texel;
    vec3 wx = vec3(4.0 - 3.0 * f.x, 7.0, 1.0 + 3.0 * f.x), wy = vec3(4.0 - 3.0 * f.y, 7.0, 1.0 + 3.0 * f.y);
    vec3 ox = vec3((3.0 - 2.0 * f.x) / wx.x - 2.0, (3.0 + f.x) / 7.0, f.x / wx.z + 2.0);
    vec3 oy = vec3((3.0 - 2.0 * f.y) / wy.x - 2.0, (3.0 + f.y) / 7.0, f.y / wy.z + 2.0);
    float z = p.z - bias - 0.5 * (abs(slope.x) + abs(slope.y)), lit = 0.0;
    for (int x = 0; x < 3; ++x)
        for (int y = 0; y < 3; ++y) {
            vec2 uv = base + vec2(ox[x], oy[y]) * texel;
            lit += wx[x] * wy[y] * texture(map, vec3(uv, z + dot((uv - p.xy) / texel, slope)));
        }
    return lit / 144.0;
}

float shadowFactor(vec4 lightSpacePos, vec4 nearLightSpacePos, vec3 N) {
    vec3 n = nearLightSpacePos.xyz / nearLightSpacePos.w, q = n * 0.5 + 0.5;
    vec3 p = lightSpacePos.xyz / lightSpacePos.w * 0.5 + 0.5;
    vec2 farSlope = depthSlope(uLightSpace, N);
    float edge = smoothstep(0.80, 0.97, max(max(abs(n.x), abs(n.y)), abs(n.z)));      // 0 = inside the small map, 1 = outside
    // the texels of the small map are so fine that the slope does not matter
    float sharp = edge < 1.0 ? shadowLookup(uNearShadowMap, q, 0.4 * uShadowBias, uNearShadowTexel, vec2(0.0), 0.0) : 1.0;
    if (edge <= 0.0) return sharp;
    if (p.z > 1.0 || p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return mix(sharp, 1.0, edge);
    return mix(sharp, shadowLookup(uShadowMap, p, uShadowBias, uShadowTexel, farSlope, 0.0010), edge);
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
