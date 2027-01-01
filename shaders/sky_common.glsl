// =============================================================================
//  sky_common.glsl  -  colour of the sky in a given direction
//  Used by sky.frag (background) and by phong.frag (reflections in water and glass).
// =============================================================================

uniform vec3  uSkyZenith;
uniform vec3  uSkyHorizon;
uniform vec3  uHaloColor;        // bright sky around the sun or moon
uniform vec3  uDuskDirection;    // where the sun sets
uniform float uDusk;             // 0..1 strength of the evening colours
uniform float uClouds;           // 0 = a few clouds .. 0.4 = grey sky
uniform float uNight;
uniform float uTime;

// Hash without sin(): sin() of large values is imprecise on some GPUs, which gave
// neighbouring noise cells different corner values (visible as broken cloud edges).
float skyHash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float skyNoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(skyHash(i), skyHash(i + vec2(1, 0)), u.x),
               mix(skyHash(i + vec2(0, 1)), skyHash(i + vec2(1, 1)), u.x), u.y);
}
float skyFbm(vec2 p, int octaves) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < octaves; ++i) { v += a * skyNoise(p); p *= 2.03; a *= 0.5; }
    return v;
}

// Gradient from the horizon to the zenith, wide halo around the sun or moon, and the
// red band above the place where the sun sets
vec3 skyGradient(vec3 dir, vec3 sunDir) {
    if (dir.y < 0.0) return uSkyHorizon * 0.9;           // below the horizon
    vec3 color = mix(uSkyHorizon, uSkyZenith, pow(dir.y, 0.45));
    color += uHaloColor * pow(max(dot(dir, sunDir), 0.0), 12.0);
    if (uDusk > 0.0) {
        float toward = 0.5 + 0.5 * dot(normalize(dir.xz + vec2(1e-5)), uDuskDirection.xz);
        color += uDusk * (vec3(1.05, 0.34, 0.05) * pow(toward, 4.0) * exp(-5.0 * dir.y)
                        + vec3(0.20, 0.07, 0.07) * toward * exp(-2.5 * dir.y));
    }
    return color;
}

// Drifting clouds: fbm noise projected on a plane above the camera. a = coverage
vec4 skyClouds(vec3 dir, int octaves) {
    if (dir.y <= 0.01) return vec4(0.0);
    vec2 uv = dir.xz / (dir.y + 0.08) * 1.4 + vec2(uTime * 0.008, uTime * 0.003);
    float coverage = smoothstep(0.50 - uClouds, 0.80 - 0.6 * uClouds, skyFbm(uv, octaves)) * smoothstep(0.01, 0.25, dir.y);
    vec3 color = mix(mix(vec3(1.0, 0.98, 0.95) * 1.1, uSkyHorizon * 1.15, min(2.2 * uClouds, 0.85)), vec3(0.05, 0.06, 0.09), uNight);
    if (uDusk > 0.0) {      // lit from below by the setting sun
        float toward = 0.5 + 0.5 * dot(normalize(dir.xz + vec2(1e-5)), uDuskDirection.xz);
        color = mix(color, mix(vec3(0.34, 0.22, 0.30), vec3(1.0, 0.42, 0.22), toward * toward), 0.8 * uDusk);
    }
    return vec4(color, coverage);
}
