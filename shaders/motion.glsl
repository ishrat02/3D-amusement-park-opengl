// =============================================================================
//  motion.glsl  -  VERTEX ANIMATION: wind and fountain water
// -----------------------------------------------------------------------------
//  Trees, flags and water drops are static meshes; their movement is a function
//  of time that is evaluated for every vertex, so the CPU has nothing to do.
//  Included by phong.vert, gouraud.vert and shadow.vert (moving shadows).
//  The type numbers match enum class SurfaceType in src/gfx/Material.h.
// =============================================================================
#define MOVE_FOLIAGE 9
#define MOVE_FLAG    16
#define MOVE_DROPLET 17

uniform float uTime;
uniform float uWind;      // 0 = calm, 1 = light breeze

const float DROP_RADIUS = 0.012;

// Flags and drops, in object space.
void animateObject(inout vec3 p, inout vec3 n, vec4 surface, float flightTime) {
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
        // surface = initial velocity v0; n = corner of the small drop mesh
        vec3 v0 = surface.xyz;
        float start = fract(sin(dot(v0, vec3(127.1, 311.7, 74.7))) * 4375.85);
        float t = fract(uTime / flightTime + start) * flightTime;
        const vec3 G = vec3(0.0, -9.81, 0.0);
        vec3 v = v0 + G * t;
        vec3 dir = normalize(v + vec3(0.0, 0.001, 0.0));
        p += v0 * t + 0.5 * G * t * t;
        p += DROP_RADIUS * (n + dir * dot(n, dir) * (0.6 + 0.5 * length(v)));   // stretched by speed
    }
}

// Leaves and branches, in world space: slow swaying of the crown + fast flutter.
vec3 windOffset(vec3 worldPos, int type) {
    if (type != MOVE_FOLIAGE || uWind <= 0.0) return vec3(0.0);
    float flexible = clamp(worldPos.y * 0.25, 0.05, 1.5);
    float gust = 0.6 + 0.4 * sin(uTime * 0.35 + worldPos.x * 0.03);  // gusts travel through the park
    float a = dot(worldPos.xz, vec2(0.31, 0.23));
    vec2 sway = vec2(0.5 + sin(uTime * 1.3 + a), 0.6 * sin(uTime * 1.05 + a * 1.3));
    vec3 flutter = sin(uTime * vec3(5.1, 4.3, 4.7) + worldPos.yzx * 3.1);
    return uWind * flexible * (0.055 * gust * vec3(sway.x, 0.0, sway.y) + 0.012 * flutter);
}
