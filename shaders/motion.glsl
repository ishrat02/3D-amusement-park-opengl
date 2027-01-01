// =============================================================================
//  motion.glsl  -  VERTEX ANIMATION: wind, fountain water, people
// -----------------------------------------------------------------------------
//  Trees, flags and water drops are static meshes; their movement is a function
//  of time that is evaluated for every vertex, so the CPU has nothing to do.
//  Included by phong.vert, gouraud.vert and shadow.vert (moving shadows).
//  The type numbers match enum class SurfaceType in src/gfx/Material.h.
// =============================================================================
#define MOVE_FOLIAGE 9
#define MOVE_FLAG    16
#define MOVE_LEAF    24
#define MOVE_BRANCH  25
#define MOVE_SPARK   26
#define MOVE_DROPLET 17
#define MOVE_STREAM  20
#define MOVE_BLADE   27
#define MOVE_LED     28
#define MOVE_FLAKE   30

#include "season.glsl"

// ---- people: a mesh that is bent by a skeleton (SKINNING) ----
// Every vertex follows up to four bones. A bone is a DUAL QUATERNION (rotation +
// translation); blending those instead of matrices keeps bent joints round.
#define MAX_BONES 24
layout(location = 5) in vec4 aBones;       // bone numbers
layout(location = 6) in vec4 aWeights;     // influence of each bone, sum = 1
uniform bool uSkinned;
uniform vec4 uBones[2 * MAX_BONES];        // rotation quaternion, dual part

vec3 rotateByQuaternion(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }

void skin(inout vec3 p, inout vec3 n) {
    if (!uSkinned) return;
    vec4 first = uBones[2 * int(aBones.x)], real = vec4(0.0), dual = vec4(0.0);
    for (int i = 0; i < 4; ++i) {
        float w = aWeights[i];
        if (w <= 0.0) continue;
        int bone = 2 * int(aBones[i]);
        if (dot(first, uBones[bone]) < 0.0) w = -w;      // q and -q are the same rotation
        real += w * uBones[bone];
        dual += w * uBones[bone + 1];
    }
    float len = length(real);
    real /= len;
    dual /= len;
    p = rotateByQuaternion(real, p) + 2.0 * (real.w * dual.xyz - dual.w * real.xyz + cross(real.xyz, dual.xyz));
    n = rotateByQuaternion(real, n);
}

uniform float uTime;
uniform float uEmissiveScale;
uniform float uWind;      // 0 = calm, 1 = light breeze
uniform vec4  uBurst;     // fireworks: centre of the explosion, seconds since then

const vec3 GRAVITY = vec3(0.0, -9.81, 0.0);

// The pressure in the pipes is never quite steady: water that leaves a nozzle at the
// moment 'born' gets a slightly different velocity, so the whole jet sways.
vec3 pressureChange(vec3 nozzle, float born) {
    float id = dot(nozzle.xz, vec2(1.7, 2.3));
    return vec3(0.045, 0.090, 0.045) * sin(born * vec3(6.3, 4.7, 7.1) + id * vec3(1.0, 2.0, 3.0));
}

// Corner of a thin strip that always turns its flat side to the camera. Strips
// thinner than a pixel are widened and made more transparent instead (no flicker).
void waterStrip(inout vec3 p, out vec3 n, vec3 dir, vec3 eye, float side, float halfWidth, inout float opacity) {
    vec3 toEye = eye - p;
    float d = max(length(toEye), 0.01);
    vec3 right = cross(dir, toEye / d);
    right /= max(length(right), 0.05);
    float shown = max(halfWidth, 0.0007 * d);
    opacity *= halfWidth / shown;
    p += right * side * shown;
    n = normalize(toEye / d * 0.4 + vec3(0.0, 0.8, 0.0) + right * side * 0.5);
}

// Spark of a firework: thrown out with v0, slowed down by the air (k = drag), falling slowly.
vec3 sparkPath(vec3 v0, float t) {
    const float k = 1.7, fall = 5.0;
    float s = (1.0 - exp(-k * t)) / k;
    return v0 * s - vec3(0.0, fall * (t - s) / k, 0.0);
}

// Flags, water and sparks, in object space. For water, surface.xyz returns
// (-1..1 across, -1..1 along the streak or time since the nozzle, opacity).
void animateObject(inout vec3 p, inout vec3 n, inout vec4 surface, float flightTime, vec3 eye) {
    int type = int(surface.w + 0.5);
    if (type == MOVE_FLAG) {
        // surface = (distance from the pole, height, +1 front / -1 back side)
        // A wave runs along the cloth; its amplitude grows with the distance.
        vec3 front = n * surface.z;
        vec3 along = cross(vec3(0.0, 1.0, 0.0), front);
        float x = surface.x, k = 5.5, w = 6.5;
        float phase = k * x - w * uTime + 0.8 * surface.y;
        float amplitude = 0.16 * uWind;
        float h = amplitude * x * sin(phase) + 0.4 * amplitude * x * sin(1.7 * phase + 1.0);
        float slope = amplitude * (sin(phase) + x * k * cos(phase));
        p += front * h - vec3(0.0, 0.10 * x * x, 0.0);           // the free end hangs a little
        n = normalize(front - along * slope) * surface.z;
    } else if (type == MOVE_DROPLET) {
        // Projectile motion  p = p0 + v0 t + 1/2 g t^2, started again and again.
        // surface = initial velocity v0; n.xy = corner of the strip (-1 or +1)
        // The strip is as long as the way of the drop during a short exposure, like
        // in a photograph: long streaks where it is fast, round drops at the top.
        vec3 v0 = surface.xyz;
        vec2 corner = n.xy;
        float random = fract(sin(dot(v0, vec3(127.1, 311.7, 74.7))) * 4375.85);
        float t = fract(uTime / flightTime + random) * flightTime;
        v0 += pressureChange(p, uTime - t);
        vec3 v = v0 + GRAVITY * t;
        float speed = max(length(v), 0.001);
        float size = 0.0030 + 0.0050 * fract(random * 57.31);                    // small and large drops
        p += v0 * t + 0.5 * GRAVITY * t * t + v / speed * corner.y * (2.0 * size + 0.0085 * speed);
        float opacity = mix(0.10, 0.70, smoothstep(0.0, 0.40, t)) * (1.0 - smoothstep(0.96, 1.0, t / flightTime));
        waterStrip(p, n, v / speed, eye, corner.x, size, opacity);
        surface.xyz = vec3(corner, opacity);
    } else if (type == MOVE_SPARK) {
        // surface = v0; n = (corner, random number). The strip reaches from the present
        // place back to where the spark was a moment ago.
        vec3 v0 = surface.xyz;
        vec2 corner = n.xy;
        float random = n.z, t = uBurst.w, tail = min(t, 0.13 + 0.06 * flightTime * t);
        vec3 now = sparkPath(v0, t), before = sparkPath(v0, t - tail);
        float age = t / (flightTime * (0.72 + 0.28 * random));
        float opacity = 1.0 - smoothstep(0.45, 1.0, age);
        opacity *= mix(1.0, 0.45 + 0.55 * sin(uTime * 34.0 + random * 80.0), smoothstep(0.35, 0.7, age));   // glitter
        vec3 way = now - before;
        p = uBurst.xyz + (corner.y > 0.0 ? now : before);
        waterStrip(p, n, way / max(length(way), 0.001), eye, corner.x, 0.24, opacity);
        surface.xyz = vec3(corner, max(opacity, 0.0));
    } else if (type == MOVE_STREAM) {
        // The clear, unbroken water just above a nozzle: a strip along the same path.
        // n = (corner across, time since the nozzle, 0)
        vec3 v0 = surface.xyz;
        float side = n.x, t = n.y;
        v0 += pressureChange(p, uTime - t);
        p += v0 * t + 0.5 * GRAVITY * t * t;
        float opacity = 1.0;
        waterStrip(p, n, normalize(v0 + GRAVITY * t), eye, side, 0.013 + 0.022 * t, opacity);
        surface.xyz = vec3(side, t, opacity);
    }
}

// Blades of grass, in world space (tiles from src/scene/Grass.cpp). They grow only where the
// ground map shows a lawn, get rarer and wider with the distance and end at GRASS_RANGE.
// surface = (root x, root z in the tile, order 0..1), returns (root x, z in the world, height 0..1)
uniform sampler2D uGround;       // r = lawn, g = its brightness / 2
uniform vec4 uGroundRect;        // smallest x and z, 1 / size
const float GRASS_RANGE = 26.0;

void growBlade(mat4 model, float height, inout vec3 p, inout vec4 surface, inout vec3 color, vec3 eye) {
    vec3 root = (model * vec4(surface.x, 0.0, surface.y, 1.0)).xyz;
    vec2 ground = textureLod(uGround, (root.xz - uGroundRect.xy) * uGroundRect.zw, 0.0).rg;
    float d = distance(root, eye), density = 1.0 / (1.0 + d * d / 24.0);
    float grow = smoothstep(0.0, 0.08, density + 0.04 - surface.z) * (1.0 - smoothstep(0.55 * GRASS_RANGE, GRASS_RANGE, d)) * step(0.5, ground.r);
    vec3 way = p - root;
    grow *= 1.0 - uSeason.w * smoothstep(0.004, 0.022, surface.z);       // only a few dry tufts look out of the snow
    way.xz *= 1.0 + 0.18 * d;                            // fewer blades have to cover the same ground
    float gust = 0.6 + 0.4 * sin(uTime * 0.35 + root.x * 0.03), a = dot(root.xz, vec2(0.9, 0.6));
    way.xz += uWind * gust * height * height * vec2(0.007 + 0.010 * sin(uTime * 2.3 + a), 0.008 * sin(uTime * 1.9 + a * 1.4));
    p = root + way * grow;
    color *= 2.0 * ground.g * 255.0 / 254.0;
    float shade = dot(color, vec3(0.3, 0.6, 0.1)) / 0.41;
    color = mix(color, color * vec3(0.98, 1.10, 0.84), uSeason.x);
    color = mix(color, color * vec3(1.30, 1.00, 0.78), uSeason.z);
    color = mix(color, vec3(0.66, 0.57, 0.38) * shade, uSeason.w);
    if (uSeason.z > 0.0) {                               // fallen leaves lie on the blades
        float leaf = fallenLeaf(floor(root.xz / LEAF_CELL), 0.85 * uSeason.z);
        if (leaf >= 0.0 && distance(fract(root.xz / LEAF_CELL), vec2(0.5)) < 0.36) color = autumnLeaf(leaf) * 0.95;
    }
    surface.xyz = vec3(root.xz, height);
}

// Lamps of the light show: the glare of a small bright lamp looks bigger than the lamp
// itself, so at night the sphere grows with the distance and stays visible far away.
vec3 lampGlare(vec3 worldPos, vec3 normal, vec3 eye) {
    return normal * 0.0021 * min(distance(worldPos, eye), 90.0) * clamp((uEmissiveScale - 0.6) / 1.5, 0.0, 1.0);
}

// Snowflakes, falling leaves and petals: a box full of them moves with the camera. A flake that
// leaves the box on one side comes back on the other, so a few thousand are enough for the whole park.
// p = corner (-1 .. 1) and order (0 .. 1), surface = place in the box
void driftFlake(inout vec3 p, inout vec3 n, inout vec4 surface, inout vec3 color, vec3 eye) {
    vec2 corner = p.xy;
    vec3 seed = surface.xyz;
    float order = p.z, random = fract(order * 977.0), other = fract(order * 3571.0);
    bool snow = uSeason.w > max(uSeason.x, uSeason.z), leaf = !snow && uSeason.z > uSeason.x;
    float share = clamp(2.0 * max(uSeason.w, max(uSeason.x, uSeason.z)) - 1.0, 0.0, 1.0);
    share *= snow ? 1.0 : (leaf ? 0.030 : 0.020);
    vec3 box = vec3(26.0, 15.0, 26.0);
    vec3 fall = snow ? vec3(0.55, -1.05 - 0.45 * random, 0.25) : (leaf ? vec3(0.75, -0.75 - 0.35 * random, 0.30) : vec3(0.55, -0.45 - 0.2 * random, 0.20));
    fall.xz *= 0.4 + 0.6 * uWind;
    float swing = snow ? 0.10 : 0.32, t = uTime * (0.9 + 0.8 * random) + 40.0 * random;
    vec3 at = seed * box + fall * uTime + swing * vec3(sin(t * 1.9), 0.25 * sin(t * 3.8), cos(t * 1.6));
    vec3 middle = eye + (fract((at - eye) / box) - 0.5) * box;
    vec3 toEye = eye - middle;
    float d = max(length(toEye), 0.01);
    float opacity = (1.0 - smoothstep(9.0, 12.5, d)) * smoothstep(0.25, 0.8, d);
    if (order >= share || middle.y < 0.02 || opacity <= 0.0 || openSky(middle) < 0.5) { p = vec3(0.0, -900.0, 0.0); return; }
    vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), toEye) + vec3(1e-4)), up = cross(toEye / d, right);
    float size = snow ? 0.0065 + 0.0075 * other : (leaf ? 0.034 + 0.016 * other : 0.0095);
    float shown = max(size, 0.00085 * d);
    opacity *= min(1.0, 1.6 * size * size / (shown * shown));
    float turn = t * (snow ? 0.0 : 2.3), tumble = snow ? 1.0 : 0.25 + 0.75 * abs(sin(t * 1.7));
    vec2 q = vec2(corner.x * cos(turn) - corner.y * sin(turn), (corner.x * sin(turn) + corner.y * cos(turn)) * tumble);
    p = middle + (right * q.x + up * q.y) * shown;
    n = vec3(0.0, 1.0, 0.0);
    color = snow ? mix(vec3(0.80, 0.83, 0.90), vec3(1.0), clamp((uEmissiveScale - 0.6) / 1.5, 0.0, 1.0)) : (leaf ? autumnLeaf(0.95 * random) : mix(vec3(0.98, 0.78, 0.85), vec3(0.98, 0.95, 0.94), step(0.5, random)));
    surface.xyz = vec3(corner, snow ? opacity : -opacity);
}

// Leaves and branches, in world space: slow swaying of the crown + fast flutter.
vec3 windOffset(vec3 worldPos, int type) {
    if ((type != MOVE_FOLIAGE && type != MOVE_LEAF && type != MOVE_BRANCH) || uWind <= 0.0) return vec3(0.0);
    float flexible = clamp(worldPos.y * 0.25, 0.0, 1.5);
    float gust = 0.6 + 0.4 * sin(uTime * 0.35 + worldPos.x * 0.03);  // gusts travel through the park
    float a = dot(worldPos.xz, vec2(0.31, 0.23));
    vec2 sway = vec2(0.5 + sin(uTime * 1.3 + a), 0.6 * sin(uTime * 1.05 + a * 1.3));
    vec3 flutter = sin(uTime * vec3(5.1, 4.3, 4.7) + worldPos.yzx * 3.1);
    float leaf = type == MOVE_BRANCH ? 0.0 : 0.010;          // wood bends, only leaves tremble
    return uWind * (flexible * 0.055 * gust * vec3(sway.x, 0.0, sway.y) + leaf * min(worldPos.y * 2.0, 1.0) * flutter);
}
