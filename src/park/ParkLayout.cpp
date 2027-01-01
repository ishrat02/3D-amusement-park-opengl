// =============================================================================
//  ParkLayout.cpp  -  Static layout of the park: ground, paths, fence, entrance,
//  plaza, popcorn shop, shading demo, street lights, trees and the outside area.
//  Everything here is merged into the StaticBatch (few draw calls).
// =============================================================================
#include "park/Park.h"
#include "park/Popcorn.h"
#include "park/Soda.h"
#include "core/Config.h"
#include "rides/BumperCars.h"
#include "rides/Carousel.h"
#include "rides/ChairSwing.h"
#include "rides/DropTower.h"
#include "rides/FerrisWheel.h"
#include "rides/PirateShip.h"
#include "rides/RollerCoaster.h"
#include "rides/TeaCups.h"
#include "rides/TrainRide.h"
#include "scene/Props.h"

using namespace Materials;

namespace {
const float PARK_MIN_X = -56.0f, PARK_MAX_X = 61.0f;
const float PARK_MIN_Z = -73.0f, PARK_MAX_Z = 46.0f;
const float OUTSIDE_SHIFT = -24.0f;   // road / parking area moved with the entrance
const float GATE_HALF_WIDTH = 5.5f;
const vec3  DEMO_CENTER(-14.0f, 0.0f, 32.0f);

// Small parked car for the outside area
void car(MeshBuilder& b, const vec3& pos, float yaw, const vec3& color) {
    mat4 M = translate(pos) * rotateY(yaw);
    b.addBox(M * translate(0, 0.62f, 0) * scale(1.8f, 0.7f, 4.2f), painted(color));
    b.addBox(M * translate(0, 1.25f, 0.2f) * scale(1.6f, 0.6f, 2.2f), Materials::glass(rgb(60, 80, 100)));
    b.addBox(M * translate(0, 1.57f, 0.2f) * scale(1.62f, 0.06f, 2.0f), painted(color));
    for (int i = 0; i < 4; ++i) {
        float x = (i & 1) ? 0.85f : -0.85f, z = (i & 2) ? 1.35f : -1.35f;
        b.addCylinder(M * translate(x, 0.35f, z) * rotateZ(PI * 0.5f) * scale(0.7f, 0.25f, 0.7f), plastic(rgb(25, 25, 25)), 12, true);
    }
    b.addSphere(M * translate(-0.6f, 0.75f, -2.1f) * scale(0.25f, 0.15f, 0.08f), emissive(rgb(255, 250, 220), 0.6f), 6, 4);
    b.addSphere(M * translate(0.6f, 0.75f, -2.1f) * scale(0.25f, 0.15f, 0.08f), emissive(rgb(255, 250, 220), 0.6f), 6, 4);
}
}

void Park::reserve(float minX, float minZ, float maxX, float maxZ) {
    Rect r = {minX, minZ, maxX, maxZ};
    m_reserved.push_back(r);
}

bool Park::isFree(float x, float z, float margin) const {
    for (size_t i = 0; i < m_reserved.size(); ++i) {
        const Rect& r = m_reserved[i];
        if (x > r.minX - margin && x < r.maxX + margin && z > r.minZ - margin && z < r.maxZ + margin) return false;
    }
    return true;
}

// ------------------------------------------------------------------ ground --
float Park::grassVariation(float x, float z) {
    return 0.9f + 0.08f * std::sin(x * 0.13f) * std::cos(z * 0.11f) + 0.05f * std::sin(x * 0.57f + z * 0.31f);
}

void Park::buildGround() {
    MeshBuilder& b = m_flat.at(vec3(0.0f));
    // Finely tessellated grass (2 m grid) so that per-vertex (Gouraud) lighting
    // of street lights still has enough vertices to work with.
    size_t start = b.vertices.size();
    b.addPlaneGrid(translate(0.0f, 0.0f, 0.0f) * scale(200.0f, 1.0f, 230.0f), grass(rgb(88, 122, 58)), 100, 115);
    for (size_t i = start; i < b.vertices.size(); ++i) {
        Vertex& v = b.vertices[i];
        const float edge = maxf(std::fabs(v.position.x) / 100.0f, std::fabs(v.position.z) / 115.0f);
        float f = lerpf(grassVariation(v.position.x, v.position.z), 0.9f, smoothstep(0.65f, 0.98f, edge));     // no visible border
        v.color.x *= f; v.color.y *= f; v.color.z *= f;
    }
    // huge distant ground (slightly lower to avoid z-fighting)
    b.addPlaneGrid(translate(0.0f, -0.05f, 0.0f) * scale(1600.0f, 1.0f, 1600.0f), grass(rgb(88, 122, 58) * 0.9f), 4, 4);
}

// ------------------------------------------------------------------- paths --
void Park::addPath(float minX, float minZ, float maxX, float maxZ) {
    static int pathIndex = 0;
    float y = 0.03f + 0.008f * (float)(pathIndex++ % 12);   // tiny offsets: no z-fighting at crossings
    vec3 c((minX + maxX) * 0.5f, y, (minZ + maxZ) * 0.5f);
    float sx = maxX - minX, sz = maxZ - minZ;
    MeshBuilder& b = m_flat.at(c);
    b.addPlaneGrid(translate(c) * scale(sx, 1.0f, sz), paving(rgb(176, 166, 150)), (int)(sx / 2.0f) + 1, (int)(sz / 2.0f) + 1);
    // edge of the slab: without it one would look below the path where it is a little higher than its neighbour
    const Material edge = concrete(rgb(158, 149, 134));
    const float h = y + 0.06f, mid = y - 0.5f * h;
    for (int side = -1; side <= 1; side += 2) {
        b.addPlaneGrid(translate(c.x, mid, c.z + side * 0.5f * sz) * rotateX(side * PI * 0.5f) * scale(sx, 1.0f, h), edge, (int)(sx / 4.0f) + 1, 1);
        b.addPlaneGrid(translate(c.x + side * 0.5f * sx, mid, c.z) * rotateZ(-side * PI * 0.5f) * scale(h, 1.0f, sz), edge, 1, (int)(sz / 4.0f) + 1);
    }
    reserve(minX, minZ, maxX, maxZ);
    PathArea p = {{minX, minZ, maxX, maxZ}, y};
    m_paths.push_back(p);
}

vec4 Park::parkBounds() { return vec4(PARK_MIN_X, PARK_MIN_Z, PARK_MAX_X, PARK_MAX_Z); }

float Park::pathHeight(float x, float z) const {
    float h = 0.0f;
    for (size_t i = 0; i < m_paths.size(); ++i) {
        const Rect& r = m_paths[i].area;
        if (x >= r.minX && x <= r.maxX && z >= r.minZ && z <= r.maxZ) h = maxf(h, m_paths[i].y);
    }
    return h;
}

void Park::buildPaths() {
    addPath(-3.0f, -34.3f, 3.0f, 46.0f);     // main north-south avenue
    addPath(-46.0f, 15.0f, 58.5f, 21.0f);    // main east-west avenue
    addPath(-46.0f, -27.0f, 20.0f, -21.0f);  // north avenue
    addPath(3.0f, 26.5f, 20.0f, 29.5f);      // to the popcorn shop
    addPath(53.5f, 6.9f, 58.5f, 15.0f);      // coaster station
    addPath(-36.0f, 21.0f, -32.0f, 23.4f);   // pirate ship
    addPath(-35.0f, 8.4f, -31.0f, 15.0f);    // chair swing
    addPath(-40.0f, -34.6f, -36.0f, -27.0f); // ferris wheel
    addPath(-10.0f, 8.0f, 10.0f, 28.0f);     // central plaza
    addPath(-14.0f, 46.0f, 14.0f, 54.0f);    // entrance forecourt (outside)
    addPath(-9.0f, 30.5f, -3.0f, 33.5f);     // shading demo
    addPath(8.0f, 29.5f, 18.0f, 31.6f);      // popcorn shop front
    addPath(23.4f, 21.0f, 29.6f, 24.6f);     // can toss
    addPath(3.0f, -8.8f, 6.2f, -6.0f);       // carousel
    addPath(-7.8f, -10.4f, -3.0f, -7.6f);    // drop tower
    addPath(41.2f, 21.0f, 44.8f, 28.0f);     // bumper cars
    addPath(17.4f, 29.5f, 25.8f, 33.0f);     // tea cups
    addPath(11.0f, 13.2f, 15.4f, 15.0f);     // balloon stand
}

// ------------------------------------------------------------------- fence --
void Park::buildFence() {
    vec3 color = rgb(30, 75, 50);
    struct Line { vec3 a, b; };
    Line lines[5] = {
        {vec3(PARK_MIN_X, 0, PARK_MAX_Z), vec3(-GATE_HALF_WIDTH - 2.0f, 0, PARK_MAX_Z)},
        {vec3(GATE_HALF_WIDTH + 2.0f, 0, PARK_MAX_Z), vec3(PARK_MAX_X, 0, PARK_MAX_Z)},
        {vec3(PARK_MIN_X, 0, PARK_MIN_Z), vec3(PARK_MIN_X, 0, PARK_MAX_Z)},
        {vec3(PARK_MIN_X, 0, PARK_MIN_Z), vec3(PARK_MAX_X, 0, PARK_MIN_Z)},
        {vec3(PARK_MAX_X, 0, PARK_MIN_Z), vec3(PARK_MAX_X, 0, PARK_MAX_Z)},
    };
    for (int i = 0; i < 5; ++i) {
        float len = distance(lines[i].a, lines[i].b);
        int segments = (int)std::ceil(len / 20.0f);
        for (int s = 0; s < segments; ++s) {
            vec3 a = mix(lines[i].a, lines[i].b, (float)s / segments);
            vec3 c = mix(lines[i].a, lines[i].b, (float)(s + 1) / segments);
            Props::fence(m_static.at((a + c) * 0.5f), a, c, color);
        }
        m_collision.addWall(lines[i].a, lines[i].b, 0.15f, 2.0f);
    }
    // bushes along the inside of the fence
    Random rng(99);
    for (float x = PARK_MIN_X + 3.0f; x < PARK_MAX_X - 3.0f; x += 4.5f) {
        if (x > 16.0f) continue;   // coaster area
        m_plants.addBush(vec3(x, 0, PARK_MIN_Z + 1.5f), rng.range(0.85f, 1.3f), rng);
    }
    for (float z = PARK_MIN_Z + 3.0f; z < PARK_MAX_Z - 3.0f; z += 4.5f) {
        m_plants.addBush(vec3(PARK_MIN_X + 1.5f, 0, z), rng.range(0.85f, 1.3f), rng);
    }
}

// ---------------------------------------------------------------- entrance --
void Park::buildEntrance() {
    MeshBuilder& b = m_static.at(vec3(0.0f, 0.0f, PARK_MAX_Z));
    const float z = PARK_MAX_Z;
    Material stone = Materials::stone(rgb(225, 205, 175));
    Material red = painted(rgb(190, 30, 40));
    Material blue = painted(rgb(30, 50, 120));
    Material gold = metal(Materials::gold());

    // two pillars
    for (int side = -1; side <= 1; side += 2) {
        float x = side * 6.5f;
        b.addBox(translate(x, 4.5f, z) * scale(2.0f, 9.0f, 2.0f), stone);
        b.addBox(translate(x, 0.4f, z) * scale(2.4f, 0.8f, 2.4f), stone);
        for (int i = 0; i < 3; ++i)
            b.addBox(translate(x, 2.5f + i * 2.4f, z) * scale(2.08f, 0.35f, 2.08f), red);
        b.addBox(translate(x, 11.2f, z) * scale(2.3f, 0.3f, 2.3f), gold);
        b.addCone(translate(x, 12.4f, z) * rotateY(PI * 0.25f) * scale(2.6f, 2.2f, 2.6f), red, 4);
        b.addSphere(translate(x, 13.7f, z) * scale(0.5f), gold, 10, 8);
        b.addTube(vec3(x, 13.9f, z), vec3(x, 16.0f, z), 0.04f, metal(steel()), 6, false);
        Props::flag(b, translate(x, 15.55f, z), 0.0f, 1.5f, -0.42f, 0.42f, fabric(side < 0 ? rgb(240, 200, 40) : rgb(40, 140, 220)));
        m_collision.addBoxCentered(vec3(x, 0, z), 2.4f, 2.4f, 12.0f);
    }
    // arch beam with the park name in extruded 3D letters (both sides)
    b.addBox(translate(0, 9.4f, z) * scale(14.0f, 2.2f, 1.2f), blue);
    b.addBox(translate(0, 10.6f, z) * scale(15.4f, 0.2f, 1.4f), gold);
    b.addBox(translate(0, 8.2f, z) * scale(15.4f, 0.2f, 1.4f), gold);
    Material letters = emissive(rgb(255, 230, 120), 1.6f);
    Props::text(b, "AMUSEMENT PARK", translate(0, 9.4f, z + 0.65f), 0.127f, 0.14f, letters);
    Props::text(b, "AMUSEMENT PARK", translate(0, 9.4f, z - 0.65f) * rotateY(PI), 0.127f, 0.14f, letters);
    // crest on top of the arch
    b.addHemisphere(translate(0, 10.7f, z) * scale(4.0f, 3.0f, 1.0f), red, 20, 6);
    b.addSphere(translate(0, 12.3f, z) * scale(0.7f), gold, 12, 8);
    // bulbs
    Props::bulbString(b, vec3(-7.4f, 10.85f, z + 0.72f), vec3(7.4f, 10.85f, z + 0.72f), 28, rgb(255, 240, 200), 0.08f);
    Props::bulbString(b, vec3(-7.4f, 7.95f, z + 0.72f), vec3(7.4f, 7.95f, z + 0.72f), 28, rgb(255, 120, 120), 0.08f);
    for (int side = -1; side <= 1; side += 2)
        Props::bulbString(b, vec3(side * 5.42f, 0.6f, z + 1.02f), vec3(side * 5.42f, 8.6f, z + 1.02f), 14, rgb(255, 240, 200), 0.08f);
    // two floodlights on the ground light the sign at night
    for (int side = -1; side <= 1; side += 2) {
        vec3 p(side * 9.0f, 0.0f, z + 7.0f);
        const vec3 sign(0.0f, 9.4f, z + 0.7f);
        SpotLight s;
        s.position = Props::floodlight(m_static.at(p), p, sign);
        s.direction = normalize(sign - s.position);
        m_collision.addCircle(p, 0.42f, 1.0f);
        s.color = vec3(1.0f, 0.95f, 0.85f);
        s.intensity = cfg.spotLightIntensity;
        s.radius = 22.0f;
        s.innerAngleDeg = 12.0f;
        s.outerAngleDeg = 22.0f;
        m_nightSpots.push_back(s);
    }
    m_nightLights.push_back(PointLight(vec3(-6.5f, 9.6f, z + 2.0f), vec3(1.0f, 0.8f, 0.5f), 4.0f, 12.0f));
    m_nightLights.push_back(PointLight(vec3(6.5f, 9.6f, z + 2.0f), vec3(1.0f, 0.8f, 0.5f), 4.0f, 12.0f));

    // ---- gate leaves (animated doors) ----
    for (int side = -1; side <= 1; side += 2) {
        Door& gate = side < 0 ? m_gateLeft : m_gateRight;
        // left leaf hinges at -5.5 and extends along +X; right leaf mirrored
        gate.setup(vec3(side * GATE_HALF_WIDTH, 0.0f, z), 0.0f, side < 0 ? PI * 0.5f : -PI * 0.5f, cfg.gateOpenTime);
        MeshBuilder& g = gate.builder();
        mat4 mirror = side < 0 ? mat4() : scale(-1.0f, 1.0f, 1.0f);
        Material bars = painted(rgb(25, 60, 40));
        g.addBox(mirror * translate(2.75f, 0.2f, 0) * scale(5.5f, 0.14f, 0.12f), bars);
        g.addBox(mirror * translate(2.75f, 2.9f, 0) * scale(5.5f, 0.14f, 0.12f), bars);
        g.addBox(mirror * translate(2.75f, 1.5f, 0) * scale(5.5f, 0.1f, 0.1f), bars);
        g.addTube(transformPoint(mirror, vec3(0.06f, 0.0f, 0)), transformPoint(mirror, vec3(0.06f, 3.3f, 0)), 0.09f, gold, 10, true);
        g.addTube(transformPoint(mirror, vec3(5.42f, 0.0f, 0)), transformPoint(mirror, vec3(5.42f, 3.1f, 0)), 0.06f, bars, 8, true);
        for (float x = 0.35f; x < 5.4f; x += 0.32f) {
            float h = 3.1f + 0.35f * std::sin(x / 5.5f * PI);   // arched top
            g.addTube(transformPoint(mirror, vec3(x, 0.15f, 0)), transformPoint(mirror, vec3(x, h, 0)), 0.025f, bars, 6, false);
            g.addCone(mirror * translate(x, h + 0.1f, 0) * scale(0.09f, 0.2f, 0.09f), gold, 6);
        }
        g.addTorus(mirror * translate(2.75f, 1.5f, 0) * rotateX(PI * 0.5f), gold, 0.7f, 0.062f, 24, 8);
        gate.finish();
    }
    m_collision.addBox(-GATE_HALF_WIDTH, z - 0.2f, GATE_HALF_WIDTH, z + 0.2f, 4.0f, m_gateLeft.blockingFlag());

    // flower beds flanking the entrance (inside)
    Random rng(5);
    Props::flowerBed(b, vec3(-10.0f, 0.0f, z - 7.0f), 6.0f, 3.0f, rng);
    Props::flowerBed(b, vec3(10.0f, 0.0f, z - 7.0f), 6.0f, 3.0f, rng);
    reserve(-13.5f, z - 9.0f, -6.5f, z - 5.0f);
    reserve(6.5f, z - 9.0f, 13.5f, z - 5.0f);
    m_collision.addBoxCentered(vec3(-10.0f, 0, z - 7.0f), 6.0f, 3.0f, 0.5f);
    m_collision.addBoxCentered(vec3(10.0f, 0, z - 7.0f), 6.0f, 3.0f, 0.5f);
    reserve(-16.0f, z - 4.0f, 16.0f, z + 10.0f);
}

// ------------------------------------------------------------ central plaza --
void Park::buildPlaza() {
    vec3 c(0.0f, 0.0f, 18.0f);
    MeshBuilder& b = m_static.at(c);
    Material stone = concrete(rgb(215, 205, 190));
    Material water = Materials::water(rgb(52, 112, 138));
    // decorative brick ring
    b.addTorus(translate(c + vec3(0, 0.12f, 0)) * scale(1.0f, 0.1f, 1.0f), concrete(rgb(170, 80, 60)), 8.5f, 0.6f, 64, 6);
    // fountain basin
    b.addCylinder(translate(c + vec3(0, 0.35f, 0)) * scale(9.0f, 0.7f, 9.0f), stone, 96, false);
    b.addTorus(translate(c + vec3(0, 0.7f, 0)), stone, 4.5f, 0.3f, 96, 14);
    b.addDisc(translate(c + vec3(0, 0.55f, 0)) * scale(8.6f, 1.0f, 8.6f), water, 96);
    // tiers
    b.addCylinder(translate(c + vec3(0, 1.3f, 0)) * scale(0.9f, 2.0f, 0.9f), stone, 32, true);
    b.addCone(translate(c + vec3(0, 2.5f, 0)) * rotateX(PI) * scale(3.6f, 0.8f, 3.6f), stone, 72);
    b.addDisc(translate(c + vec3(0, 2.86f, 0)) * scale(3.3f, 1.0f, 3.3f), water, 72);
    b.addCylinder(translate(c + vec3(0, 3.4f, 0)) * scale(0.5f, 1.2f, 0.5f), stone, 24, true);
    b.addCone(translate(c + vec3(0, 4.1f, 0)) * rotateX(PI) * scale(1.6f, 0.5f, 1.6f), stone, 48);
    b.addDisc(translate(c + vec3(0, 4.36f, 0)) * scale(1.45f, 1.0f, 1.45f), water, 48);
    b.addCylinder(translate(c + vec3(0, 4.42f, 0)) * scale(0.16f, 0.2f, 0.16f), metal(rgb(190, 160, 90)), 10, true);
    for (int j = 0; j < 16; ++j) {             // nozzles of the side jets
        float a = TWO_PI * j / 16.0f;
        vec3 p = c + vec3(std::cos(a), 0.0f, std::sin(a)) * 3.96f;
        b.addTube(p + vec3(0, 0.45f, 0), p + vec3(0, 0.60f, 0), 0.050f, metal(rgb(190, 160, 90)), 10, true);
        b.addTube(p + vec3(0, 0.60f, 0), c + (p - c) * (3.93f / 3.96f) + vec3(0, 0.69f, 0), 0.024f, metal(rgb(190, 160, 90)), 10, true);
    }
    buildFountainWater(c);
    m_collision.addCircle(c, 4.8f, 1.0f);
    m_nightLights.push_back(PointLight(c + vec3(0, 1.4f, 0), vec3(0.3f, 0.6f, 1.0f), 5.0f, 10.0f));

    // benches facing the fountain, flower beds at the corners
    Random rng(12);
    for (int i = 0; i < 4; ++i) {
        float a = PI * 0.25f + i * PI * 0.5f;
        vec3 p = c + vec3(std::cos(a) * 7.0f, 0.0f, std::sin(a) * 7.0f);
        // bench front (+Z) must face the centre: yaw so that R_y(yaw)*(0,0,1) = -dir
        float yaw = std::atan2(-std::cos(a), -std::sin(a));
        Props::bench(b, p, yaw);
        BenchPlace place = {p, yaw, 0.0f};
        m_benches.push_back(place);
        m_collision.addCircle(p, 0.8f, 1.0f);
        vec3 f = c + vec3(std::cos(a) * 10.0f, 0.0f, std::sin(a) * 10.0f);
        Props::flowerBed(b, f, 2.2f, 2.2f, rng);
        m_collision.addBoxCentered(f, 2.2f, 2.2f, 0.5f);
    }

    // direction sign posts, left and right of the way from the entrance
    // Boards enclose the post and can be read from both sides. Seen from behind, left
    // and right are swapped and "ahead" (^) becomes "behind you" (v).
    const char* front[2][5] = {{"<- PIRATE SHIP", "<- CHAIR SWING", "^ FERRIS WHEEL", "^ PARK TRAIN", "COASTER ->"},
                               {"^ SKY DROP", "^ CAROUSEL", "BUMPER CARS ->", "TEA CUPS ->", "POPCORN ->"}};
    const char* back[2][5]  = {{"PIRATE SHIP ->", "CHAIR SWING ->", "v FERRIS WHEEL", "v PARK TRAIN", "<- COASTER"},
                               {"v SKY DROP", "v CAROUSEL", "<- BUMPER CARS", "<- TEA CUPS", "<- POPCORN"}};
    const vec3 colors[2][5] = {{rgb(110, 60, 30), rgb(200, 140, 20), rgb(180, 30, 40), rgb(40, 90, 60), rgb(0, 120, 140)},
                               {rgb(92, 48, 150), rgb(176, 28, 48), rgb(24, 40, 92), rgb(206, 90, 140), rgb(210, 120, 20)}};
    const Material letters = emissive(rgb(255, 255, 240), 0.3f);
    for (int k = 0; k < 2; ++k) {
        vec3 sp = c + vec3(k ? 7.5f : -7.5f, 0.0f, 9.0f);
        b.addTube(sp, sp + vec3(0, 3.9f, 0), 0.08f, metal(rgb(60, 60, 65)), 8, true);
        b.addSphere(translate(sp + vec3(0, 3.95f, 0)) * scale(0.22f), metal(Materials::gold()), 8, 6);
        for (int i = 0; i < 5; ++i) {
            float y = 3.55f - i * 0.48f;
            float w = MeshBuilder::textWidthUnits(front[k][i]) * 0.032f + 0.3f;
            b.addBox(translate(sp + vec3(0, y, 0)) * scale(w, 0.38f, 0.20f), painted(colors[k][i]));
            Props::text(b, front[k][i], translate(sp + vec3(0, y, 0.11f)), 0.032f, 0.03f, letters);
            Props::text(b, back[k][i], translate(sp + vec3(0, y, -0.11f)) * rotateY(PI), 0.032f, 0.03f, letters);
        }
        m_collision.addCircle(sp, 0.3f);
    }
}

// Moving water. Every drop is a thin strip whose flight is computed in
// shaders/motion.glsl from the start point (position), the initial velocity (surface
// coordinates) and the flight time (stored as shininess = 100 s), again and again.
void Park::buildFountainWater(const vec3& c) {
    MeshBuilder sheet;                         // everything here is drawn transparent
    Random rng(7);
    auto drop = [&](const vec3& start, const vec3& velocity, float flightTime) {
        Material m(rgb(222, 236, 246), 0.80f, 0.80f, 0.50f, flightTime * 100.0f, 0.0f, SurfaceType::Droplet);
        unsigned int v = (unsigned int)sheet.vertices.size();
        for (int i = 0; i < 4; ++i) sheet.addVertex(start, vec3(i % 2 ? 1.0f : -1.0f, i / 2 ? 1.0f : -1.0f, 0.0f), m, velocity);
        sheet.addTriangle(v, v + 1, v + 3);
        sheet.addTriangle(v, v + 3, v + 2);
    };
    const float G = 9.81f;
    auto splash = [&](const vec3& where, const vec3& drift) {
        vec3 v = drift + vec3(rng.range(-0.45f, 0.45f), rng.range(0.6f, 1.7f), rng.range(-0.45f, 0.45f));
        drop(where, v, 2.0f * v.y / G);
    };
    // Jets that rise from the edge of the basin and land in front of the curtain. A jet
    // is a bundle of many drops with almost the same velocity: the small differences
    // add up, so it starts as one clear stream and ends as loose spray.
    const int JETS = 16, DROPS_PER_JET = 420;
    const float JET_RADIUS = 3.93f, JET_Y = 0.69f, JET_IN = 1.30f, JET_UP = 4.5f;   // start point and speed
    const float jetTime = (JET_UP + std::sqrt(JET_UP * JET_UP + 2.0f * G * (JET_Y - 0.55f))) / G;
    const float jetLanding = JET_RADIUS - JET_IN * jetTime;
    for (int j = 0; j < JETS; ++j) {
        float a = TWO_PI * j / JETS;
        vec3 out(std::cos(a), 0.0f, std::sin(a));
        vec3 nozzle = c + out * JET_RADIUS + vec3(0, JET_Y, 0), velocity = out * -JET_IN + vec3(0, JET_UP, 0);
        for (int i = 0; i < DROPS_PER_JET; ++i) {
            float b = rng.range(0.0f, TWO_PI), r = rng.range(0.0f, 1.0f);
            r = (i % 6 == 0 ? 0.17f : 0.060f) * r * std::sqrt(r);     // most stay near the middle
            vec3 v = velocity * rng.range(0.985f, 1.010f) + vec3(std::cos(b) * r, rng.range(-0.03f, 0.03f), std::sin(b) * r);
            drop(nozzle, v, (v.y + std::sqrt(v.y * v.y + 2.0f * G * (JET_Y - 0.55f))) / G);
        }
        for (int i = 0; i < 26; ++i)
            splash(c + out * jetLanding + vec3(rng.range(-0.08f, 0.08f), 0.55f, rng.range(-0.08f, 0.08f)), out * -0.25f);
    }
    // spray from the top nozzle, falls into the upper bowl
    for (int i = 0; i < 1100; ++i) {
        float a = rng.range(0.0f, TWO_PI), r = rng.range(0.15f, 1.15f);
        vec3 v(std::cos(a) * r, rng.range(3.4f, 4.3f), std::sin(a) * r);
        drop(c + vec3(0, 4.52f, 0), v, (v.y + std::sqrt(v.y * v.y + 2.0f * G * 1.66f)) / G);
    }
    // drops that separate from the falling water, and splashes where it lands
    for (int i = 0; i < 900; ++i) {
        float a = rng.range(0.0f, TWO_PI);
        vec3 out(std::cos(a), 0.0f, std::sin(a));
        if (i < 400) {
            drop(c + out * 1.80f + vec3(0, 2.88f, 0), out * rng.range(0.42f, 0.62f) + vec3(0, 0.05f, 0), std::sqrt(2.0f * 2.33f / G));
        } else {
            splash(c + out * rng.range(2.0f, 2.2f) + vec3(0, 0.55f, 0), out * 0.1f);
        }
    }

    // Sheets of water that flow over the edges of the two bowls. The profile is the path
    // of a thrown object: r = r0 + v t,  y = y0 - g t^2 / 2.
    Material falling(rgb(214, 232, 246), 0.80f, 0.75f, 0.60f, 60.0f, 0.0f, SurfaceType::Waterfall);
    Material foam(rgb(240, 247, 252), 0.85f, 0.80f, 0.10f, 10.0f, 0.0f, SurfaceType::Foam);
    const int AROUND = 72, DOWN = 14;
    auto ring = [&](int rows, const std::function<void(int, float&, float&, vec3&, vec3&)>& profile, const Material& mat) {
        unsigned int base = (unsigned int)sheet.vertices.size();
        for (int j = 0; j <= rows; ++j)
            for (int i = 0; i <= AROUND; ++i) {
                float a = TWO_PI * i / AROUND, r = 0.0f, y = 0.0f;
                vec3 n, q;                     // n.x = outward part of the normal
                profile(j, r, y, n, q);
                q.x *= a;
                vec3 out(std::cos(a), 0.0f, std::sin(a));
                sheet.addVertex(c + out * r + vec3(0, y, 0), out * n.x + vec3(0, n.y, 0), mat, q);
            }
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < AROUND; ++i) {
                unsigned int a = base + j * (AROUND + 1) + i, d = a + AROUND + 1;
                sheet.addTriangle(a, a + 1, d + 1);
                sheet.addTriangle(a, d + 1, d);
            }
    };
    auto fall = [&](float r0, float y0, float y1, float v) {
        float duration = std::sqrt(2.0f * (y0 - y1) / G);
        ring(DOWN, [=](int j, float& r, float& y, vec3& n, vec3& q) {
            float t = duration * j / DOWN;
            r = r0 + v * t;
            y = y0 - 0.5f * G * t * t;
            n = vec3(G * t + 0.3f, v, 0.0f);   // at right angles to the direction of flight
            q = vec3(r0, t, 0.0f);
        }, falling);
        float landing = r0 + v * duration, width = 0.45f;
        ring(4, [=](int j, float& r, float& y, vec3& n, vec3& q) {
            float d = width * (j - 2) / 2.0f;
            r = landing + d;
            y = y1 + 0.012f;
            n = vec3(0.0f, 1.0f, 0.0f);
            q = vec3(landing, d, width);
        }, foam);
    };
    fall(1.79f, 2.91f, 0.55f, 0.46f);          // large bowl -> basin
    fall(0.79f, 4.37f, 2.86f, 0.30f);          // small bowl -> large bowl

    // The clear water just above each nozzle (a strip, bent into shape by the vertex
    // shader) and a patch of foam where the jet lands.
    Material stream(rgb(222, 236, 246), 0.80f, 0.80f, 0.60f, 60.0f, 0.0f, SurfaceType::Stream);
    const int ROWS = 40, PATCH = 20;
    const float PATCH_RADIUS = 0.30f;
    for (int j = 0; j < JETS; ++j) {
        float a = TWO_PI * j / JETS;
        vec3 out(std::cos(a), 0.0f, std::sin(a));
        vec3 nozzle = c + out * JET_RADIUS + vec3(0, JET_Y, 0), velocity = out * -JET_IN + vec3(0, JET_UP, 0);
        unsigned int base = (unsigned int)sheet.vertices.size();
        for (int i = 0; i <= ROWS; ++i)
            for (int side = -1; side <= 1; side += 2)
                sheet.addVertex(nozzle, vec3((float)side, jetTime * i / ROWS, 0.0f), stream, velocity);
        for (unsigned int i = 0; i < (unsigned int)ROWS; ++i) {
            sheet.addTriangle(base + 2 * i, base + 2 * i + 1, base + 2 * i + 3);
            sheet.addTriangle(base + 2 * i, base + 2 * i + 3, base + 2 * i + 2);
        }
        base = (unsigned int)sheet.vertices.size();
        vec3 landing = c + out * jetLanding + vec3(0, 0.562f, 0);
        for (int ring = 0; ring <= 3; ++ring)
            for (int i = 0; i <= PATCH; ++i) {
                float b = TWO_PI * i / PATCH, r = PATCH_RADIUS * ring / 3.0f;
                sheet.addVertex(landing + vec3(std::cos(b) * r, 0, std::sin(b) * r), vec3(0, 1, 0), foam,
                                vec3(std::cos(b) * r, std::sin(b) * r, -PATCH_RADIUS));
            }
        for (int ring = 0; ring < 3; ++ring)
            for (int i = 0; i < PATCH; ++i) {
                unsigned int v0 = base + ring * (PATCH + 1) + i, v1 = v0 + PATCH + 1;
                sheet.addTriangle(v0, v0 + 1, v1 + 1);
                sheet.addTriangle(v0, v1 + 1, v1);
            }
    }
    m_waterfallMesh.upload(sheet);
    m_fountainPos = c;
}

// ------------------------------------------------------------- popcorn shop --
void Park::buildPopcornShop() {
    vec3 pos(13.0f, 0.0f, 34.0f);
    MeshBuilder& b = m_static.at(pos);
    mat4 M = translate(pos) * rotateY(PI);   // front (+Z local) faces the path to the north
    Material red = painted(rgb(210, 30, 40));
    Material white = painted(rgb(250, 248, 240));
    Material yellow = painted(rgb(250, 200, 40));
    Random rng(31);

    b.addBox(M * translate(0, 0.075f, 0) * scale(6.6f, 0.15f, 5.0f), concrete(rgb(190, 185, 175)));
    for (int i = 0; i < 12; ++i)   // striped back wall
        b.addBox(M * translate(-2.75f + i * 0.5f, 1.6f, -2.2f) * scale(0.5f, 3.0f, 0.15f), i % 2 ? white : red);
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i < 9; ++i)
            b.addBox(M * translate(side * 3.0f, 1.6f, -2.0f + i * 0.5f) * scale(0.15f, 3.0f, 0.5f), i % 2 ? white : red);
    b.addBox(M * translate(0, 0.65f, 2.2f) * scale(6.0f, 1.1f, 0.15f), red);
    b.addBox(M * translate(0, 1.24f, 2.3f) * scale(6.3f, 0.08f, 0.7f), wood(rgb(170, 120, 70)));
    b.addBox(M * translate(0, 2.8f, 2.2f) * scale(6.15f, 0.6f, 0.15f), white);
    for (int side = -1; side <= 1; side += 2)
        b.addBox(M * translate(side * 3.0f, 1.6f, 2.2f) * scale(0.25f, 3.0f, 0.25f), yellow);
    b.addBox(M * translate(0, 3.2f, 0) * scale(6.9f, 0.2f, 5.3f), red);
    for (int i = 0; i < 12; ++i)   // striped awning
        b.addBox(M * translate(-2.75f + i * 0.5f, 2.42f, 2.85f) * rotateX(0.42f) * scale(0.5f, 0.04f, 1.25f), fabric(i % 2 ? rgb(250, 248, 240) : rgb(210, 30, 40)));
    // roof sign with bulbs
    b.addBox(M * translate(0, 4.0f, 1.8f) * scale(5.2f, 1.3f, 0.15f), yellow);
    Props::text(b, "POPCORN", M * translate(0, 4.0f, 1.9f), 0.13f, 0.08f, emissive(rgb(220, 30, 30), 1.0f));
    Props::text(b, "POPCORN", M * translate(0, 4.0f, 1.7f) * rotateY(PI), 0.13f, 0.08f, emissive(rgb(220, 30, 30), 1.0f));
    for (int i = 0; i < 14; ++i) {
        b.addSphere(M * translate(-2.5f + i * (5.0f / 13.0f), 4.72f, 1.9f) * scale(0.12f), emissive(rgb(255, 240, 200), 2.2f), 6, 4);
        b.addSphere(M * translate(-2.5f + i * (5.0f / 13.0f), 3.28f, 1.9f) * scale(0.12f), emissive(rgb(255, 240, 200), 2.2f), 6, 4);
    }
    // giant popcorn box on the roof
    const mat4 giant = M * translate(-1.75f, 3.3f, -0.7f) * rotateY(0.35f) * scale(13.0f);
    Popcorn::box(b, giant);
    Popcorn::filling(b, giant, 0);

    // popcorn machine on the counter: red foot, glass case with a golden frame, kettle, heap of popcorn
    const mat4 K = M * translate(-1.75f, 1.28f, 2.18f);
    const Material gilt = metal(gold());
    b.addBox(K * translate(0, 0.13f, 0) * scale(0.92f, 0.26f, 0.62f), red);
    b.addBox(K * translate(0, 0.13f, 0.315f) * scale(0.80f, 0.17f, 0.012f), yellow);
    Props::text(b, "POPCORN", K * translate(0, 0.13f, 0.324f), 0.0155f, 0.010f, painted(rgb(200, 26, 36)));
    b.addBox(K * translate(0, 0.27f, 0) * scale(0.96f, 0.025f, 0.66f), gilt);
    for (int x = -1; x <= 1; x += 2)
        for (int z = -1; z <= 1; z += 2) b.addBox(K * translate(x * 0.445f, 0.66f, z * 0.295f) * scale(0.028f, 0.78f, 0.028f), gilt);
    b.addBox(K * translate(0, 0.66f, -0.300f) * scale(0.86f, 0.76f, 0.008f), Material(rgb(224, 208, 170), 0.45f, 0.70f, 0.5f, 60.0f));       // back wall
    b.addBox(K * translate(0, 1.06f, 0) * scale(0.98f, 0.05f, 0.68f), gilt);
    b.addBox(K * translate(0, 1.15f, 0) * scale(0.90f, 0.15f, 0.60f), red);
    b.addBox(K * translate(0, 1.24f, 0) * scale(0.98f, 0.03f, 0.68f), gilt);
    b.addSphere(K * translate(0, 1.29f, 0) * scale(0.12f), gilt, 14, 8);
    b.addBox(K * translate(0, 1.030f, 0.10f) * scale(0.60f, 0.015f, 0.10f), emissive(rgb(255, 220, 150), 2.0f));                     // lamp
    b.addTube(transformPoint(K, vec3(0.0f, 1.04f, -0.05f)), transformPoint(K, vec3(0.0f, 0.90f, -0.05f)), 0.016f, metal(steel()), 8, false);
    b.addCylinder(K * translate(0, 0.84f, -0.05f) * scale(0.30f, 0.15f, 0.30f), metal(steel()), 24, true);
    b.addTorus(K * translate(0, 0.915f, -0.05f), metal(steel()), 0.150f, 0.012f, 24, 6);
    b.addTube(transformPoint(K, vec3(0.13f, 0.86f, -0.05f)), transformPoint(K, vec3(0.30f, 0.93f, -0.05f)), 0.012f, metal(steel()), 8, true);
    m_popcornKettle = K * translate(0.0f, 0.90f, -0.05f);
    b.addBox(K * translate(0, 0.31f, 0) * scale(0.86f, 0.06f, 0.57f), Material(rgb(226, 176, 92), 0.45f, 0.75f, 0.0f, 8.0f));
    for (int layer = 0; layer < 3; ++layer)
        for (int i = -9; i <= 9; ++i)
            for (int k = -6; k <= 6; ++k) {
                const float x = 0.045f * i + 0.022f * (layer % 2) + rng.range(-0.010f, 0.010f), z = 0.045f * k + 0.022f * (layer % 2) + rng.range(-0.010f, 0.010f);
                const float heap = 0.20f * std::exp(-7.0f * (x * x + 1.4f * z * z)), y = 0.345f + heap - 0.035f * (2 - layer) + rng.range(-0.008f, 0.008f);
                const float size = rng.range(0.050f, 0.066f);
                // the lower layers are only visible at the panes
                if (std::fabs(x) > 0.405f || std::fabs(z) > 0.255f || y < 0.32f || (layer < 2 && std::fabs(x) < 0.33f && z < 0.19f)) continue;
                Popcorn::kernel(b, K, vec3(x, y, z), size, rng, 1);
            }
    // filled boxes on the counter
    for (int i = 0; i < 4; ++i) {
        const mat4 B = M * translate(-0.60f + i * 0.40f + rng.range(-0.05f, 0.05f), 1.28f, 2.42f + rng.range(-0.05f, 0.05f)) * rotateY(rng.range(-0.4f, 0.4f));
        Popcorn::box(b, B);
        Popcorn::filling(b, B, 1);
    }
    // soda machine with two taps, a drip tray and cups in front of it
    const mat4 D = M * translate(2.30f, 1.28f, 2.14f);
    const Material blue = painted(rgb(24, 92, 176));
    b.addBox(D * translate(0, 0.03f, 0.055f) * scale(0.66f, 0.06f, 0.53f), metal(steel()));
    b.addBox(D * translate(0, 0.40f, -0.09f) * scale(0.62f, 0.72f, 0.22f), blue);
    b.addBox(D * translate(0, 0.62f, 0.09f) * scale(0.62f, 0.28f, 0.22f), blue);
    b.addBox(D * translate(0, 0.77f, 0.03f) * scale(0.66f, 0.03f, 0.38f), metal(steel()));
    b.addBox(D * translate(0, 0.63f, 0.203f) * scale(0.52f, 0.18f, 0.012f), white);
    Props::text(b, "SODA", D * translate(0, 0.63f, 0.212f), 0.020f, 0.010f, painted(rgb(200, 26, 36)));
    b.addBox(D * translate(0, 0.064f, 0.17f) * scale(0.54f, 0.008f, 0.22f), metal(rgb(70, 74, 82)));
    for (int side = -1; side <= 1; side += 2) {
        b.addTube(transformPoint(D, vec3(side * 0.15f, 0.50f, 0.14f)), transformPoint(D, vec3(side * 0.15f, 0.40f, 0.14f)), 0.018f, metal(steel()), 12, true);
        b.addBox(D * translate(side * 0.15f, 0.445f, 0.185f) * rotateX(-0.25f) * scale(0.045f, 0.11f, 0.014f), side < 0 ? red : painted(rgb(240, 150, 30)));      // lever
        Soda::cup(b, D * translate(side * 0.15f, 0.068f, 0.17f) * rotateY(0.6f * side), 0);
    }
    for (int i = 0; i < 4; ++i)
        Soda::cup(b, M * translate(1.10f + i * 0.20f, 1.28f, 2.44f - 0.10f * (i % 2)) * rotateY(rng.range(-0.6f, 0.6f)), 0);
    // menu board inside
    b.addBox(M * translate(0, 2.2f, -2.1f) * scale(2.4f, 1.0f, 0.05f), painted(rgb(30, 30, 35)));
    Props::text(b, "MENU", M * translate(0, 2.5f, -2.06f), 0.05f, 0.02f, emissive(rgb(255, 220, 120), 1.5f));
    Props::text(b, ("POPCORN " + std::to_string((int)cfg.pricePopcorn)).c_str(), M * translate(0, 2.15f, -2.06f), 0.035f, 0.02f, emissive(rgb(255, 255, 255), 1.0f));
    Props::text(b, ("SODA " + std::to_string((int)cfg.priceSoda)).c_str(), M * translate(0, 1.9f, -2.06f), 0.035f, 0.02f, emissive(rgb(255, 255, 255), 1.0f));

    m_collision.addBoxCentered(pos, 6.6f, 4.8f, 3.5f);
    reserve(pos.x - 4.0f, pos.z - 3.0f, pos.x + 4.0f, pos.z + 3.5f);
    m_alwaysLights.push_back(PointLight(pos + vec3(0, 2.5f, -1.5f), vec3(1.0f, 0.85f, 0.6f), 2.5f, 8.0f));
    m_nightLights.push_back(PointLight(pos + vec3(0, 3.0f, -3.5f), vec3(1.0f, 0.85f, 0.6f), 4.0f, 9.0f));
}

// ----------------------------------------------------------------- can toss --
void Park::buildCanToss() {
    const vec3 pos(26.5f, 0.0f, 27.0f);
    m_canToss.build(m_static.at(pos), pos, PI, m_collision);          // front faces the avenue in the north
    reserve(pos.x - 4.0f, pos.z - 4.0f, pos.x + 4.0f, pos.z + 4.0f);
    m_alwaysLights.push_back(PointLight(pos + vec3(0, 2.8f, 0.2f), vec3(1.0f, 0.88f, 0.68f), 2.8f, 8.0f));
    m_nightLights.push_back(PointLight(pos + vec3(0, 3.2f, -3.8f), vec3(1.0f, 0.85f, 0.6f), 3.5f, 9.0f));
}

// ------------------------------------------------------------ balloon stand --
void Park::buildBalloonStand() {
    const vec3 pos(13.2f, 0.0f, 12.9f);
    m_balloons.build(m_static.at(pos), pos, m_collision);              // front faces the avenue in the south
    reserve(pos.x - 2.5f, pos.z - 2.5f, pos.x + 2.5f, pos.z + 2.0f);
}

// ------------------------------------------------------------- shading demo --
void Park::buildShadingDemo() {
    MeshBuilder& b = m_static.at(DEMO_CENTER);
    vec3 c = DEMO_CENTER;
    // Coarse floor: only 2 x 2 quads. Per-vertex (Gouraud) lighting cannot show a
    // spot-light pool in its middle, per-pixel (Phong) lighting can.
    b.addBox(translate(c + vec3(0, 0.15f, 0)) * scale(10.0f, 0.3f, 7.0f), concrete(rgb(150, 145, 140)));
    b.addPlaneGrid(translate(c + vec3(0, 0.31f, 0)) * scale(10.0f, 1.0f, 7.0f), Material(rgb(225, 225, 230), 0.35f, 0.85f, 0.6f, 40.0f), 2, 2);
    m_collision.addPlatform(c.x - 5.0f, c.z - 3.5f, c.x + 5.0f, c.z + 3.5f, 0.31f);

    // three low-polygon spheres with different materials
    const Material mats[3] = {
        Material(Materials::gold(), 0.25f, 0.6f, 1.0f, 128.0f),   // polished metal
        Material(rgb(200, 30, 40), 0.35f, 0.8f, 0.6f, 48.0f),    // plastic
        Material(rgb(80, 150, 200), 0.40f, 0.9f, 0.03f, 4.0f),   // matte
    };
    const char* labels[3] = {"METAL", "PLASTIC", "MATTE"};
    for (int i = 0; i < 3; ++i) {
        vec3 p = c + vec3(-3.5f + i * 3.5f, 0.0f, 0.0f);
        b.addCylinder(translate(p + vec3(0, 0.85f, 0)) * scale(0.8f, 1.1f, 0.8f), concrete(rgb(235, 235, 235)), 16, true);
        b.addSphere(translate(p + vec3(0, 2.0f, 0)) * scale(1.3f), mats[i], 12, 8);
        Props::text(b, labels[i], translate(p + vec3(0, 0.75f, 0.42f)), 0.04f, 0.02f, painted(rgb(40, 40, 45)));
        m_collision.addCircle(p, 0.5f);
    }
    // spot-light pole
    vec3 pole = c + vec3(0.0f, 0.0f, 4.5f);
    b.addTube(pole, pole + vec3(0, 7.2f, 0), 0.1f, metal(rgb(50, 50, 55)), 10, true);
    b.addTube(pole + vec3(0, 7.2f, 0), pole + vec3(0, 7.2f, -1.6f), 0.06f, metal(rgb(50, 50, 55)), 8, true);
    b.addCone(translate(pole + vec3(0, 7.05f, -1.6f)) * scale(0.6f, 0.45f, 0.6f), metal(rgb(50, 50, 55)), 12);
    b.addDisc(translate(pole + vec3(0, 6.82f, -1.6f)) * rotateX(PI) * scale(0.5f, 1.0f, 0.5f), emissive(rgb(255, 250, 230), 3.0f), 12);
    m_collision.addCircle(pole, 0.3f);
    SpotLight spot;
    spot.position = pole + vec3(0, 6.8f, -1.6f);
    spot.direction = normalize(c + vec3(0, 0.3f, -0.5f) - spot.position);
    spot.color = vec3(1.0f, 0.97f, 0.9f);
    spot.intensity = cfg.spotLightIntensity * 0.6f;
    spot.radius = 16.0f;
    spot.innerAngleDeg = 16.0f;
    spot.outerAngleDeg = 24.0f;
    m_alwaysSpots.push_back(spot);

    Props::signBoard(b, c + vec3(0.0f, 0.0f, -4.6f), 0.0f, "SHADING DEMO", rgb(30, 40, 90), rgb(255, 230, 120), 3.2f, 0.07f);
    Props::signBoard(b, c + vec3(0.0f, 0.0f, -4.6f), 0.0f, "1 GOURAUD   2 PHONG", rgb(30, 40, 90), rgb(255, 255, 255), 2.15f, 0.045f);
    reserve(c.x - 7.0f, c.z - 7.0f, c.x + 7.0f, c.z + 7.0f);

    MeshBuilder marker;
    marker.addSphere(scale(0.3f), emissive(rgb(255, 245, 220), 4.0f), 10, 8);
    m_demoLightMesh.upload(marker);
}

// ------------------------------------------------------------ street lights --
void Park::buildStreetLights() {
    struct Lamp { float x, z, yaw; };
    std::vector<Lamp> lamps;
    // main avenue (alternating sides, arm over the path)
    int i = 0;
    for (float z = 42.0f; z > -32.0f; z -= 13.0f, ++i) {
        if (z > 6.0f && z < 30.0f) continue;      // plaza
        if (z > -28.5f && z < -19.5f) continue;   // north avenue crossing
        Lamp l = {i % 2 == 0 ? 4.2f : -4.2f, z, i % 2 == 0 ? -PI * 0.5f : PI * 0.5f};
        lamps.push_back(l);
    }
    i = 0;
    for (float x = -44.0f; x < 50.0f; x += 14.0f, ++i) {
        if (x > -12.0f && x < 12.0f) continue;   // plaza
        if (x > -37.0f && x < -29.0f) continue;  // ride spur paths
        Lamp l = {x, i % 2 == 0 ? 21.8f : 14.2f, i % 2 == 0 ? PI : 0.0f};
        lamps.push_back(l);
    }
    i = 0;
    for (float x = -44.0f; x < 20.0f; x += 14.0f, ++i) {
        if (std::fabs(x) < 6.0f) continue;       // main avenue crossing
        if (x > -41.0f && x < -35.0f) continue;  // ferris spur
        Lamp l = {x, i % 2 == 0 ? -19.8f : -28.2f, i % 2 == 0 ? PI : 0.0f};
        lamps.push_back(l);
    }
    const float road = 81.0f + OUTSIDE_SHIFT;
    const float gate = PARK_MAX_Z;
    const Lamp extra[] = {
        {16.0f, 25.3f, 0.0f},
        {-10.5f, 7.5f, PI * 0.75f}, {10.5f, 7.5f, -PI * 0.75f},
        {-15.0f, gate + 7.0f, PI * 0.5f}, {15.0f, gate + 7.0f, -PI * 0.5f},
        {59.6f, 13.0f, -PI * 0.5f}, {-41.2f, -31.0f, PI * 0.5f}, {-30.7f, 22.5f, -PI * 0.5f}, {-36.3f, 11.0f, PI * 0.5f},
        {-40.0f, road, 0.0f}, {-20.0f, road, 0.0f}, {20.0f, road, 0.0f}, {40.0f, road, 0.0f},
    };
    for (size_t k = 0; k < sizeof(extra) / sizeof(extra[0]); ++k) lamps.push_back(extra[k]);

    for (size_t k = 0; k < lamps.size(); ++k) {
        vec3 p(lamps[k].x, 0.0f, lamps[k].z);
        vec3 lamp = Props::streetLight(m_static.at(p), p, lamps[k].yaw);
        m_nightLights.push_back(PointLight(lamp, vec3(1.0f, 0.78f, 0.5f), cfg.streetLightIntensity, cfg.streetLightRadius));
        m_collision.addCircle(p, 0.25f);
        reserve(p.x - 1.0f, p.z - 1.0f, p.x + 1.0f, p.z + 1.0f);
    }
}

// --------------------------------------------------- ride signs & queues ---
void Park::buildRideDecorations() {
    MeshBuilder& b = m_static.at(vec3(-36.0f, 0.0f, 0.0f));
    Props::signBoard(b, vec3(-46.0f, 0.0f, -30.0f), 0.0f, "FERRIS WHEEL", rgb(180, 30, 40), rgb(255, 240, 200), 3.0f, 0.08f);
    Props::signBoard(b, vec3(-46.0f, 0.0f, 22.5f), 0.0f, "PIRATE SHIP", rgb(80, 45, 25), rgb(255, 210, 90), 3.0f, 0.08f);
    Props::signBoard(b, vec3(-41.0f, 0.0f, 12.0f), 0.0f, "CHAIR SWING", rgb(210, 150, 20), rgb(255, 255, 255), 3.0f, 0.08f);
    Props::signBoard(m_static.at(vec3(-6.5f, 0, -31.5f)), vec3(-6.5f, 0.0f, -31.5f), 0.0f, "PARK TRAIN", rgb(40, 90, 60), rgb(255, 240, 200), 2.6f, 0.07f);
    const vec3 signs[4] = {vec3(-46.0f, 0, -30.0f), vec3(-46.0f, 0, 22.5f), vec3(-41.0f, 0, 12.0f), vec3(-6.5f, 0, -31.5f)};
    for (int i = 0; i < 4; ++i) {
        reserve(signs[i].x - 4.0f, signs[i].z - 1.0f, signs[i].x + 4.0f, signs[i].z + 1.0f);
        m_collision.addBoxCentered(signs[i], 3.0f, 0.4f, 4.0f);
    }

    Props::signBoard(m_static.at(vec3(6.0f, 0, -11.6f)), vec3(5.9f, 0.0f, -11.9f), -PI * 0.5f, "CAROUSEL", rgb(176, 28, 48), rgb(255, 240, 200), 2.6f, 0.055f);
    m_collision.addBoxCentered(vec3(5.9f, 0, -11.9f), 0.4f, 3.0f, 3.0f);
    Props::signBoard(m_static.at(vec3(25.0f, 0, 33.6f)), vec3(18.0f, 0.0f, 33.2f), PI, "TEA CUPS", rgb(206, 90, 140), rgb(255, 250, 235), 2.6f, 0.050f);
    m_collision.addBoxCentered(vec3(18.0f, 0, 33.2f), 2.9f, 0.4f, 3.0f);

    // queue barriers next to the boarding paths
    Props::queueBarrier(m_static.at(vec3(-36.6f, 0, -30.0f)), vec3(-36.6f, 0, -33.0f), vec3(-36.6f, 0, -28.0f));
    Props::queueBarrier(m_static.at(vec3(54.2f, 0, 12.0f)), vec3(54.2f, 0, 10.0f), vec3(54.2f, 0, 14.0f));
    Props::queueBarrier(m_static.at(vec3(-34.4f, 0, 11.0f)), vec3(-34.4f, 0, 9.0f), vec3(-34.4f, 0, 14.0f));
    Props::queueBarrier(m_static.at(vec3(-2.4f, 0, -32.0f)), vec3(-2.4f, 0, -33.5f), vec3(-2.4f, 0, -30.0f));
}

// ---------------------------------------------------------------- scenery --
void Park::buildScenery() {
    Random rng(2024);
    // benches + bins along the avenues (facing the path)
    struct BenchSpot { float x, z, yaw; };
    const BenchSpot benches[] = {
        {4.7f, 36.0f, -PI * 0.5f}, {-4.7f, 36.0f, PI * 0.5f}, {4.7f, -4.0f, -PI * 0.5f}, {-4.7f, -4.0f, PI * 0.5f},
        {4.7f, -15.0f, -PI * 0.5f},
        {-20.0f, 21.7f, PI}, {20.0f, 21.7f, PI}, {34.0f, 21.7f, PI}, {-20.0f, 14.3f, 0.0f}, {36.0f, 14.3f, 0.0f},
        {-23.0f, -20.3f, PI}, {-9.0f, -27.7f, 0.0f}, {16.0f, -27.7f, 0.0f}, {12.0f, 25.2f, 0.0f},
    };
    for (size_t i = 0; i < sizeof(benches) / sizeof(benches[0]); ++i) {
        vec3 p(benches[i].x, 0.0f, benches[i].z);
        Props::bench(m_static.at(p), p, benches[i].yaw);
        BenchPlace place = {p, benches[i].yaw, 0.0f};
        m_benches.push_back(place);
        m_collision.addCircle(p, 0.8f, 1.0f);
        vec3 bin = p + transformVector(rotateY(benches[i].yaw), vec3(1.4f, 0.0f, 0.0f));
        Props::trashBin(m_static.at(bin), bin);
        m_bins.push_back(bin);
        for (int k = 0; k < 4; ++k) {                              // boxes of other visitors
            const float a = 1.6f * k + 0.7f * (float)i;
            Popcorn::box(m_static.at(bin), translate(bin + vec3(0.11f * std::cos(a), 0.635f + 0.018f * k, 0.11f * std::sin(a))) * rotateY(a) * rotateX(1.35f) * translate(0.0f, -0.08f, 0.0f));
        }
        m_collision.addCircle(bin, 0.35f, 1.0f);
        reserve(p.x - 1.8f, p.z - 1.8f, p.x + 1.8f, p.z + 1.8f);
    }

    // island inside the loop of the train
    m_plants.addTree(m_train->center + vec3(0.0f, 0.0f, 0.0f), 1.15f, rng);
    m_plants.addConifer(m_train->center + vec3(-14.0f, 0.0f, -3.0f), 0.95f, rng);
    m_plants.addConifer(m_train->center + vec3(14.0f, 0.0f, 3.0f), 0.95f, rng);

    // trees and bushes in the free areas of the park
    int trees = 0;
    for (int attempt = 0; attempt < 2500 && trees < 120; ++attempt) {
        float x = rng.range(PARK_MIN_X + 3.0f, PARK_MAX_X - 3.0f);
        float z = rng.range(PARK_MIN_Z + 3.0f, PARK_MAX_Z - 3.0f);
        if (!isFree(x, z, 2.2f)) continue;
        vec3 p(x, 0.0f, z);
        float size = rng.range(0.85f, 1.3f);
        bool conifer = rng.next01() > 0.7f;
        if (conifer) m_plants.addConifer(p, size, rng);
        else m_plants.addTree(p, size, rng);
        m_collision.addCircle(p, conifer ? 1.0f * size : 0.35f);   // branches of conifers reach the ground
        reserve(x - 2.5f, z - 2.5f, x + 2.5f, z + 2.5f);
        ++trees;
    }
    int bushes = 0;
    for (int attempt = 0; attempt < 1500 && bushes < 90; ++attempt) {
        float x = rng.range(PARK_MIN_X + 2.0f, PARK_MAX_X - 2.0f);
        float z = rng.range(PARK_MIN_Z + 2.0f, PARK_MAX_Z - 2.0f);
        if (!isFree(x, z, 0.9f)) continue;
        vec3 p(x, 0.0f, z);
        float size = rng.range(0.75f, 1.25f);
        m_plants.addBush(p, size, rng);
        m_collision.addCircle(p, 0.5f * size, 0.8f);
        reserve(x - 1.0f, z - 1.0f, x + 1.0f, z + 1.0f);
        ++bushes;
    }
    // a few flower beds in open lawns
    for (int attempt = 0, beds = 0; attempt < 400 && beds < 10; ++attempt) {
        float x = rng.range(PARK_MIN_X + 5.0f, PARK_MAX_X - 5.0f);
        float z = rng.range(PARK_MIN_Z + 5.0f, PARK_MAX_Z - 5.0f);
        if (!isFree(x, z, 2.5f)) continue;
        vec3 p(x, 0.0f, z);
        Props::flowerBed(m_static.at(p), p, 3.0f, 2.0f, rng);
        m_collision.addBoxCentered(p, 3.0f, 2.0f, 0.5f);
        reserve(x - 2.0f, z - 1.5f, x + 2.0f, z + 1.5f);
        ++beds;
    }

    // forest around the outside of the park
    int outside = 0;
    for (int attempt = 0; attempt < 3000 && outside < 170; ++attempt) {
        float x = rng.range(-150.0f, 150.0f);
        float z = rng.range(-160.0f, 170.0f);
        bool insidePark = x > PARK_MIN_X - 4.0f && x < PARK_MAX_X + 4.0f && z > PARK_MIN_Z - 4.0f && z < PARK_MAX_Z + 4.0f;
        bool onRoad = z > 74.0f + OUTSIDE_SHIFT && z < 112.0f + OUTSIDE_SHIFT;
        if (insidePark || onRoad || !isFree(x, z, 1.0f)) continue;
        vec3 p(x, 0.0f, z);
        float size = rng.range(1.0f, 1.6f);
        bool conifer = rng.next01() < 0.55f;
        if (conifer) m_plants.addConifer(p, size, rng);
        else m_plants.addTree(p, size, rng);
        m_collision.addCircle(p, conifer ? 1.0f * size : 0.45f);
        reserve(x - 3.0f, z - 3.0f, x + 3.0f, z + 3.0f);
        ++outside;
    }
}

// ---------------------------------------------------- road + parking area --
void Park::buildOutside() {
    // road
    for (float x = -150.0f; x < 150.0f; x += 50.0f) {
        vec3 c(x + 25.0f, 0.02f, 87.0f + OUTSIDE_SHIFT);
        MeshBuilder& b = m_flat.at(c);
        b.addPlaneGrid(translate(c) * scale(50.0f, 1.0f, 10.0f), asphalt(rgb(55, 57, 62)), 13, 3);
        for (float dx = 1.0f; dx < 50.0f; dx += 5.0f)
            b.addBlock(vec3(x + dx + 1.0f, 0.035f, 87.0f + OUTSIDE_SHIFT), vec3(2.2f, 0.01f, 0.18f), painted(rgb(240, 240, 235)));
        b.addPlaneGrid(translate(x + 25.0f, 0.06f, 80.5f + OUTSIDE_SHIFT) * scale(50.0f, 1.0f, 3.0f), paving(rgb(160, 155, 146)), 13, 1);
        b.addPlaneGrid(translate(x + 25.0f, 0.06f, 93.5f + OUTSIDE_SHIFT) * scale(50.0f, 1.0f, 3.0f), paving(rgb(160, 155, 146)), 13, 1);
    }
    // parking lot with cars
    vec3 lot(40.0f, 0.03f, 103.0f + OUTSIDE_SHIFT);
    MeshBuilder& b = m_static.at(lot);
    m_flat.at(lot).addPlaneGrid(translate(lot) * scale(44.0f, 1.0f, 16.0f), asphalt(rgb(70, 72, 76)), 12, 4);
    for (int i = 0; i <= 10; ++i)
        b.addBlock(vec3(19.0f + i * 4.2f, 0.045f, 103.0f + OUTSIDE_SHIFT), vec3(0.12f, 0.01f, 5.0f), painted(rgb(240, 240, 235)));
    const vec3 carColors[6] = {rgb(200, 30, 30), rgb(30, 80, 180), rgb(230, 230, 230), rgb(40, 40, 45), rgb(240, 190, 40), rgb(60, 140, 80)};
    int slots[6] = {0, 2, 3, 5, 7, 9};
    for (int i = 0; i < 6; ++i) {
        vec3 p(21.1f + slots[i] * 4.2f, 0.0f, 103.0f + OUTSIDE_SHIFT);
        car(b, p, (i % 2) ? 0.0f : PI, carColors[i]);
        m_collision.addBoxCentered(p, 2.0f, 4.4f, 1.6f);
    }
    reserve(-150.0f, 76.0f + OUTSIDE_SHIFT, 150.0f, 112.0f + OUTSIDE_SHIFT);

    // keep the player near the park: invisible boundary
    m_collision.addBox(-160.0f, 118.0f + OUTSIDE_SHIFT, 160.0f, 120.0f + OUTSIDE_SHIFT);
    m_collision.addBox(-160.0f, -120.0f, 160.0f, -118.0f);
    m_collision.addBox(-160.0f, -120.0f, -158.0f, 120.0f);
    m_collision.addBox(158.0f, -120.0f, 160.0f, 120.0f);
}

// ----------------------------------------------------------------- people --
void Park::buildPeople() {
    Crowd& c = m_crowd;
    c.setGroundHeight([this](float x, float z) {
        // brick ring around the plaza (torus, see buildPlaza)
        float ring = (horizontalDistance(vec3(x, 0.0f, z), vec3(0.0f, 0.0f, 18.0f)) - 8.5f) / 0.6f;
        float brick = std::fabs(ring) < 1.0f ? 0.12f + 0.06f * std::sqrt(1.0f - ring * ring) : 0.0f;
        return maxf(brick, pathHeight(x, z));
    });

    c.setSolids([this](const vec3& p, float radius) { return m_collision.resolve(p, radius, p.y, 1); });

    // ---- way points on the paths ----
    const float WIDE = 1.9f, NARROW = 0.9f;
    int ring[8];                                             // around the fountain
    for (int i = 0; i < 8; ++i) {
        float a = i * PI * 0.25f;                            // 0 = east, 2 = south, 4 = west, 6 = north
        ring[i] = c.addNode(std::cos(a) * 5.75f, 18.0f + std::sin(a) * 5.75f, 0.2f);
    }
    for (int i = 0; i < 8; ++i) c.connect(ring[i], ring[(i + 1) % 8]);

    c.addObstacle(vec3(0.0f, 0.0f, 18.0f), 4.8f);
    for (int i = 0; i < 4; ++i) c.addObstacle(m_benches[i].pos, 0.8f);   // the four plaza benches
    for (int i = -1; i <= 1; i += 2) c.addObstacle(vec3(i * 7.5f, 0.0f, 27.0f), 0.35f);           // signposts
    for (size_t i = 4; i < m_benches.size(); ++i) c.addObstacle(m_benches[i].pos, 0.8f);
    for (size_t i = 0; i < m_bins.size(); ++i) c.addObstacle(m_bins[i], 0.36f);

    int gate = c.addNode(0.0f, 42.5f, WIDE), shopTurn = c.addNode(0.0f, 28.5f, WIDE);
    c.connect(gate, shopTurn);
    c.connect(shopTurn, ring[2]);
    int shopPath = c.addNode(9.0f, 28.1f, NARROW), shop = c.addNode(12.5f, 30.6f, 0.3f);
    c.connect(shopTurn, shopPath);
    c.connect(shopPath, shop);
    c.setPopcornShop(shop, vec3(12.5f, 0.0f, 31.7f));
    for (size_t i = 0; i < m_bins.size(); ++i) c.addBin(m_bins[i]);

    int east1 = c.addNode(13.0f, 18.0f, WIDE), east2 = c.addNode(33.0f, 18.0f, WIDE), east3 = c.addNode(56.0f, 18.0f, 1.6f);
    int coaster = c.addNode(56.3f, 11.5f, NARROW);
    int eastTurn = c.addNode(43.0f, 18.0f, WIDE), bumpers = c.addNode(43.0f, 25.8f, NARROW);
    c.connect(ring[0], east1); c.connect(east1, east2); c.connect(east2, eastTurn); c.connect(eastTurn, east3); c.connect(east3, coaster);
    c.connect(eastTurn, bumpers);
    int cupsTurn = c.addNode(18.6f, 30.6f, 0.6f), cups = c.addNode(22.2f, 31.0f, NARROW);
    c.connect(shopPath, cupsTurn); c.connect(cupsTurn, cups);

    int west1 = c.addNode(-13.0f, 18.0f, WIDE), west2 = c.addNode(-33.0f, 18.0f, WIDE), west3 = c.addNode(-43.5f, 18.0f, WIDE);
    int pirate = c.addNode(-34.0f, 20.6f, 0.8f), swing = c.addNode(-32.7f, 10.0f, 0.7f);
    c.connect(ring[4], west1); c.connect(west1, west2); c.connect(west2, west3);
    c.connect(west2, pirate); c.connect(west2, swing);

    int north1 = c.addNode(0.0f, 7.0f, WIDE), north2 = c.addNode(0.0f, -10.0f, WIDE), north3 = c.addNode(0.0f, -24.0f, WIDE);
    c.connect(ring[6], north1); c.connect(north1, north2); c.connect(north2, north3);
    int train = c.addNode(0.6f, -32.0f, 0.8f), northEast = c.addNode(17.0f, -24.0f, WIDE);
    c.connect(north3, train); c.connect(north3, northEast);
    int carousel = c.addNode(4.8f, -7.4f, 0.7f), tower = c.addNode(-6.2f, -9.0f, 0.8f);
    c.connect(north2, carousel); c.connect(north2, tower);
    int northWest = c.addNode(-20.0f, -24.0f, WIDE), ferrisTurn = c.addNode(-38.3f, -24.0f, 1.2f), ferris = c.addNode(-38.4f, -31.5f, 0.8f);
    c.connect(north3, northWest); c.connect(northWest, ferrisTurn); c.connect(ferrisTurn, ferris);

    c.populate((int)clampf(cfg.visitors, 0.0f, 150.0f));
    if (cfg.visitors > 0.0f) {
        // ---- people on some of the benches (seat height 0.47 m, bench front = +Z) and the popcorn seller ----
        // One place always stays free for the player.
        for (size_t i = 0; i < m_benches.size(); ++i) {
            float x = i % 2 == 0 ? 0.42f : (i % 3 == 0 ? -0.42f : 0.0f);
            if (x == 0.0f) continue;
            c.addSitting(benchMatrix(m_benches[i]) * translate(x, 1.21f, 0.04f));
            m_benches[i].freeX = -x;
        }
        c.addStanding(vec3(12.0f, 0.15f, 32.9f), 0.0f);
        c.addStanding(vec3(13.0f, 0.0f, 12.5f), PI);                       // balloon seller
    }

    // the benches on the station platform of the train
    for (size_t i = 0; i < m_train->benches.size(); ++i) {
        BenchPlace place = {m_train->benches[i], PI, 0.0f};
        m_benches.push_back(place);
    }

    // ---- passengers (seat height correction, legs visible, may raise their arms) ----
    c.addRiders(m_ferris.get(), true, false);
    m_coaster->riderOffsetY = 0.02f;
    c.addRiders(m_coaster.get(), true, true);
    c.addRiders(m_pirate.get(), true, true);
    m_swing->riderOffsetY = -0.04f;
    c.addRiders(m_swing.get(), true, false);
    m_train->riderOffsetY = 0.04f;
    c.addRiders(m_train.get(), true, false);
    c.addRiders(m_carousel.get(), true, false);
    c.addRiders(m_tower.get(), true, true);
    c.addRiders(m_bumpers.get(), true, false);
    c.addRiders(m_cups.get(), true, false);
}
