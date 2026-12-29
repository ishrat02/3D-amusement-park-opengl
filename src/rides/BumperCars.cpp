#include "rides/BumperCars.h"
#include "core/Config.h"
#include "core/Parallel.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;
using namespace sculpting;

namespace {
const float HALF_X = 9.4f, HALF_Z = 6.0f;                  // driving area
const float FLOOR = 0.26f, ROOF = 4.0f;
const float REACH = 0.36f, ROUND = 0.62f;                  // outline: two circles at +-REACH with radius ROUND
const float MASS = 1.0f, INERTIA = 0.36f, BOUNCE = 0.55f;  // per car; moment of inertia relative to the mass
const vec3  WHEEL(0.0f, 0.675f, -0.140f);                // middle of the steering wheel
const float WHEEL_R = 0.150f, RIM = 0.017f, WHEEL_TILT = 0.72f;
const float EYE = 1.10f;                                   // eye of the driver above the floor
const vec3 CAR_COLORS[6] = {rgb(212, 30, 44), rgb(26, 96, 204), rgb(246, 186, 28), rgb(36, 156, 84), rgb(236, 96, 168), rgb(120, 60, 180)};

vec3 heading(float yaw) { return vec3(-std::sin(yaw), 0.0f, -std::cos(yaw)); }
float crossY(const vec3& a, const vec3& b) { return a.z * b.x - a.x * b.z; }       // y component of a x b
float wrapAngle(float a) { return wrapf(a + PI, TWO_PI) - PI; }
}

BumperCars::BumperCars(const vec3& base, StaticBatch& batch, CollisionWorld& collision) : Ride("BUMPER CARS", (int)cfg.priceBumperCars) {
    m_base = base;
    center = base;
    boardingPoint = base + vec3(0.0f, 0.0f, -HALF_Z - 1.9f);
    exitPoint = base + vec3(1.2f, 0.0f, -HALF_Z - 2.6f);
    for (int i = 0; i < CARS; ++i) {                        // parked along the edges, facing the middle
        Car& c = m_cars[i];
        const bool north = i % 2 == 0;
        c.p = vec3(-7.2f + 1.8f * i, 0.0f, north ? -4.6f : 4.6f);
        c.yaw = north ? PI : 0.0f;
        c.goal = vec3(0.0f);
    }
    buildHall(batch, collision);
    buildCars();
}

void BumperCars::buildHall(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    const mat4 B = translate(m_base);
    const Material navy = painted(rgb(24, 40, 92)), red = painted(rgb(206, 30, 46)), white = painted(rgb(246, 244, 236)), rubber(rgb(26, 26, 28), 0.35f, 0.75f, 0.18f, 12.0f);
    const Material steelMat = metal(rgb(196, 198, 204));
    // platform with steps on the entrance side, driving floor of steel plates
    b.addBlock(m_base + vec3(0, 0.5f * FLOOR - 0.01f, 0), vec3(2 * HALF_X + 1.6f, FLOOR - 0.02f, 2 * HALF_Z + 1.6f), concrete(rgb(170, 168, 164)));
    for (int i = 0; i < 9; ++i)
        for (int k = 0; k < 6; ++k) {
            const float sx = 2 * HALF_X / 9, sz = 2 * HALF_Z / 6;
            Material plate((i + k) % 2 ? rgb(92, 96, 106) : rgb(82, 86, 96), 0.35f, 0.62f, 0.55f, 46.0f, 0.0f, SurfaceType::Metal);
            b.addPlaneGrid(B * translate(-HALF_X + (i + 0.5f) * sx, FLOOR, -HALF_Z + (k + 0.5f) * sz) * scale(sx - 0.015f, 1.0f, sz - 0.015f), plate, 1, 1);
        }
    b.addBlock(m_base + vec3(0, 0.07f, -HALF_Z - 1.25f), vec3(5.0f, 0.14f, 0.9f), concrete(rgb(186, 182, 174)));
    col.addPlatform(m_base.x - 2.5f, m_base.z - HALF_Z - 1.7f, m_base.x + 2.5f, m_base.z - HALF_Z - 0.8f, 0.14f);

    // rubber wall around the floor
    struct Side { vec3 a, c; };
    const float x = HALF_X + 0.10f, z = HALF_Z + 0.10f;
    const Side sides[4] = {{vec3(-x, 0, -z), vec3(x, 0, -z)}, {vec3(x, 0, -z), vec3(x, 0, z)}, {vec3(x, 0, z), vec3(-x, 0, z)}, {vec3(-x, 0, z), vec3(-x, 0, -z)}};
    for (int i = 0; i < 4; ++i) {
        const vec3 a = m_base + sides[i].a, c = m_base + sides[i].c;
        b.addTube(a + vec3(0, FLOOR + 0.20f, 0), c + vec3(0, FLOOR + 0.20f, 0), 0.115f, rubber, 14, true);
        b.addBeam(a + vec3(0, FLOOR + 0.05f, 0), c + vec3(0, FLOOR + 0.05f, 0), 0.2f, 0.12f, steelMat);
        b.addBeam(a + vec3(0, FLOOR + 0.36f, 0), c + vec3(0, FLOOR + 0.36f, 0), 0.2f, 0.07f, painted(rgb(250, 200, 40)));
        col.addWall(a, c, 0.35f, 1.5f);
        b.addTube(a + vec3(0, FLOOR - 0.015f, 0), a + vec3(0, FLOOR + 0.41f, 0), 0.155f, rubber, 20, true);        // corner
    }
    // columns, roof frame and the wire mesh that brings the electricity to the cars
    const float cx[5] = {-x - 0.35f, -0.5f * x - 0.2f, 0.0f, 0.5f * x + 0.2f, x + 0.35f};
    for (int i = 0; i < 5; ++i)
        for (int side = -1; side <= 1; side += 2) {
            if (i == 2 && side < 0) continue;               // the entrance stays open
            const vec3 p = m_base + vec3(cx[i], 0, side * (z + 0.35f));
            b.addTube(p, p + vec3(0, ROOF + 0.1f, 0), 0.10f, white, 14, true);
            for (int k = 0; k < 6; ++k) b.addTube(p + vec3(0, 0.55f + 0.6f * k, 0), p + vec3(0, 0.80f + 0.6f * k, 0), 0.105f, red, 14, false);
            b.addSphere(translate(p + vec3(0, 0.12f, 0)) * scale(0.34f, 0.24f, 0.34f), steelMat, 14, 6);
            col.addCircle(p, 0.16f);
        }
    const float rx = x + 0.75f, rz = z + 0.75f;
    b.addPlaneGrid(B * translate(0, ROOF, 0) * scale(2 * rx, 1.0f, 2 * rz), Material(rgb(150, 156, 170), 0.50f, 0.60f, 0.25f, 20.0f), 8, 6);
    for (int i = 0; i <= 18; ++i) {
        const float t = -HALF_X + 2 * HALF_X * i / 18.0f;
        b.addTube(m_base + vec3(t, ROOF - 0.06f, -HALF_Z), m_base + vec3(t, ROOF - 0.06f, HALF_Z), 0.012f, steelMat, 4, false);
        if (i <= 12) {
            const float u = -HALF_Z + 2 * HALF_Z * i / 12.0f;
            b.addTube(m_base + vec3(-HALF_X, ROOF - 0.06f, u), m_base + vec3(HALF_X, ROOF - 0.06f, u), 0.012f, steelMat, 4, false);
        }
    }
    // lamps below the ceiling
    const vec3 neon[4] = {rgb(255, 90, 140), rgb(100, 200, 255), rgb(255, 220, 110), rgb(140, 255, 160)};
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 2; ++k) {
            const vec3 p = m_base + vec3(-6.9f + 4.6f * i, ROOF - 0.10f, k ? 2.9f : -2.9f);
            b.addTube(p - vec3(1.3f, 0, 0), p + vec3(1.3f, 0, 0), 0.05f, emissive(neon[(i + k) % 4], 2.0f), 8, true);
        }
    // hipped roof with stripes
    const float ridge = 1.35f, rlen = rx - rz * 0.85f;
    const int STRIPES = 22;
    for (int side = -1; side <= 1; side += 2) {
        for (int i = 0; i < STRIPES; ++i) {
            const float t0 = -1.0f + 2.0f * i / STRIPES, t1 = -1.0f + 2.0f * (i + 1) / STRIPES;
            const Material& m = i % 2 ? white : navy;
            const vec3 n = normalize(vec3(0, rz, side * ridge));
            unsigned int v = b.addVertex(m_base + vec3(t0 * rx, ROOF + 0.62f, side * rz), n, m);
            b.addVertex(m_base + vec3(t1 * rx, ROOF + 0.62f, side * rz), n, m);
            b.addVertex(m_base + vec3(t1 * rlen, ROOF + 0.62f + ridge, 0), n, m);
            b.addVertex(m_base + vec3(t0 * rlen, ROOF + 0.62f + ridge, 0), n, m);
            b.addTriangle(v, v + 1, v + 2);
            b.addTriangle(v, v + 2, v + 3);
        }
        const vec3 n = normalize(vec3(side * ridge, rx - rlen, 0));
        unsigned int v = b.addVertex(m_base + vec3(side * rx, ROOF + 0.62f, -rz), n, navy);
        b.addVertex(m_base + vec3(side * rx, ROOF + 0.62f, rz), n, navy);
        b.addVertex(m_base + vec3(side * rlen, ROOF + 0.62f + ridge, 0), n, navy);
        b.addTriangle(v, v + 1, v + 2);
    }
    // board around the roof with stars and running lights
    for (int i = 0; i < 4; ++i) {
        const bool along = i % 2 == 0;
        const float len = along ? 2 * rx : 2 * rz;
        const vec3 mid = m_base + (along ? vec3(0, 0, i ? rz : -rz) : vec3(i == 1 ? rx : -rx, 0, 0)) + vec3(0, ROOF + 0.30f, 0);
        const vec3 dir = along ? vec3(1, 0, 0) : vec3(0, 0, 1);
        b.addBlock(mid, along ? vec3(len + 0.14f, 0.68f, 0.14f) : vec3(0.14f, 0.68f, len + 0.14f), red);
        const int bulbs = (int)(len / 0.55f);
        const vec3 out = along ? vec3(0, 0, i ? 0.1f : -0.1f) : vec3(i == 1 ? 0.1f : -0.1f, 0, 0);
        for (int k = 0; k <= bulbs; ++k) {
            const vec3 p = mid + out + dir * (len * ((float)k / bulbs - 0.5f));
            b.addSphere(translate(p + vec3(0, 0.29f, 0)) * scale(0.11f), emissive(k % 2 ? rgb(255, 236, 170) : rgb(255, 120, 90), 2.4f), 6, 4);
            b.addSphere(translate(p - vec3(0, 0.29f, 0)) * scale(0.11f), emissive(k % 2 ? rgb(255, 120, 90) : rgb(255, 236, 170), 2.4f), 6, 4);
        }
    }
    // name above the entrance
    b.addBlock(m_base + vec3(0, ROOF + 1.22f, -rz - 0.02f), vec3(7.4f, 1.15f, 0.16f), navy);
    b.addBlock(m_base + vec3(0, ROOF + 1.22f, -rz - 0.015f), vec3(7.6f, 1.35f, 0.13f), metal(gold()));
    Props::text(b, "BUMPER CARS", B * translate(0, ROOF + 1.22f, -rz - 0.11f) * rotateY(PI), 0.100f, 0.08f, emissive(rgb(255, 224, 110), 1.8f));
}

void BumperCars::buildCars() {
    // ---- body: a smooth shell, the cockpit is cut out of it ----
    auto shell = [](const vec3& p) {
        float d = roundBox(p, vec3(0, 0.34f, 0.0f), vec3(0.50f, 0.175f, 0.86f), 0.17f);
        d = smoothUnion(d, ellipsoid(p, vec3(0, 0.45f, -0.50f), vec3(0.45f, 0.185f, 0.40f)), 0.12f);      // bonnet
        d = smoothUnion(d, roundBox(p, vec3(0, 0.66f, 0.55f), vec3(0.37f, 0.31f, 0.115f), 0.11f), 0.16f); // back
        vec3 q(std::fabs(p.x), p.y, p.z);
        d = smoothUnion(d, limb(q, vec3(0.42f, 0.52f, -0.20f), vec3(0.40f, 0.62f, 0.50f), 0.060f, 0.075f), 0.10f);
        d = smoothUnion(d, limb(q, vec3(0.31f, 0.50f, 0.74f), vec3(0.36f, 0.66f, 0.92f), 0.060f, 0.020f), 0.08f);   // fins
        d = smoothCut(d, roundBox(p, vec3(0, 0.62f, 0.12f), vec3(0.335f, 0.40f, 0.315f), 0.10f), 0.05f);
        return smoothCut(d, roundBox(p, vec3(0, 0.36f, -0.24f), vec3(0.28f, 0.12f, 0.22f), 0.08f), 0.03f);          // room for the legs
    };
    auto ring = [](const vec3& p) {                         // rubber tube around the car
        float x = maxf(std::fabs(p.x) - (0.575f - 0.42f), 0.0f), z = maxf(std::fabs(p.z) - (0.93f - 0.42f), 0.0f);
        float r = std::sqrt(x * x + z * z) - 0.42f;
        return std::sqrt(r * r + (p.y - 0.235f) * (p.y - 0.235f)) - 0.085f;
    };
    auto cushion = [](const vec3& p) {
        float d = roundBox(p, vec3(0, 0.315f, 0.20f), vec3(0.315f, 0.060f, 0.24f), 0.05f);
        return smoothUnion(d, roundBox(p, vec3(0, 0.60f, 0.425f), vec3(0.300f, 0.28f, 0.050f), 0.045f), 0.05f);
    };
    MeshBuilder built[COLORS];
    parallelFor(COLORS, [&](int i) {
        MeshBuilder& b = built[i];
        Material paint(CAR_COLORS[i], 0.36f, 0.78f, 0.85f, 90.0f);        // metal-flake lacquer
        const Material chrome = metal(rgb(222, 224, 230)), rubber(rgb(24, 24, 26), 0.35f, 0.75f, 0.22f, 14.0f);
        RideShapes::solid(b, Axis(-0.58f).to(0.58f, 0.026f), Axis(0.10f).to(1.04f, 0.026f), Axis(-0.96f).to(1.00f, 0.028f), shell, paint);
        RideShapes::solid(b, Axis(-0.72f).to(0.72f, 0.030f), Axis(0.10f).to(0.36f, 0.026f), Axis(-1.07f).to(1.07f, 0.030f), ring, rubber);
        RideShapes::solid(b, Axis(-0.36f).to(0.36f, 0.030f), Axis(0.22f).to(0.92f, 0.028f), Axis(-0.10f).to(0.52f, 0.028f), cushion, Material(rgb(40, 38, 44), 0.36f, 0.78f, 0.30f, 22.0f));
        b.addBox(translate(0, 0.13f, 0) * scale(0.80f, 0.06f, 1.40f), rubber);
        for (int side = -1; side <= 1; side += 2) {
            const float x = (float)side;
            b.addSphere(translate(x * 0.255f, 0.475f, -0.835f) * scale(0.155f, 0.155f, 0.10f), chrome, 16, 10);              // headlights
            b.addSphere(translate(x * 0.255f, 0.475f, -0.862f) * scale(0.118f, 0.118f, 0.075f), emissive(rgb(255, 244, 210), 1.5f), 14, 8);
            b.addSphere(translate(x * 0.345f, 0.640f, 0.905f) * scale(0.065f, 0.075f, 0.060f), emissive(rgb(255, 50, 40), 1.6f), 10, 6);
            b.addTube(vec3(x * 0.515f, 0.415f, -0.52f), vec3(x * 0.515f, 0.415f, 0.55f), 0.014f, chrome, 8, true);
        }
        // number on the bonnet, to be read from the front
        const char number[2] = {(char)('1' + i), 0};
        const mat4 plate = translate(0, 0.628f, -0.52f) * rotateY(PI) * rotateX(-PI * 0.5f + 0.06f);
        b.addSphere(plate * scale(0.30f, 0.30f, 0.030f), painted(rgb(250, 248, 240)), 24, 8);
        Props::text(b, number, plate * translate(0, 0, 0.014f), 0.026f, 0.010f, painted(rgb(20, 20, 24)));
        // rod with a spring contact that slides along the wire mesh
        b.addTube(vec3(0, 0.55f, 0.76f), vec3(0, ROOF - FLOOR - 0.20f, 0.88f), 0.020f, chrome, 8, true);
        b.addTube(vec3(0, ROOF - FLOOR - 0.22f, 0.88f), vec3(0, ROOF - FLOOR - 0.07f, 0.98f), 0.016f, metal(rgb(196, 118, 70)), 8, true);
        b.addTube(vec3(0, 0.50f, 0.74f), vec3(0, 0.80f, 0.77f), 0.034f, rubber, 10, true);
        b.addTube(vec3(0, 0.42f, -0.44f), WHEEL - vec3(0, 0.010f, 0.010f), 0.022f, chrome, 8, false);                               // steering column
    });
    for (int i = 0; i < COLORS; ++i) m_carMeshes[i].upload(built[i]);
    // steering wheel: turns around Y
    MeshBuilder w;
    w.addTorus(mat4(), plastic(rgb(28, 28, 32)), WHEEL_R, RIM, 56, 14);
    for (int i = 0; i < 3; ++i) {
        const float a = TWO_PI * i / 3.0f + PI * 0.5f;
        w.addTube(vec3(0, -0.015f, 0), vec3(std::cos(a) * 0.148f, 0, std::sin(a) * 0.148f), 0.012f, metal(rgb(222, 224, 230)), 6, false);
    }
    w.addSphere(scale(0.085f, 0.045f, 0.085f), metal(gold()), 12, 6);
    m_wheel.upload(w);
}

void BumperCars::playerEnters(int seat) {
    m_player = seat;
    m_hits = 0;
    m_forward = m_side = 0.0f;
}

float BumperCars::speedValue() const {
    if (m_player >= 0) return length(m_cars[m_player].v) * 3.6f;
    float fastest = 0.0f;
    for (int i = 0; i < CARS; ++i) fastest = maxf(fastest, length(m_cars[i].v));
    return fastest * 3.6f;
}

// How a visitor drives: aims at another car or at a free place for a few seconds
void BumperCars::think(Car& c, int i, float dt) {
    c.patience -= dt;
    if (c.patience <= 0.0f || distance(c.p, c.goal) < 0.9f) {
        c.patience = m_rng.range(2.5f, 6.0f);
        c.victim = m_rng.next01() < 0.6f ? (int)(m_rng.nextUInt() >> 8) % CARS : -1;
        if (c.victim == i) c.victim = -1;
        c.goal = vec3(m_rng.range(-HALF_X + 1.2f, HALF_X - 1.2f), 0.0f, m_rng.range(-HALF_Z + 1.2f, HALF_Z - 1.2f));
    }
    if (c.victim >= 0) c.goal = m_cars[c.victim].p;
    const vec3 d = c.goal - c.p;
    const float turn = wrapAngle(std::atan2(-d.x, -d.z) - c.yaw);
    if (c.reverse > 0.0f) {
        c.reverse -= dt;
        c.gas = -0.8f;
        c.wheel = expApproach(c.wheel, turn > 0.0f ? 1.0f : -1.0f, 5.0f, dt);
        return;
    }
    c.gas = std::fabs(turn) > 1.9f ? 0.45f : 0.95f;
    c.wheel = expApproach(c.wheel, clampf(1.6f * turn, -1.0f, 1.0f), 5.0f, dt);
    c.stuck = length(c.v) < 0.35f ? c.stuck + dt : 0.0f;
    if (c.stuck > 0.9f) { c.stuck = 0.0f; c.reverse = m_rng.range(0.7f, 1.4f); c.patience = 0.0f; }
}

// b = nullptr: the rubber wall
void BumperCars::strike(Car& a, Car* b, const vec3& at, float speed) {
    if (speed < 0.45f || a.hitPause > 0.0f) return;
    a.hitPause = 0.35f;
    const Car* player = m_player >= 0 ? &m_cars[m_player] : nullptr;
    const bool mine = player && (&a == player || b == player);
    if (mine && b) ++m_hits;
    if (speed < (mine ? 0.8f : 1.8f)) return;                 // too soft to be heard
    const float strength = clampf(speed / 4.5f, 0.0f, 1.0f);
    ++m_bumps;
    m_bumpStrength = strength;
    m_bumpPosition = m_base + at + vec3(0, FLOOR, 0);
}

// n points from b (or the wall) to a
void BumperCars::collide(Car& a, Car* b, const vec3& contact, const vec3& n, float depth) {
    const vec3 ra = contact - a.p, rb = b ? contact - b->p : vec3(0.0f);
    auto velocity = [](const Car& c, const vec3& r) { return c.v + vec3(c.w * r.z, 0.0f, -c.w * r.x); };       // v + w x r
    const vec3 rel = velocity(a, ra) - (b ? velocity(*b, rb) : vec3(0.0f));
    a.p += n * (b ? 0.5f * depth : depth);
    if (b) b->p = b->p - n * (0.5f * depth);
    const float vn = dot(rel, n);
    if (vn >= 0.0f) return;
    const float la = crossY(ra, n), lb = b ? crossY(rb, n) : 0.0f;
    const float j = -(1.0f + BOUNCE) * vn / (1.0f / MASS + la * la / INERTIA + (b ? 1.0f / MASS + lb * lb / INERTIA : 0.0f));
    a.v += n * (j / MASS);
    a.w += la * j / INERTIA;
    a.headV = a.headV - n * (0.55f * j);
    if (b) {
        b->v = b->v - n * (j / MASS);
        b->w -= lb * j / INERTIA;
        b->headV += n * (0.55f * j);
    }
    strike(a, b, contact, -vn);
    if (b) b->hitPause = maxf(b->hitPause, a.hitPause);
}

void BumperCars::step(float dt, float power) {
    for (int i = 0; i < CARS; ++i) {
        Car& c = m_cars[i];
        c.hitPause = maxf(c.hitPause - dt, 0.0f);
        const vec3 f = heading(c.yaw);
        float along = dot(c.v, f);
        vec3 side = c.v - f * along;
        const float wanted = c.gas * power * cfg.bumperSpeed * (c.gas < 0.0f ? 0.65f : 1.0f);
        along += clampf((wanted - along) * 2.6f, -3.2f, 3.2f) * dt;
        side = side * std::exp(-3.6f * dt);
        c.v = f * along + side;
        // the driven wheel sits at the front and can pull the car around on the spot
        const float grip = 0.35f + 0.65f * clampf(std::fabs(along) / 1.2f, 0.0f, 1.0f);
        const float wantedSpin = c.wheel * 1.9f * grip * minf(std::fabs(c.gas) * 1.5f, 1.0f) * power * (c.gas < 0.0f ? -1.0f : 1.0f);
        c.w += (wantedSpin - c.w) * (1.0f - std::exp(-5.0f * dt));
        c.p += c.v * dt;
        c.yaw = wrapAngle(c.yaw + c.w * dt);
        // head: a mass on a damped spring
        c.headV += (c.head * -130.0f - c.headV * 13.0f) * dt;
        c.head += c.headV * dt;
        const float far = length(c.head);
        if (far > 0.11f) c.head = c.head * (0.11f / far);
    }
    for (int i = 0; i < CARS; ++i) {
        Car& a = m_cars[i];
        // rubber walls
        for (int e = -1; e <= 1; e += 2) {
            const vec3 q = a.p + heading(a.yaw) * (e * REACH);
            if (q.x + ROUND > HALF_X)  collide(a, nullptr, vec3(HALF_X, 0, q.z), vec3(-1, 0, 0), q.x + ROUND - HALF_X);
            if (q.x - ROUND < -HALF_X) collide(a, nullptr, vec3(-HALF_X, 0, q.z), vec3(1, 0, 0), -HALF_X - q.x + ROUND);
            if (q.z + ROUND > HALF_Z)  collide(a, nullptr, vec3(q.x, 0, HALF_Z), vec3(0, 0, -1), q.z + ROUND - HALF_Z);
            if (q.z - ROUND < -HALF_Z) collide(a, nullptr, vec3(q.x, 0, -HALF_Z), vec3(0, 0, 1), -HALF_Z - q.z + ROUND);
        }
        for (int k = i + 1; k < CARS; ++k) {
            Car& b = m_cars[k];
            if (distance(a.p, b.p) > 2.0f * (REACH + ROUND)) continue;
            for (int e = -1; e <= 1; e += 2)
                for (int g = -1; g <= 1; g += 2) {
                    const vec3 pa = a.p + heading(a.yaw) * (e * REACH), pb = b.p + heading(b.yaw) * (g * REACH);
                    const vec3 d = pa - pb;
                    const float dist = length(d);
                    if (dist >= 2.0f * ROUND || dist < 1e-4f) continue;
                    collide(a, &b, (pa + pb) * 0.5f, d / dist, 2.0f * ROUND - dist);
                }
        }
    }
}

void BumperCars::update(float dt) {
    controller.setDurations(1.5f, 2.5f, cfg.bumperRunTime);
    controller.update(dt);
    const float power = controller.power();
    for (int i = 0; i < CARS; ++i) {
        Car& c = m_cars[i];
        if (i == m_player) {
            c.gas = m_forward != 0.0f ? m_forward : (m_side != 0.0f ? 0.25f : 0.0f);
            c.wheel = expApproach(c.wheel, -m_side, 9.0f, dt);              // A = to the left = positive rotation
        } else if (c.driver && power > 0.0f) {
            think(c, i, dt);
        } else {
            c.gas = c.wheel = 0.0f;
        }
    }
    const int steps = maxi(1, (int)std::ceil(dt * 150.0f));
    for (int i = 0; i < steps; ++i) step(dt / steps, power);
}

mat4 BumperCars::carMatrix(int i) const {
    return translate(m_base + m_cars[i].p + vec3(0, FLOOR, 0)) * rotateY(m_cars[i].yaw);
}

mat4 BumperCars::seatMatrix(int seat) const {
    const Car& c = m_cars[seat % CARS];
    return translate(seat == m_player ? c.head : vec3(0.0f)) * carMatrix(seat % CARS) * translate(0.0f, EYE, 0.27f);
}

RiderFit BumperCars::riderFit(int) const {
    const vec3 eye(0.0f, EYE, 0.27f);
    RiderFit f(RiderPose::Steering, RIM, WHEEL + vec3(WHEEL_R, 0.0f, 0.0f) - eye, vec3(-1, 0, 0));
    f.wheel = true;
    f.center = WHEEL - eye;
    f.tilt = WHEEL_TILT;
    return f;
}

float BumperCars::wheelTurn(int seat) const { return 1.6f * m_cars[seat].wheel; }

void BumperCars::draw(Renderer& r) const {
    for (int i = 0; i < CARS; ++i) {
        const mat4 M = carMatrix(i);
        const vec3 p = M.translation();
        if (!r.isVisible(p - vec3(1.2f, 0.2f, 1.2f), p + vec3(1.2f, 4.0f, 1.2f))) continue;
        r.draw(m_carMeshes[i % COLORS], M);
        if (!r.isShadowPass()) r.draw(m_wheel, M * translate(WHEEL) * rotateX(WHEEL_TILT) * rotateY(wheelTurn(i)));
    }
}

void BumperCars::collectLights(std::vector<PointLight>& out, float night) const {
    const float on = maxf(night, 0.55f);                      // it is shady below the roof, the lamps burn all day
    out.push_back(PointLight(m_base + vec3(-4.6f, 3.3f, 0), vec3(1.0f, 0.80f, 0.84f), 8.5f * on, 14.0f));
    out.push_back(PointLight(m_base + vec3(4.6f, 3.3f, 0), vec3(0.80f, 0.90f, 1.0f), 8.5f * on, 14.0f));
    if (night > 0.01f) out.push_back(PointLight(m_base + vec3(0, 3.4f, -HALF_Z - 2.6f), vec3(1.0f, 0.86f, 0.6f), 4.5f * night, 10.0f));
}
