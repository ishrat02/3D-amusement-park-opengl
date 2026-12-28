#version 330 core
// =============================================================================
//  SCREEN-SPACE AMBIENT OCCLUSION
//  Ambient light comes from all directions, so it hardly reaches corners and the
//  places where objects touch the ground. For every pixel the depth buffer is
//  sampled in a disc: neighbours in front of the tangent plane block light.
//      occlusion = sum of  max(v.N - bias, 0) / (v.v + e)  * falloff(|v|)
//  (v = vector from the point to the sample; McGuire et al. 2012)
//  Output: r = ambient visibility, g = distance (needed by the edge-aware blur)
// =============================================================================
in vec2 vUv;
out vec4 FragColor;

uniform sampler2D uDepth;
uniform vec2 uTexel;           // 1 / size of the depth texture
uniform vec2 uProjScale;       // P[0][0], P[1][1]
uniform vec2 uDepthRange;      // near, far

const int   SAMPLES = 11;
const float RADIUS = 0.9;      // metres
const float MAX_DISTANCE = 90.0;

float linearDepth(vec2 uv) {
    float z = textureLod(uDepth, uv, 0.0).r * 2.0 - 1.0;
    return 2.0 * uDepthRange.x * uDepthRange.y / (uDepthRange.y + uDepthRange.x - z * (uDepthRange.y - uDepthRange.x));
}
vec3 viewPosition(vec2 uv) {
    float d = linearDepth(uv);
    return vec3((uv * 2.0 - 1.0) / uProjScale * d, -d);
}

void main() {
    vec2 uv = (floor(vUv / uTexel) + 0.5) * uTexel;      // exact centre of a depth texel
    vec3 P = viewPosition(uv);
    float distance = -P.z;
    if (distance > MAX_DISTANCE) { FragColor = vec4(1.0, distance, 0.0, 1.0); return; }

    // normal from the neighbouring positions; the nearer neighbour avoids edges
    vec3 r = viewPosition(uv + vec2(uTexel.x, 0.0)) - P, l = P - viewPosition(uv - vec2(uTexel.x, 0.0));
    vec3 u = viewPosition(uv + vec2(0.0, uTexel.y)) - P, d = P - viewPosition(uv - vec2(0.0, uTexel.y));
    vec3 N = normalize(cross(abs(r.z) < abs(l.z) ? r : l, abs(u.z) < abs(d.z) ? u : d));

    // the disc has a constant size in metres, limited for very near surfaces
    float discUv = min(RADIUS * uProjScale.y * 0.5 / distance, 0.12);
    float aspect = uTexel.x / uTexel.y;
    float turn = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));

    float sum = 0.0;
    float bias = 0.012 + 0.0015 * distance;
    for (int i = 0; i < SAMPLES; ++i) {
        float a = (float(i) + 0.5) / float(SAMPLES);
        float angle = a * 6.2831853 * 3.0 + turn;                         // spiral
        vec2 s = uv + vec2(cos(angle) * aspect, sin(angle)) * a * discUv;
        vec3 v = viewPosition(s) - P;
        float vv = dot(v, v);
        float falloff = max(1.0 - vv / (RADIUS * RADIUS), 0.0);
        sum += falloff * falloff * max(dot(v, N) - bias, 0.0) / (sqrt(vv) + 0.02);
    }
    float visibility = clamp(1.0 - 4.2 * sum / float(SAMPLES), 0.0, 1.0);
    visibility = mix(visibility, 1.0, smoothstep(0.5 * MAX_DISTANCE, MAX_DISTANCE, distance));
    FragColor = vec4(visibility, distance, 0.0, 1.0);
}
