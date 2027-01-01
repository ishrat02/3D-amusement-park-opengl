#include "scene/Props.h"
#include "scene/PlantShapes.h"

using namespace Materials;

namespace Props {

static mat4 place(const vec3& pos, float yaw) { return translate(pos) * rotateY(yaw); }

void text(MeshBuilder& b, const char* str, const mat4& M, float px, float depth, const Material& mat) {
    b.addText(str, M * scale(px, px, depth), mat, 1.0f, true);
}

// The surface coordinates carry the distance from the pole, the height and the side.
void flag(MeshBuilder& b, const mat4& M, float x0, float x1, float y0, float y1, const Material& mat, float offset) {
    const int NX = 14, NY = 3;
    Material cloth = withSurface(mat, SurfaceType::Flag);
    for (int s = 0; s < 2; ++s) {
        float side = s == 0 ? 1.0f : -1.0f;
        vec3 n = normalMatrix(M) * vec3(0, 0, side);
        unsigned int base = (unsigned int)b.vertices.size();
        for (int j = 0; j <= NY; ++j)
            for (int i = 0; i <= NX; ++i) {
                float x = lerpf(x0, x1, (float)i / NX), y = lerpf(y0, y1, (float)j / NY);
                b.addVertex(transformPoint(M, vec3(x, y, side * (offset + 0.004f))), n, cloth, vec3(x, y, side));
            }
        for (int j = 0; j < NY; ++j)
            for (int i = 0; i < NX; ++i) {
                unsigned int a = base + j * (NX + 1) + i, c = a + NX + 1;
                b.addTriangle(a, a + 1, c + 1);
                b.addTriangle(a, c + 1, c);
            }
    }
}

// ---------------------------------------------------------------- flowers ----
void flowerBed(MeshBuilder& b, const vec3& c, float sx, float sz, Random& rng) {
    b.addBlock(c + vec3(0, 0.12f, 0), vec3(sx, 0.24f, sz), concrete(rgb(180, 172, 160)));
    b.addBlock(c + vec3(0, 0.25f, 0), vec3(sx - 0.25f, 0.04f, sz - 0.25f), granular(rgb(70, 50, 35)));
    const vec3 colors[5] = {rgb(230, 40, 60), rgb(250, 210, 40), rgb(240, 120, 200), rgb(250, 250, 250), rgb(150, 70, 220)};
    // rows of plants: a tuft of long leaves, a stem and a flower with six petals
    const float GAP = 0.27f;
    int nx = (int)((sx - 0.5f) / GAP), nz = (int)((sz - 0.5f) / GAP);
    for (int i = 0; i <= nx; ++i)
        for (int k = 0; k <= nz; ++k) {
            vec3 p = c + vec3((i - nx * 0.5f) * GAP + rng.range(-0.06f, 0.06f), 0.27f, (k - nz * 0.5f) * GAP + rng.range(-0.06f, 0.06f));
            float height = rng.range(0.16f, 0.27f), turn = rng.range(0.0f, TWO_PI);
            vec3 green = mix(rgb(62, 112, 44), rgb(96, 136, 56), rng.next01());
            for (int j = 0; j < 7; ++j) {
                float a = turn + j * 2.4f;
                vec3 out(std::cos(a), 0.0f, std::sin(a)), dir = normalize(out + vec3(0, rng.range(0.5f, 1.6f), 0));
                vec3 up = normalize(vec3(0, 1, 0) - out * 0.8f);
                PlantShapes::leaf(b, p, dir, up, rng.range(0.13f, 0.20f), 0.055f, normalize(up + vec3(0, 1, 0)), green * rng.range(0.7f, 1.05f), 0.5f, false);
            }
            vec3 top = p + vec3(rng.range(-0.03f, 0.03f), height, rng.range(-0.03f, 0.03f));
            b.addTube(p, top, 0.005f, foliage(green * 0.8f), 3, false);
            vec3 color = colors[(i / 3 + k / 3 + rng.nextUInt() % 9 / 8) % 5] * rng.range(0.85f, 1.0f);
            vec3 axis = normalize(vec3(rng.range(-0.4f, 0.4f), 1.0f, rng.range(-0.4f, 0.4f)));
            vec3 e1 = normalize(cross(axis, vec3(0, 0, 1))), e2 = cross(axis, e1);
            float size = rng.range(0.055f, 0.08f);
            for (int j = 0; j < 6; ++j) {
                float a = turn + TWO_PI * j / 6.0f;
                vec3 out = e1 * std::cos(a) + e2 * std::sin(a);
                PlantShapes::leaf(b, top, normalize(out + axis * 0.45f), normalize(axis - out * 0.45f), size, size * 0.8f, axis, color, 4.5f, false);
            }
            b.addSphere(translate(top + axis * 0.012f) * scale(0.028f), foliage(color.x > 0.9f && color.y > 0.75f && color.z < 0.5f ? rgb(120, 70, 30) : rgb(240, 195, 60)), 5, 3);
        }
}

// --------------------------------------------------------------- benches ----
void bench(MeshBuilder& b, const vec3& pos, float yaw) {
    mat4 M = place(pos, yaw);
    const Material slat = wood(rgb(150, 95, 55)), iron = metal(rgb(40, 45, 42)), bolt = metal(rgb(120, 122, 126));
    const float SIDE = 0.86f;                                          // the iron frames stand outside of the seat
    for (int i = 0; i < 3; ++i)   // seat slats
        b.addBox(M * translate(0, 0.45f, -0.18f + i * 0.14f) * scale(1.70f, 0.04f, 0.11f), slat);
    for (int i = 0; i < 2; ++i)   // backrest slats
        b.addBox(M * translate(0, 0.62f + i * 0.17f, -0.31f - i * 0.034f) * rotateX(-0.2f) * scale(1.70f, 0.12f, 0.035f), slat);
    auto bar = [&](const vec3* p, int count, float r) {                // bent round bar
        for (int i = 0; i + 1 < count; ++i) {
            b.addTube(transformPoint(M, p[i]), transformPoint(M, p[i + 1]), r, iron, 10, true);
            if (i > 0) b.addSphere(M * translate(p[i]) * scale(2.0f * r), iron, 10, 6);
        }
    };
    for (int side = -1; side <= 1; side += 2) {
        const float x = side * SIDE;
        const vec3 back[4] = {vec3(x, 0.01f, -0.36f), vec3(x, 0.30f, -0.305f), vec3(x, 0.47f, -0.312f), vec3(x, 0.89f, -0.396f)};
        // front leg, bent backwards at the top into the armrest that ends at the back leg
        const vec3 front[8] = {vec3(x, 0.01f, 0.18f), vec3(x, 0.25f, 0.135f), vec3(x, 0.45f, 0.130f), vec3(x, 0.56f, 0.145f), vec3(x, 0.615f, 0.130f),
                               vec3(x, 0.640f, 0.085f), vec3(x, 0.645f, 0.0f), vec3(x, 0.640f, -0.346f)};
        const vec3 rail[2] = {vec3(x, 0.415f, -0.308f), vec3(x, 0.415f, 0.131f)};
        bar(back, 4, 0.019f);
        bar(front, 8, 0.017f);
        bar(rail, 2, 0.016f);
        b.addBox(M * translate(x, 0.668f, -0.10f) * scale(0.062f, 0.022f, 0.36f), slat);                                     // wood on the armrest
        for (int k = 0; k < 2; ++k)
            b.addCylinder(M * translate(x, 0.012f, k ? 0.18f : -0.36f) * scale(0.075f, 0.024f, 0.075f), iron, 14, true);
        // short arms that carry the slats
        b.addBox(M * translate(side * 0.80f, 0.418f, -0.04f) * scale(0.14f, 0.022f, 0.38f), iron);
        for (int i = 0; i < 2; ++i) b.addBox(M * translate(side * 0.82f, 0.62f + i * 0.17f, -0.336f - i * 0.034f) * rotateX(-0.2f) * scale(0.09f, 0.045f, 0.016f), iron);
        for (int i = 0; i < 3; ++i) b.addSphere(M * translate(side * 0.79f, 0.470f, -0.18f + i * 0.14f) * scale(0.020f, 0.008f, 0.020f), bolt, 8, 4);
    }
    const vec3 middle[4] = {vec3(0, 0.01f, 0.13f), vec3(0, 0.413f, 0.10f), vec3(0, 0.413f, -0.20f), vec3(0, 0.01f, -0.28f)};       // third support
    bar(middle, 4, 0.016f);
}

// Open at the top, so that something can be thrown in.
void trashBin(MeshBuilder& b, const vec3& pos) {
    const Material green = painted(rgb(40, 100, 60)), dark = Material(rgb(26, 28, 28), 0.30f, 0.60f, 0.05f, 8.0f), iron = metal(rgb(60, 62, 65));
    b.addCylinder(translate(pos + vec3(0, 0.46f, 0)) * scale(0.55f, 0.88f, 0.55f), green, 28, false);
    b.addCylinder(translate(pos + vec3(0, 0.03f, 0)) * scale(0.59f, 0.06f, 0.59f), iron, 28, true);
    b.addCylinder(translate(pos + vec3(0, 0.72f, 0)) * scale(0.49f, 0.36f, 0.49f), dark, 28, false);          // liner
    b.addDisc(translate(pos + vec3(0, 0.60f, 0)) * scale(0.49f, 1.0f, 0.49f), dark, 28);
    b.addTorus(translate(pos + vec3(0, 0.905f, 0)), iron, 0.262f, 0.024f, 32, 8);
    b.addTorus(translate(pos + vec3(0, 0.62f, 0)), iron, 0.276f, 0.008f, 32, 6);
    b.addTorus(translate(pos + vec3(0, 0.24f, 0)), iron, 0.276f, 0.008f, 32, 6);
}

// ----------------------------------------------------------- street light ---
vec3 streetLight(MeshBuilder& b, const vec3& pos, float yaw) {
    mat4 M = place(pos, yaw);
    Material pole = metal(rgb(35, 40, 38));
    b.addCylinder(M * translate(0, 0.25f, 0) * scale(0.36f, 0.5f, 0.36f), pole, 10, true);
    b.addCylinder(M * translate(0, 2.25f, 0) * scale(0.14f, 4.5f, 0.14f), pole, 8, false);
    b.addSphere(M * translate(0, 4.5f, 0) * scale(0.2f), pole, 8, 6);
    // curved arm (two segments)
    vec3 a0 = transformPoint(M, vec3(0, 4.45f, 0));
    vec3 a1 = transformPoint(M, vec3(0, 4.65f, 0.45f));
    vec3 a2 = transformPoint(M, vec3(0, 4.55f, 0.85f));
    b.addTube(a0, a1, 0.045f, pole, 6, false);
    b.addTube(a1, a2, 0.045f, pole, 6, false);
    // lamp housing + glowing glass
    b.addCone(M * translate(0, 4.45f, 0.85f) * scale(0.55f, 0.25f, 0.55f), pole, 12);
    b.addSphere(M * translate(0, 4.26f, 0.85f) * scale(0.32f, 0.26f, 0.32f), emissive(rgb(255, 225, 160), 2.2f), 10, 6);
    return transformPoint(M, vec3(0, 4.1f, 0.85f));
}

// ------------------------------------------------------------- floodlight ---
vec3 floodlight(MeshBuilder& b, const vec3& pos, const vec3& target) {
    const float PIVOT = 0.68f;
    const vec3 d = target - (pos + vec3(0, PIVOT, 0));
    const mat4 M = place(pos, std::atan2(-d.x, -d.z));                       // -Z points at the target, seen from above
    const mat4 H = M * translate(0, PIVOT, 0) * rotateX(std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)));   // tilted housing
    const mat4 lying = rotateX(PI * 0.5f);                                   // cylinder axis along Z
    Material body = painted(rgb(74, 79, 86)), bracket = metal(rgb(120, 125, 132)), bolt = metal(steel()), rim = metal(rgb(150, 155, 162));

    // concrete foot with a mounting plate and four bolts
    b.addCylinder(M * translate(0, 0.06f, 0) * scale(0.78f, 0.12f, 0.78f), concrete(concreteGray()), 24, true);
    b.addCylinder(M * translate(0, 0.14f, 0) * scale(0.70f, 0.04f, 0.70f), concrete(concreteGray()), 24, true);
    b.addCylinder(M * translate(0, 0.17f, 0) * scale(0.40f, 0.025f, 0.40f), bracket, 20, true);
    for (int i = 0; i < 4; ++i)
        b.addCylinder(M * rotateY(PI * (0.25f + 0.5f * i)) * translate(0.155f, 0.195f, 0) * scale(0.035f, 0.03f, 0.035f), bolt, 6, true);

    // U-shaped bracket; the housing turns around the two knobs
    b.addBox(M * translate(0, 0.205f, 0) * scale(0.66f, 0.03f, 0.09f), bracket);
    for (int side = -1; side <= 1; side += 2) {
        b.addBox(M * translate(side * 0.318f, 0.46f, 0) * scale(0.025f, 0.52f, 0.09f), bracket);
        b.addCylinder(M * translate(side * 0.318f, 0.72f, 0) * rotateZ(PI * 0.5f) * scale(0.09f, 0.025f, 0.09f), bracket, 14, true);
        b.addCylinder(M * translate(side * 0.345f, PIVOT, 0) * rotateZ(PI * 0.5f) * scale(0.085f, 0.04f, 0.085f), plastic(black()), 10, true);
        b.addCylinder(M * translate(side * 0.285f, PIVOT, 0) * rotateZ(PI * 0.5f) * scale(0.05f, 0.07f, 0.05f), bolt, 10, true);
    }

    // housing: drum, rounded back, cooling ribs
    b.addCylinder(H * translate(0, 0, -0.02f) * lying * scale(0.50f, 0.28f, 0.50f), body, 28, false);
    b.addHemisphere(H * translate(0, 0, 0.12f) * lying * scale(0.50f, 0.26f, 0.50f), body, 28, 7);
    for (int i = 0; i < 5; ++i)
        b.addCylinder(H * translate(0, 0, 0.115f - i * 0.036f) * lying * scale(0.545f, 0.012f, 0.545f), body, 28, true);

    // front: metal ring, reflector, glowing lens behind the glass, short hood against glare
    b.addTorus(H * translate(0, 0, -0.165f) * lying, rim, 0.250f, 0.020f, 32, 8);
    b.addDisc(H * translate(0, 0, -0.150f) * rotateX(-PI * 0.5f) * scale(0.49f), emissive(rgb(112, 104, 90), 1.2f), 28);
    b.addDisc(H * translate(0, 0, -0.154f) * rotateX(-PI * 0.5f) * scale(0.33f), emissive(rgb(158, 152, 136), 2.6f), 24);
    for (int i = -4; i < 4; ++i) {                                           // hood: the upper part of a tube
        float a0 = PI * 0.5f + i * 0.21f, a1 = a0 + 0.21f, r = 0.262f;
        vec3 p0 = transformPoint(H, vec3(std::cos(a0) * r, std::sin(a0) * r, -0.23f)), p1 = transformPoint(H, vec3(std::cos(a1) * r, std::sin(a1) * r, -0.23f));
        b.addBeam(p0, p1, 0.012f, 0.13f, body, transformVector(H, vec3(0, 0, 1)));
    }

    // cable from the back of the housing to the foot
    vec3 cable[5] = {transformPoint(H, vec3(0, -0.10f, 0.215f)), transformPoint(H, vec3(0, -0.15f, 0.30f)), transformPoint(M, vec3(0, 0.30f, 0.36f)),
                     transformPoint(M, vec3(0, 0.19f, 0.31f)), transformPoint(M, vec3(0, 0.165f, 0.18f))};
    for (int i = 0; i < 4; ++i) {
        b.addTube(cable[i], cable[i + 1], 0.013f, plastic(black()), 7, false);
        b.addSphere(translate(cable[i + 1]) * scale(0.026f), plastic(black()), 7, 5);
    }
    return transformPoint(H, vec3(0, 0, -0.18f));
}

// ------------------------------------------------------------------ fence ---
void fence(MeshBuilder& b, const vec3& from, const vec3& to, const vec3& color) {
    vec3 d = to - from;
    float len = length(d);
    if (len < 0.01f) return;
    vec3 dir = d / len;
    Material m = painted(color);
    Material postMat = painted(color * 0.8f);
    int posts = (int)std::ceil(len / 2.5f);
    for (int i = 0; i <= posts; ++i) {
        vec3 p = from + dir * (len * i / posts);
        b.addBox(translate(p + vec3(0, 0.8f, 0)) * scale(0.12f, 1.6f, 0.12f), postMat);
        b.addSphere(translate(p + vec3(0, 1.66f, 0)) * scale(0.13f), metal(Materials::gold()), 6, 4);
    }
    b.addBeam(from + vec3(0, 0.25f, 0), to + vec3(0, 0.25f, 0), 0.05f, 0.06f, m);
    b.addBeam(from + vec3(0, 1.35f, 0), to + vec3(0, 1.35f, 0), 0.05f, 0.06f, m);
    int pickets = (int)(len / 0.32f);
    for (int i = 1; i < pickets; ++i) {
        const float t = len * i / pickets, bay = len / posts;
        if (std::fabs(t - bay * std::floor(t / bay + 0.5f)) < 0.10f) continue;      // a post stands there
        vec3 p = from + dir * t;
        b.addBox(translate(p + vec3(0, 0.78f, 0)) * scale(0.035f, 1.3f, 0.035f), m);
    }
}

void queueBarrier(MeshBuilder& b, const vec3& from, const vec3& to) {
    vec3 d = to - from;
    float len = length(d);
    int posts = (int)std::ceil(len / 1.6f);
    Material chrome = metal(rgb(200, 202, 205));
    for (int i = 0; i <= posts; ++i) {
        vec3 p = from + d * ((float)i / posts);
        b.addCylinder(translate(p + vec3(0, 0.5f, 0)) * scale(0.07f, 1.0f, 0.07f), chrome, 8, true);
        b.addCylinder(translate(p + vec3(0, 0.02f, 0)) * scale(0.32f, 0.04f, 0.32f), chrome, 10, true);
    }
    b.addTube(from + vec3(0, 0.95f, 0), to + vec3(0, 0.95f, 0), 0.025f, chrome, 6, false);
    b.addTube(from + vec3(0, 0.55f, 0), to + vec3(0, 0.55f, 0), 0.02f, painted(rgb(180, 30, 40)), 6, false);
}

// ----------------------------------------------------------- ticket booth ---
namespace {
// Text that is made smaller when it would be wider than 'width'
void fitText(MeshBuilder& b, const std::string& str, const mat4& M, float pixel, float width, const Material& mat) {
    text(b, str.c_str(), M, minf(pixel, width / maxf(1.0f, (float)MeshBuilder::textWidthUnits(str.c_str()))), 0.024f, mat);
}

// Framed board on a wall; M = middle of the board, +Z away from the wall
void framedBoard(MeshBuilder& b, const mat4& M, float w, float h, const Material& face, const Material& frame) {
    b.addBox(M * translate(0, 0, 0.012f) * scale(w, h, 0.030f), face);
    for (int side = -1; side <= 1; side += 2) {
        b.addBox(M * translate(side * w * 0.5f, 0, 0.020f) * scale(0.055f, h + 0.055f, 0.054f), frame);
        b.addBox(M * translate(0, side * h * 0.5f, 0.018f) * scale(w - 0.05f, 0.055f, 0.050f), frame);
    }
}
}

vec3 ticketBooth(MeshBuilder& b, const vec3& pos, float yaw, const vec3& roofColor, const std::string& name, const std::string& price) {
    mat4 M = place(pos, yaw);
    const Material wall = withSurface(painted(rgb(245, 238, 220)), SurfaceType::Planks), trim = painted(roofColor), deep = painted(roofColor * 0.55f);
    const Material white = painted(rgb(250, 248, 240)), brass = metal(Materials::gold()), navy = painted(rgb(26, 32, 62)), dark = plastic(rgb(40, 40, 45));
    const Material lit = emissive(rgb(255, 220, 90), 1.6f), glass = Materials::glass(rgb(150, 190, 210));
    b.addBox(M * translate(0, 0.08f, 0) * scale(2.8f, 0.16f, 2.4f), concrete(rgb(170, 165, 158)));
    // three walls of boards, corner posts, plinth below and a frieze under the roof
    b.addBox(M * translate(0, 1.4f, -1.0f) * scale(2.3f, 2.6f, 0.12f), wall);
    b.addBox(M * translate(-1.15f, 1.4f, 0) * scale(0.12f, 2.6f, 2.0f), wall);
    b.addBox(M * translate(1.15f, 1.4f, 0) * scale(0.12f, 2.6f, 2.0f), wall);
    for (int x = -1; x <= 1; x += 2) {
        for (int z = -1; z <= 1; z += 2) b.addBox(M * translate(x * 1.18f, 1.44f, z * 1.03f) * scale(0.15f, 2.56f, 0.15f), white);
        b.addBox(M * translate(x * 1.20f, 0.29f, 0) * scale(0.08f, 0.28f, 1.88f), trim);
        b.addBox(M * translate(x * 1.20f, 2.55f, 0) * scale(0.08f, 0.26f, 1.88f), trim);
        b.addBox(M * translate(x * 1.20f, 2.41f, 0) * scale(0.10f, 0.03f, 1.88f), white);
    }
    b.addBox(M * translate(0, 2.55f, -1.05f) * scale(2.18f, 0.26f, 0.08f), trim);
    b.addBox(M * translate(0, 2.41f, -1.05f) * scale(2.18f, 0.03f, 0.10f), white);
    for (int x = -1; x <= 1; x += 2) b.addBox(M * translate(x * 0.82f, 0.29f, -1.05f) * scale(0.54f, 0.28f, 0.08f), trim);

    // front: counter with the price below, window with glazing bars, tray for the money
    b.addBox(M * translate(0, 0.6f, 1.0f) * scale(2.3f, 1.0f, 0.12f), trim);
    framedBoard(b, M * translate(0, 0.64f, 1.06f), 1.70f, 0.56f, deep, white);
    fitText(b, price, M * translate(0, 0.64f, 1.092f), 0.030f, 1.50f, lit);
    b.addBox(M * translate(0, 1.13f, 1.13f) * scale(2.62f, 0.06f, 0.42f), wood(rgb(160, 110, 70)));
    for (int x = -1; x <= 1; x += 2) b.addBox(M * translate(x * 0.98f, 1.03f, 1.16f) * scale(0.06f, 0.14f, 0.20f), white);
    b.addBox(M * translate(0, 1.75f, 1.0f) * scale(2.2f, 1.18f, 0.03f), glass);
    for (int x = -1; x <= 1; x += 2) b.addBox(M * translate(x * 0.40f, 1.74f, 1.0f) * scale(0.05f, 1.14f, 0.07f), white);
    b.addBox(M * translate(0, 2.02f, 1.0f) * scale(2.2f, 0.05f, 0.06f), white);
    b.addBox(M * translate(0, 1.21f, 1.03f) * scale(0.44f, 0.13f, 0.05f), dark);                       // opening for the tickets
    b.addBox(M * translate(0, 1.165f, 1.16f) * scale(0.36f, 0.014f, 0.20f), metal(steel()));
    b.addBox(M * translate(0, 2.5f, 1.0f) * scale(2.3f, 0.38f, 0.12f), white);

    // back: door for the staff with two panels, a handle, a lamp and a step
    b.addBox(M * translate(0, 1.20f, -1.07f) * scale(1.02f, 2.08f, 0.06f), white);
    b.addBox(M * translate(0, 1.17f, -1.09f) * scale(0.86f, 1.98f, 0.06f), trim);
    for (int k = 0; k < 2; ++k) {
        b.addBox(M * translate(0, k ? 1.62f : 0.68f, -1.11f) * scale(0.62f, k ? 0.80f : 0.72f, 0.04f), deep);
        b.addBox(M * translate(0, k ? 1.62f : 0.68f, -1.12f) * scale(0.50f, k ? 0.68f : 0.60f, 0.04f), trim);
    }
    b.addSphere(M * translate(0.36f, 1.14f, -1.17f) * scale(0.065f), brass, 14, 8);
    b.addCylinder(M * translate(0.36f, 1.14f, -1.135f) * rotateX(PI * 0.5f) * scale(0.03f, 0.05f, 0.03f), brass, 10, false);
    fitText(b, "STAFF", M * rotateY(PI) * translate(0, 1.68f, 1.140f), 0.014f, 0.42f, white);
    b.addBox(M * translate(0, 0.065f, -1.36f) * scale(1.10f, 0.13f, 0.36f), concrete(rgb(150, 146, 140)));
    b.addCone(M * translate(0, 2.37f, -1.17f) * scale(0.24f, 0.12f, 0.24f), dark, 18);
    b.addSphere(M * translate(0, 2.31f, -1.17f) * scale(0.10f), emissive(rgb(255, 232, 180), 2.0f), 10, 6);

    // left wall: board with the name and the price; right wall: poster with a big wheel
    const mat4 left = M * translate(-1.21f, 1.42f, 0) * rotateY(-PI * 0.5f), right = M * translate(1.21f, 1.42f, 0) * rotateY(PI * 0.5f);
    framedBoard(b, left, 1.44f, 1.30f, navy, brass);
    fitText(b, "TICKETS", left * translate(0, 0.42f, 0.030f), 0.026f, 1.2f, lit);
    b.addBox(left * translate(0, 0.23f, 0.028f) * scale(1.16f, 0.018f, 0.014f), brass);
    fitText(b, name, left * translate(0, 0.02f, 0.030f), 0.022f, 1.2f, emissive(rgb(240, 240, 245), 0.7f));
    fitText(b, price, left * translate(0, -0.30f, 0.030f), 0.022f, 1.2f, emissive(rgb(130, 220, 255), 0.9f));
    framedBoard(b, right, 1.30f, 1.44f, navy, brass);
    const mat4 wheel = right * translate(0, 0.14f, 0.034f);
    b.addTorus(wheel * rotateX(PI * 0.5f), white, 0.38f, 0.012f, 40, 6);
    const vec3 cabins[4] = {rgb(230, 60, 60), rgb(250, 200, 50), rgb(70, 160, 240), rgb(90, 200, 110)};
    for (int k = 0; k < 8; ++k) {
        const float a = TWO_PI * k / 8;
        b.addBox(wheel * rotateZ(a) * translate(0.19f, 0, 0) * scale(0.38f, 0.012f, 0.014f), white);
        b.addSphere(wheel * translate(0.38f * std::cos(a), 0.38f * std::sin(a), 0.006f) * scale(0.115f, 0.115f, 0.04f), plastic(cabins[k % 4]), 14, 8);
    }
    b.addSphere(wheel * scale(0.12f, 0.12f, 0.05f), brass, 14, 8);
    for (int x = -1; x <= 1; x += 2) b.addBox(wheel * rotateZ(x * 0.42f) * translate(0, -0.25f, -0.006f) * scale(0.022f, 0.50f, 0.016f), white);
    fitText(b, "HAVE FUN!", right * translate(0, -0.52f, 0.030f), 0.022f, 1.1f, emissive(rgb(255, 150, 190), 0.9f));

    // roof with a raised middle, striped awning with a scalloped edge
    b.addBox(M * translate(0, 2.78f, 0) * scale(3.0f, 0.16f, 2.7f), trim);
    b.addBox(M * translate(0, 2.70f, 0) * scale(2.9f, 0.05f, 2.6f), white);
    b.addBox(M * translate(0, 2.90f, 0) * scale(2.6f, 0.12f, 2.3f), white);
    for (int i = 0; i < 6; ++i) {
        const Material stripe = fabric(i % 2 == 0 ? roofColor : rgb(250, 250, 245));
        const float x = -1.25f + i * 0.5f;
        b.addBox(M * translate(x, 2.45f, 1.55f) * rotateX(0.45f) * scale(0.5f, 0.04f, 0.8f), stripe);
        b.addBox(M * translate(x, 2.22f, 1.905f) * scale(0.5f, 0.12f, 0.020f), stripe);
        b.addCylinder(M * translate(x, 2.165f, 1.905f) * rotateX(PI * 0.5f) * scale(0.49f, 0.016f, 0.15f), stripe, 20, true);
    }
    // sign on the roof, readable from both sides, with lamps along the top
    for (int x = -1; x <= 1; x += 2) b.addBox(M * translate(x * 0.9f, 3.02f, 0.4f) * scale(0.10f, 0.20f, 0.08f), dark);
    b.addBox(M * translate(0, 3.42f, 0.4f) * scale(2.6f, 0.72f, 0.12f), navy);
    for (int side = -1; side <= 1; side += 2) {
        b.addBox(M * translate(0, 3.42f + side * 0.37f, 0.4f) * scale(2.70f, 0.05f, 0.16f), brass);
        b.addBox(M * translate(side * 1.32f, 3.42f, 0.4f) * scale(0.05f, 0.70f, 0.16f), brass);
        text(b, "TICKETS", M * translate(0, 3.42f, 0.4f) * rotateY(side > 0 ? 0.0f : PI) * translate(0, 0, 0.075f), 0.055f, 0.05f, lit);
    }
    for (int i = 0; i < 9; ++i)
        b.addSphere(M * translate(-1.2f + i * 0.3f, 3.85f, 0.4f) * scale(0.09f), emissive(rgb(255, 240, 200), 2.0f), 6, 4);
    return transformPoint(M, vec3(0, 0, 2.0f));
}

void signBoard(MeshBuilder& b, const vec3& pos, float yaw, const char* str,
               const vec3& boardColor, const vec3& textColor, float boardHeight, float px) {
    mat4 M = place(pos, yaw);
    float width = MeshBuilder::textWidthUnits(str) * px + 0.8f;
    float boardH = 7.0f * px + 0.5f;
    Material post = metal(rgb(60, 60, 65));
    for (int side = -1; side <= 1; side += 2) {
        float x = side * (width * 0.5f - 0.15f);
        b.addBox(M * translate(x, (boardHeight + boardH * 0.5f) * 0.5f, 0) * scale(0.12f, boardHeight + boardH * 0.5f, 0.12f), post);
    }
    b.addBox(M * translate(0, boardHeight, 0) * scale(width, boardH, 0.14f), painted(boardColor));
    b.addBox(M * translate(0, boardHeight, 0) * scale(width + 0.12f, boardH + 0.12f, 0.08f), painted(Materials::gold()));
    text(b, str, M * translate(0, boardHeight, 0.09f), px, 0.06f, emissive(textColor, 0.7f));
    text(b, str, M * rotateY(PI) * translate(0, boardHeight, 0.09f), px, 0.06f, emissive(textColor, 0.7f));
}

void bulbString(MeshBuilder& b, const vec3& from, const vec3& to, int count, const vec3& color, float radius) {
    for (int i = 0; i < count; ++i) {
        float t = count > 1 ? (float)i / (float)(count - 1) : 0.5f;
        b.addSphere(translate(mix(from, to, t)) * scale(radius * 2.0f), emissive(color, 2.2f), 6, 4);
    }
}

void led(MeshBuilder& b, const vec3& pos, float size, LedShow show, float placeX, float placeY) {
    // There are thousands of lamps, so the sphere has few corners: two poles and three rings
    static const Material lamp = withSurface(emissive(rgb(112, 114, 122), 1.25f), SurfaceType::Led);
    const int AROUND = 8, RINGS = 3;
    const vec3 place(placeX, placeY, (float)show);           // one colour for the whole lamp
    const float r = 0.5f * size;
    const unsigned int top = b.addVertex(pos + vec3(0, r, 0), vec3(0, 1, 0), lamp, place);
    const unsigned int bottom = b.addVertex(pos - vec3(0, r, 0), vec3(0, -1, 0), lamp, place), ring = bottom + 1;
    for (int k = 0; k < RINGS; ++k)
        for (int i = 0; i < AROUND; ++i) {
            const float phi = PI * (k + 1) / (RINGS + 1), a = TWO_PI * (i + 0.5f * (k % 2)) / AROUND;
            const vec3 n(std::sin(phi) * std::cos(a), std::cos(phi), std::sin(phi) * std::sin(a));
            b.addVertex(pos + n * r, n, lamp, place);
        }
    for (int i = 0; i < AROUND; ++i) {
        const int j = (i + 1) % AROUND, last = ring + (RINGS - 1) * AROUND;
        b.addTriangle(top, ring + j, ring + i);
        b.addTriangle(bottom, last + i, last + j);
        for (int k = 0; k + 1 < RINGS; ++k) {
            const unsigned int u = ring + k * AROUND, d = u + AROUND;
            if (k % 2 == 0) { b.addTriangle(u + i, u + j, d + i); b.addTriangle(u + j, d + j, d + i); }
            else { b.addTriangle(u + i, d + j, d + i); b.addTriangle(u + i, u + j, d + j); }
        }
    }
}

void gravestone(MeshBuilder& b, const vec3& pos, float yaw, Random& rng) {
    mat4 M = place(pos, yaw) * rotateZ(rng.range(-0.12f, 0.12f));
    Material stone = concrete(rgb(120, 120, 125));
    b.addBox(M * translate(0, 0.45f, 0) * scale(0.7f, 0.9f, 0.18f), stone);
    b.addCylinder(M * translate(0, 0.9f, 0) * rotateX(PI * 0.5f) * scale(0.7f, 0.18f, 0.7f), stone, 12, true);
    text(b, "RIP", M * translate(0, 0.6f, 0.1f), 0.045f, 0.03f, concrete(rgb(70, 70, 75)));
}

} // namespace Props
