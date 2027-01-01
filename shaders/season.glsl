// =============================================================================
//  season.glsl  -  SPRING, SUMMER, AUTUMN, WINTER
// -----------------------------------------------------------------------------
//  The geometry of the park is the same all year round; the seasons are painted
//  onto it. uSeason holds the share of each season, so one turns slowly into the
//  next:  leaves change their colour and fall one after the other, snow grows in
//  patches on everything that faces the open sky.
//
//  "Open sky" is read from a depth map of the park seen from above (uSkyMap), made
//  once at start-up in the same way as a shadow map: snow is the "light" of a lamp
//  straight above the park, and roofs throw the "shadow".
//  Included by the vertex and by the fragment shaders.
// =============================================================================
uniform vec4 uSeason;                  // share of spring, summer, autumn, winter; the sum is 1
uniform sampler2DShadow uSkyMap;
uniform mat4 uSkyMatrix;

float seasonHash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

// 1 = nothing above this point, 0 = below a roof
float openSky(vec3 P) {
    vec3 p = (uSkyMatrix * vec4(P + vec3(0.0, 0.12, 0.0), 1.0)).xyz * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 1.0;
    float open = 0.0;
    for (int i = 0; i < 4; ++i) {
        vec2 d = vec2(i < 2 ? -1.0 : 1.0, (i & 1) == 0 ? -1.0 : 1.0) * 0.0009;
        open += textureLod(uSkyMap, vec3(p.xy + d, p.z), 0.0);
    }
    return 0.25 * open;
}

// Colour of an autumn leaf (sRGB), h = random number
vec3 autumnLeaf(float h) {
    float t = h * 4.0;
    vec3 c = mix(vec3(0.70, 0.62, 0.17), vec3(0.88, 0.62, 0.12), clamp(t, 0.0, 1.0));
    c = mix(c, vec3(0.83, 0.42, 0.09), clamp(t - 1.0, 0.0, 1.0));
    c = mix(c, vec3(0.62, 0.17, 0.08), clamp(t - 2.0, 0.0, 1.0));
    return mix(c, vec3(0.48, 0.30, 0.15), clamp(t - 3.0, 0.0, 1.0));
}

// ---- leaves of the plants (vertex stage) ----
// surface.z tells the kind of leaf:  0 .. 1 = broad-leaved tree (random number of the leaf),
// exactly 0.5 = evergreen,  2 .. 3 = bush,  above 4 = petal of a flower.
bool leafGone(float z) {
    if (z >= 4.0) return uSeason.w > 0.5;
    if (z >= 2.0 || abs(z - 0.5) < 0.001) return false;
    return seasonHash(vec2(z * 61.0, 3.0)) < 1.3 * uSeason.w + 0.30 * uSeason.z;
}

// plant = place of the tree: every tree has its own colour
vec3 seasonLeafColor(vec3 c, float z, vec2 plant) {
    if (z >= 4.0 || abs(z - 0.5) < 0.001) return c;
    float shade = dot(c, vec3(0.30, 0.60, 0.10)) / 0.40;              // light and dark places of the crown stay
    float h = seasonHash(floor(plant * 7.0)), leaf = fract(z * 23.17);
    if (z >= 2.0) {                                                   // bush: some turn reddish, the others stay green
        vec3 autumn = mix(c, vec3(0.62, 0.24, 0.12) * shade, h > 0.55 ? 0.85 : 0.18);
        c = mix(c, autumn, uSeason.z);
        c = mix(c, c * vec3(0.80, 0.78, 0.80), uSeason.w);
        return mix(c, c * vec3(1.10, 1.16, 0.88), uSeason.x);
    }
    vec3 autumn = autumnLeaf(clamp(0.12 + 0.62 * h + 0.24 * (leaf - 0.5), 0.0, 1.0)) * (0.35 + 0.65 * shade);
    // spring: fresh light green, about every third tree in blossom
    vec3 spring = c * vec3(1.16, 1.20, 0.86);
    float kind = fract(h * 5.31);
    if (kind < 0.36 && leaf < 0.78) spring = (kind < 0.20 ? vec3(0.97, 0.70, 0.79) : vec3(0.97, 0.94, 0.92)) * (0.55 + 0.45 * shade);
    c = mix(c, autumn, smoothstep(0.0, 0.8, uSeason.z + uSeason.w));
    return mix(c, spring, uSeason.x);
}

// ---- fallen leaves on the ground ----
// One possible leaf in every cell of a grid. Returns its random number, or -1 if the cell is empty.
const float LEAF_CELL = 0.15;
float fallenLeaf(vec2 cell, float density) {
    float heap = 0.35 + 0.65 * sin(cell.x * 0.071 + 1.7 * sin(cell.y * 0.043)) * sin(cell.y * 0.083 + 0.6);
    return seasonHash(cell) < density * max(heap, 0.12) ? seasonHash(cell + 71.0) : -1.0;
}
