#include "scene/Props.h"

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

// ------------------------------------------------------------------ trees ----
void tree(MeshBuilder& b, const vec3& pos, float s, Random& rng) {
    float trunkH = 2.4f * s;
    Material bark = Materials::bark(rgb(95, 68, 45));
    b.addCylinder(translate(pos + vec3(0, trunkH * 0.5f, 0)) * scale(0.32f * s, trunkH, 0.32f * s), bark, 8, false);
    // two short branches
    b.addTube(pos + vec3(0, trunkH * 0.65f, 0), pos + vec3(0.7f * s, trunkH * 1.0f, 0.2f * s), 0.07f * s, bark, 6, false);
    b.addTube(pos + vec3(0, trunkH * 0.55f, 0), pos + vec3(-0.6f * s, trunkH * 0.95f, -0.3f * s), 0.07f * s, bark, 6, false);

    vec3 baseGreen = mix(rgb(56, 102, 42), rgb(88, 124, 50), rng.next01());
    int blobs = 4 + (int)(rng.next01() * 3.0f);
    for (int i = 0; i < blobs; ++i) {
        float a = rng.range(0.0f, TWO_PI);
        float r = (i == 0) ? 0.0f : rng.range(0.6f, 1.1f) * s;
        float d = (i == 0) ? 2.6f * s : rng.range(1.5f, 2.1f) * s;
        vec3 c = pos + vec3(std::cos(a) * r, trunkH + rng.range(0.4f, 1.3f) * s, std::sin(a) * r);
        vec3 col = baseGreen * rng.range(0.85f, 1.12f);
        b.addSphere(translate(c) * scale(d, d * 0.85f, d), foliage(col), 10, 7);
    }
}

void conifer(MeshBuilder& b, const vec3& pos, float s, Random& rng) {
    Material bark = Materials::bark(rgb(85, 60, 40));
    b.addCylinder(translate(pos + vec3(0, 0.8f * s, 0)) * scale(0.3f * s, 1.6f * s, 0.3f * s), bark, 8, false);
    vec3 green = mix(rgb(34, 74, 46), rgb(48, 90, 54), rng.next01());
    for (int i = 0; i < 3; ++i) {
        float w = (2.6f - i * 0.65f) * s;
        float h = (2.4f - i * 0.3f) * s;
        float y = (1.4f + i * 1.25f) * s;
        b.addCone(translate(pos + vec3(0, y + h * 0.5f, 0)) * scale(w, h, w), foliage(green * (1.0f + i * 0.06f)), 10);
    }
}

void deadTree(MeshBuilder& b, const vec3& pos, float s, Random& rng) {
    Material bark = Materials::bark(rgb(55, 45, 40));
    vec3 top = pos + vec3(0, 3.2f * s, 0);
    b.addTube(pos, top, 0.18f * s, bark, 7, false);
    for (int i = 0; i < 5; ++i) {
        float a = rng.range(0.0f, TWO_PI);
        vec3 start = pos + vec3(0, rng.range(1.6f, 3.0f) * s, 0);
        vec3 end = start + vec3(std::cos(a) * 1.3f * s, rng.range(0.4f, 1.2f) * s, std::sin(a) * 1.3f * s);
        b.addTube(start, end, 0.06f * s, bark, 5, false);
        vec3 twig = end + vec3(std::cos(a + 0.8f) * 0.5f * s, 0.4f * s, std::sin(a + 0.8f) * 0.5f * s);
        b.addTube(end, twig, 0.03f * s, bark, 4, false);
    }
}

void bush(MeshBuilder& b, const vec3& pos, float s, Random& rng) {
    vec3 green = mix(rgb(50, 94, 42), rgb(74, 112, 48), rng.next01());
    for (int i = 0; i < 3; ++i) {
        vec3 o(rng.range(-0.4f, 0.4f) * s, 0.35f * s, rng.range(-0.4f, 0.4f) * s);
        float d = rng.range(0.8f, 1.2f) * s;
        b.addSphere(translate(pos + o) * scale(d, d * 0.75f, d), foliage(green * rng.range(0.9f, 1.1f)), 8, 6);
    }
}

void flowerBed(MeshBuilder& b, const vec3& c, float sx, float sz, Random& rng) {
    b.addBlock(c + vec3(0, 0.12f, 0), vec3(sx, 0.24f, sz), concrete(rgb(180, 172, 160)));
    b.addBlock(c + vec3(0, 0.25f, 0), vec3(sx - 0.25f, 0.04f, sz - 0.25f), granular(rgb(70, 50, 35)));
    const vec3 colors[5] = {rgb(230, 40, 60), rgb(250, 210, 40), rgb(240, 120, 200), rgb(250, 250, 250), rgb(150, 70, 220)};
    int count = (int)(sx * sz * 3.0f);
    for (int i = 0; i < count; ++i) {
        vec3 p = c + vec3(rng.range(-sx * 0.42f, sx * 0.42f), 0.38f, rng.range(-sz * 0.42f, sz * 0.42f));
        b.addSphere(translate(p + vec3(0, -0.06f, 0)) * scale(0.22f, 0.12f, 0.22f), foliage(rgb(50, 120, 45)), 6, 4);
        b.addSphere(translate(p + vec3(0, 0.04f, 0)) * scale(0.13f), plastic(colors[rng.nextUInt() % 5]), 6, 4);
    }
}

// --------------------------------------------------------------- benches ----
void bench(MeshBuilder& b, const vec3& pos, float yaw) {
    mat4 M = place(pos, yaw);
    Material slat = wood(rgb(150, 95, 55));
    Material iron = metal(rgb(40, 45, 42));
    for (int i = 0; i < 3; ++i)   // seat slats
        b.addBox(M * translate(0, 0.45f, -0.18f + i * 0.14f) * scale(1.8f, 0.04f, 0.11f), slat);
    for (int i = 0; i < 2; ++i)   // backrest slats
        b.addBox(M * translate(0, 0.62f + i * 0.16f, -0.31f) * rotateX(-0.2f) * scale(1.8f, 0.11f, 0.04f), slat);
    for (int side = -1; side <= 1; side += 2) {
        float x = side * 0.75f;
        b.addBox(M * translate(x, 0.22f, 0.1f) * scale(0.06f, 0.44f, 0.06f), iron);
        b.addBox(M * translate(x, 0.45f, -0.28f) * scale(0.06f, 0.9f, 0.06f), iron);
        b.addBox(M * translate(x, 0.42f, -0.08f) * scale(0.06f, 0.05f, 0.44f), iron);
        b.addBox(M * translate(x, 0.62f, 0.0f) * scale(0.06f, 0.04f, 0.3f), iron);   // armrest
    }
}

void trashBin(MeshBuilder& b, const vec3& pos) {
    b.addCylinder(translate(pos + vec3(0, 0.45f, 0)) * scale(0.55f, 0.9f, 0.55f), painted(rgb(40, 100, 60)), 14, true);
    b.addCylinder(translate(pos + vec3(0, 0.92f, 0)) * scale(0.6f, 0.06f, 0.6f), metal(rgb(60, 62, 65)), 14, true);
    b.addHemisphere(translate(pos + vec3(0, 0.95f, 0)) * scale(0.5f, 0.25f, 0.5f), painted(rgb(40, 100, 60)), 12, 4);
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
        vec3 p = from + dir * (len * i / pickets);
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
vec3 ticketBooth(MeshBuilder& b, const vec3& pos, float yaw, const vec3& roofColor) {
    mat4 M = place(pos, yaw);
    Material wall = painted(rgb(245, 238, 220));
    Material trim = painted(roofColor);
    Material glass = Materials::glass(rgb(150, 190, 210));
    // floor slab
    b.addBox(M * translate(0, 0.08f, 0) * scale(2.8f, 0.16f, 2.4f), concrete(rgb(170, 165, 158)));
    // back and side walls
    b.addBox(M * translate(0, 1.4f, -1.0f) * scale(2.4f, 2.6f, 0.12f), wall);
    b.addBox(M * translate(-1.15f, 1.4f, 0) * scale(0.12f, 2.6f, 2.0f), wall);
    b.addBox(M * translate(1.15f, 1.4f, 0) * scale(0.12f, 2.6f, 2.0f), wall);
    // front: lower counter wall, window glass, top frame
    b.addBox(M * translate(0, 0.6f, 1.0f) * scale(2.4f, 1.0f, 0.12f), trim);
    b.addBox(M * translate(0, 1.13f, 1.12f) * scale(2.5f, 0.06f, 0.4f), wood(rgb(160, 110, 70)));   // counter
    b.addBox(M * translate(0, 1.75f, 1.0f) * scale(2.2f, 1.1f, 0.03f), glass);
    b.addBox(M * translate(0, 2.5f, 1.0f) * scale(2.4f, 0.4f, 0.12f), wall);
    // roof with overhang and a striped awning
    b.addBox(M * translate(0, 2.78f, 0) * scale(3.0f, 0.16f, 2.7f), trim);
    for (int i = 0; i < 6; ++i) {
        Material stripe = fabric(i % 2 == 0 ? roofColor : rgb(250, 250, 245));
        b.addBox(M * translate(-1.25f + i * 0.5f, 2.45f, 1.55f) * rotateX(0.45f) * scale(0.5f, 0.04f, 0.8f), stripe);
    }
    // sign
    b.addBox(M * translate(0, 3.25f, 0.4f) * scale(2.6f, 0.75f, 0.12f), painted(rgb(30, 35, 60)));
    text(b, "TICKETS", M * translate(0, 3.25f, 0.48f), 0.055f, 0.05f, emissive(rgb(255, 220, 90), 1.6f));
    // bulbs along the sign
    for (int i = 0; i < 9; ++i)
        b.addSphere(M * translate(-1.2f + i * 0.3f, 3.68f, 0.4f) * scale(0.09f), emissive(rgb(255, 240, 200), 2.0f), 6, 4);
    // small stool + register inside
    b.addBox(M * translate(0, 1.25f, 0.75f) * scale(0.5f, 0.2f, 0.35f), plastic(rgb(40, 40, 45)));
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

void gravestone(MeshBuilder& b, const vec3& pos, float yaw, Random& rng) {
    mat4 M = place(pos, yaw) * rotateZ(rng.range(-0.12f, 0.12f));
    Material stone = concrete(rgb(120, 120, 125));
    b.addBox(M * translate(0, 0.45f, 0) * scale(0.7f, 0.9f, 0.18f), stone);
    b.addCylinder(M * translate(0, 0.9f, 0) * rotateX(PI * 0.5f) * scale(0.7f, 0.18f, 0.7f), stone, 12, true);
    text(b, "RIP", M * translate(0, 0.6f, 0.1f), 0.045f, 0.03f, concrete(rgb(70, 70, 75)));
}

} // namespace Props
