#version 330 core
// =============================================================================
//  Procedural sky: gradient + sun/moon disc + drifting clouds + stars at night.
//  For every pixel the view ray is reconstructed with the inverse of P*V.
// =============================================================================
in vec2 vNdc;
out vec4 FragColor;

uniform mat4  uInvViewProj;
uniform vec3  uCameraPos;
uniform vec3  uSunDirection;
uniform vec3  uSkyZenith;
uniform vec3  uSkyHorizon;
uniform float uNight;
uniform float uTime;
uniform float uExposure;

// Hash without sin(): sin() of large values is imprecise on some GPUs, which gave
// neighbouring noise cells different corner values (visible as broken cloud edges).
float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x),
               mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
float fbm(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 5; ++i) { v += a * noise(p); p *= 2.03; a *= 0.5; }
    return v;
}

vec3 toneMap(vec3 c) {
    c *= uExposure;
    c = (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14);
    return pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2));
}

void main() {
    vec4 farPoint = uInvViewProj * vec4(vNdc, 1.0, 1.0);
    vec3 dir = normalize(farPoint.xyz / farPoint.w - uCameraPos);

    float up = max(dir.y, 0.0);
    vec3 color = mix(uSkyHorizon, uSkyZenith, pow(up, 0.45));
    if (dir.y < 0.0) color = uSkyHorizon * 0.9;          // below the horizon

    // sun (day) or moon (night) disc + glow
    float s = max(dot(dir, normalize(uSunDirection)), 0.0);
    vec3 sunColor = mix(vec3(1.0, 0.92, 0.75) * 12.0, vec3(0.8, 0.85, 1.0) * 3.0, uNight);
    float discSize = mix(2500.0, 4000.0, uNight);
    color += sunColor * pow(s, discSize);
    color += mix(vec3(1.0, 0.85, 0.6) * 0.35, vec3(0.3, 0.35, 0.5) * 0.15, uNight) * pow(s, 12.0);

    // clouds: fbm noise projected on a plane above the camera
    if (dir.y > 0.01) {
        vec2 uv = dir.xz / (dir.y + 0.08) * 1.4 + vec2(uTime * 0.008, uTime * 0.003);
        float c = fbm(uv);
        float coverage = smoothstep(0.50, 0.80, c) * smoothstep(0.01, 0.25, dir.y);
        vec3 cloudColor = mix(vec3(1.0, 0.98, 0.95) * 1.1, vec3(0.05, 0.06, 0.09), uNight);
        color = mix(color, cloudColor, coverage * 0.85);
    }

    // stars at night
    if (uNight > 0.01 && dir.y > 0.0) {
        vec3 cell = floor(dir * 220.0);
        float h = hash(cell.xy + cell.z * 17.0);
        float star = step(0.9965, h) * (0.6 + 0.4 * sin(uTime * 3.0 + h * 50.0));
        color += vec3(star) * uNight * smoothstep(0.0, 0.2, dir.y) * 1.5;
    }

    FragColor = vec4(toneMap(color), 1.0);
}
