// =============================================================================
//  sky_common.glsl  -  colour of the sky in a given direction
//  Used by sky.frag (background) and by phong.frag (reflections in water and glass).
// =============================================================================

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

// Gradient from the horizon to the zenith + wide glow around the sun / moon
vec3 skyGradient(vec3 dir, vec3 sunDir, vec3 zenith, vec3 horizon, float night) {
    if (dir.y < 0.0) return horizon * 0.9;               // below the horizon
    float s = max(dot(dir, sunDir), 0.0);
    return mix(horizon, zenith, pow(dir.y, 0.45))
         + mix(vec3(1.0, 0.85, 0.6) * 0.35, vec3(0.3, 0.35, 0.5) * 0.15, night) * pow(s, 12.0);
}

// Drifting clouds: fbm noise projected on a plane above the camera. a = coverage
vec4 skyClouds(vec3 dir, float night, float time, int octaves) {
    if (dir.y <= 0.01) return vec4(0.0);
    vec2 uv = dir.xz / (dir.y + 0.08) * 1.4 + vec2(time * 0.008, time * 0.003);
    float coverage = smoothstep(0.50, 0.80, skyFbm(uv, octaves)) * smoothstep(0.01, 0.25, dir.y);
    return vec4(mix(vec3(1.0, 0.98, 0.95) * 1.1, vec3(0.05, 0.06, 0.09), night), coverage);
}
