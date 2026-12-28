#include "rides/PirateShip.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;

namespace {
const float HULL_HALF_LENGTH = 6.0f;
const float HULL_HALF_WIDTH = 1.9f;
const float POOL_TOP = 0.22f;         // height of the painted pool under the ship
const float SWING_CLEARANCE = 0.3f;  // gap between the pool and the lowest point of the swing
const float PLATFORM_DROP = 0.7f;    // boarding platform lies this far below the deck
const float STEP_DEPTH = 0.5f;
const float BAR_Y = 0.815f, BAR_AHEAD = 0.31f, BAR_RADIUS = 0.022f;   // lap bar above the deck, in front of the bench
const float ARM_Z = 2.25f;           // arms run just outside the hull

// Hull shape functions of u = x / halfLength in [-1, 1]
float hullHalfWidth(float u) { return HULL_HALF_WIDTH * std::pow(maxf(0.0f, 1.0f - std::pow(std::fabs(u), 3.0f)), 0.55f); }
float deckHeight(float u)    { return 0.9f * u * u; }                 // raised bow and stern
// The keel curves up toward bow and stern so that it roughly follows the swing arc
// (otherwise the ends are much farther from the pivot than the middle of the ship).
float keelHeight(float u)    { return -1.3f + 1.7f * u * u; }
}

PirateShip::PirateShip(const vec3& base, StaticBatch& batch, CollisionWorld& collision)
    : Ride("PIRATE SHIP", (int)cfg.pricePirate) {
    m_base = base;
    m_armLength = clampf(cfg.pirateArmLength, 5.0f, 12.0f);
    // The ship is built first: its farthest point from the axle decides how high the axle must be.
    buildShip();
    m_pivot = base + vec3(0.0f, m_sweepRadius + POOL_TOP + SWING_CLEARANCE, 0.0f);
    center = base;
    float stairsEnd = buildStatic(batch, collision);
    boardingPoint = vec3(base.x, 0.0f, stairsEnd - 0.2f);
    exitPoint = vec3(base.x + 2.0f, 0.0f, stairsEnd - 1.2f);
}

// Returns the z coordinate where the boarding stairs reach the ground.
float PirateShip::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    Material frame = painted(rgb(70, 45, 30));
    Material steelMat = metal(rgb(150, 150, 155));
    Material slab = concrete(concreteGray());

    b.addBlock(m_base + vec3(0, 0.1f, 0), vec3(20.0f, 0.2f, 11.0f), slab);
    // a shallow pit under the ship, painted like the sea
    b.addBlock(m_base + vec3(0, 0.21f, 0), vec3(15.0f, 2.0f * (POOL_TOP - 0.21f), 4.6f), Materials::water(rgb(30, 90, 140)));

    float legSpread = m_armLength * 0.85f;
    for (int side = -1; side <= 1; side += 2) {
        float z = side * 3.5f;
        vec3 top = vec3(m_pivot.x, m_pivot.y, m_base.z + z);
        vec3 left = m_base + vec3(-legSpread, 0.2f, z);
        vec3 right = m_base + vec3(legSpread, 0.2f, z);
        b.addTube(left, top, 0.3f, frame, 12, true);
        b.addTube(right, top, 0.3f, frame, 12, true);
        b.addTube(mix(left, top, 0.35f), mix(right, top, 0.35f), 0.15f, frame, 8, false);
        b.addBlock(left + vec3(0, 0.2f, 0), vec3(1.2f, 0.4f, 1.2f), slab);
        b.addBlock(right + vec3(0, 0.2f, 0), vec3(1.2f, 0.4f, 1.2f), slab);
        b.addCylinder(translate(top) * rotateX(PI * 0.5f) * scale(1.0f, 0.6f, 1.0f), steelMat, 14, true);
        col.addCircle(vec3(left.x, 0, left.z), 0.7f);
        col.addCircle(vec3(right.x, 0, right.z), 0.7f);
    }
    b.addTube(m_pivot + vec3(0, 0, -3.8f), m_pivot + vec3(0, 0, 3.8f), 0.28f, steelMat, 14, true);

    // boarding platform alongside the ship (on the -Z side, facing the main path)
    vec3 pc = m_base + vec3(0.0f, 0.0f, -4.8f);
    const float deckAtRest = m_pivot.y - m_armLength;
    const float ph = maxf(0.6f, deckAtRest - PLATFORM_DROP);      // platform height
    b.addBlock(pc + vec3(0, ph * 0.5f, 0), vec3(8.0f, ph, 2.2f), concrete(rgb(150, 140, 130)));
    b.addBlock(pc + vec3(0, ph + 0.01f, 0), vec3(8.06f, 0.03f, 2.26f), planks(rgb(140, 95, 60)));
    col.addPlatform(pc.x - 4.0f, pc.z - 1.1f, pc.x + 4.0f, pc.z + 1.1f, ph);
    const int risers = (int)std::ceil(ph / 0.36f);                // every step is at most 0.36 m high
    float stairsEnd = pc.z - 1.1f;
    for (int k = 1; k < risers; ++k) {
        float h = ph * (1.0f - (float)k / (float)risers);
        b.addBlock(vec3(pc.x, h * 0.5f, stairsEnd - STEP_DEPTH * 0.5f), vec3(3.0f, h, STEP_DEPTH), concrete(rgb(160, 150, 140)));
        col.addPlatform(pc.x - 1.5f, stairsEnd - STEP_DEPTH, pc.x + 1.5f, stairsEnd, h);
        stairsEnd -= STEP_DEPTH;
    }
    // the player cannot walk into the space where the ship swings
    col.addBox(m_base.x - 7.5f, m_base.z - 3.6f, m_base.x + 7.5f, m_base.z + 2.3f);
    // safety fence between platform and ship
    b.addTube(pc + vec3(-4.0f, ph + 1.0f, 1.05f), pc + vec3(4.0f, ph + 1.0f, 1.05f), 0.04f, metal(steel()), 6, true);
    for (int i = 0; i <= 5; ++i)
        b.addTube(pc + vec3(-4.0f + i * 1.6f, ph, 1.05f), pc + vec3(-4.0f + i * 1.6f, ph + 1.0f, 1.05f), 0.035f, metal(steel()), 6, false);
    col.addBox(pc.x - 4.0f, pc.z + 0.9f, pc.x + 4.0f, pc.z + 1.2f, ph + 2.0f);
    return stairsEnd;
}

void PirateShip::buildShip() {
    MeshBuilder b;
    Material hullWood = planks(rgb(105, 62, 35));
    Material stripe = painted(rgb(170, 25, 30));
    Material deckWood = planks(rgb(175, 130, 85));
    Material goldTrim = metal(Materials::gold());
    Material armMat = metal(rgb(60, 60, 64));
    const float L = m_armLength;

    // ---- hull: lofted cross-sections (procedural surface) ----
    const int sections = 32, around = 16;
    std::vector<vec3> grid((sections + 1) * (around + 1));
    for (int i = 0; i <= sections; ++i) {
        float u = -1.0f + 2.0f * (float)i / (float)sections;
        float x = u * HULL_HALF_LENGTH;
        float w = hullHalfWidth(u), yd = deckHeight(u), yk = keelHeight(u);
        for (int j = 0; j <= around; ++j) {
            float psi = PI * (float)j / (float)around;      // 0 = left deck edge, PI = right deck edge
            float z = -w * std::cos(psi);
            float y = yd + (yk - yd) * std::sin(psi);
            grid[i * (around + 1) + j] = vec3(x, y - L, z);
        }
    }
    unsigned int base = (unsigned int)b.vertices.size();
    for (int i = 0; i <= sections; ++i) {
        float girth = 0.0f;      // distance along the cross-section: the hull boards are stacked along it
        for (int j = 0; j <= around; ++j) {
            const vec3& p = grid[i * (around + 1) + j];
            vec3 dx = grid[mini(i + 1, sections) * (around + 1) + j] - grid[maxi(i - 1, 0) * (around + 1) + j];
            vec3 dv = grid[i * (around + 1) + mini(j + 1, around)] - grid[i * (around + 1) + maxi(j - 1, 0)];
            vec3 n = normalize(cross(dx, dv));
            vec3 centerLine(p.x, -L - 0.3f, 0.0f);
            if (dot(n, p - centerLine) < 0.0f) n = -n;         // make the normal point outward
            bool isStripe = (j <= 2 || j >= around - 2);
            if (j > 0) girth += distance(p, grid[i * (around + 1) + j - 1]);
            b.addVertex(p, n, isStripe ? stripe : hullWood, vec3(p.x, girth, 0.0f));
        }
    }
    for (int i = 0; i < sections; ++i)
        for (int j = 0; j < around; ++j) {
            unsigned int a = base + i * (around + 1) + j, c = a + (around + 1);
            b.addTriangle(a, c, a + 1);
            b.addTriangle(a + 1, c, c + 1);
        }

    // ---- deck surface + benches (tiered because the deck curves up) ----
    for (int i = 0; i < sections; ++i) {
        float u0 = -1.0f + 2.0f * (float)i / sections, u1 = -1.0f + 2.0f * (float)(i + 1) / sections;
        float w = minf(hullHalfWidth(u0), hullHalfWidth(u1));
        if (w < 0.05f) continue;
        vec3 a(u0 * HULL_HALF_LENGTH, deckHeight(u0) - L, 0), c(u1 * HULL_HALF_LENGTH, deckHeight(u1) - L, 0);
        b.addBeam(a, c, 2.0f * w, 0.06f, deckWood, vec3(0, 1, 0));
    }
    Material benchMat = wood(rgb(120, 70, 40));
    const float benchX[6] = {-4.5f, -3.0f, -1.5f, 1.5f, 3.0f, 4.5f};
    for (int k = 0; k < 6; ++k) {
        float x = benchX[k], u = x / HULL_HALF_LENGTH;
        float y = deckHeight(u) - L;
        float w = hullHalfWidth(u) * 2.0f - 0.4f;
        float facing = x > 0 ? 1.0f : -1.0f;   // backrest on the outer side, riders face the centre
        b.addBox(translate(x, y + 0.45f, 0) * scale(0.45f, 0.08f, w), benchMat);
        b.addBox(translate(x + facing * 0.25f, y + 0.8f, 0) * scale(0.08f, 0.7f, w), benchMat);
        b.addBox(translate(x, y + 0.22f, 0) * scale(0.35f, 0.44f, w - 0.2f), hullWood);
        // lap bar for the whole bench, its arms hinged at both ends of the backrest
        const float end = w * 0.5f - 0.03f, near = x + facing * 0.22f, far = x - facing * BAR_AHEAD;
        const std::vector<vec3> bar = {vec3(near, y + 0.62f, -end), vec3(x + facing * 0.05f, y + 0.86f, -end), vec3(far, y + BAR_Y, -end),
                                       vec3(far, y + BAR_Y, end), vec3(x + facing * 0.05f, y + 0.86f, end), vec3(near, y + 0.62f, end)};
        RideShapes::pipe(b, mat4(), bar, BAR_RADIUS, 0.080f, goldTrim);
        for (int side = -1; side <= 1; side += 2) b.addSphere(translate(near, y + 0.62f, side * end) * scale(0.085f), hullWood, 12, 8);
    }

    // ---- gold rails along the deck edges ----
    for (int i = 0; i < sections; ++i) {
        float u0 = -1.0f + 2.0f * (float)i / sections, u1 = -1.0f + 2.0f * (float)(i + 1) / sections;
        for (int side = -1; side <= 1; side += 2) {
            vec3 a(u0 * HULL_HALF_LENGTH, deckHeight(u0) - L + 0.35f, side * hullHalfWidth(u0));
            vec3 c(u1 * HULL_HALF_LENGTH, deckHeight(u1) - L + 0.35f, side * hullHalfWidth(u1));
            b.addTube(a, c, 0.05f, goldTrim, 6, false);
        }
    }

    // ---- shields along the sides ----
    const vec3 shieldColors[3] = {rgb(200, 40, 40), rgb(230, 190, 50), rgb(40, 90, 170)};
    for (int k = -3; k <= 3; ++k) {
        float x = k * 1.3f, u = x / HULL_HALF_LENGTH;
        float zEdge = hullHalfWidth(u) + 0.02f;
        float y = deckHeight(u) - L - 0.35f;
        for (int side = -1; side <= 1; side += 2) {
            mat4 M = translate(x, y, side * zEdge) * rotateX(side * PI * 0.5f);
            b.addDisc(M * scale(0.6f, 1.0f, 0.6f), metal(shieldColors[(k + 3) % 3]), 14);
            b.addSphere(M * translate(0, 0.02f, 0) * scale(0.15f), goldTrim, 8, 6);
        }
    }

    // ---- mast, sail, crow's nest, flag, bowsprit ----
    vec3 mastBase(0.0f, -L, 0.0f);
    b.addTube(mastBase, mastBase + vec3(0, 5.6f, 0), 0.12f, wood(rgb(90, 60, 35)), 10, true);
    b.addTube(mastBase + vec3(0, 4.7f, -1.7f), mastBase + vec3(0, 4.7f, 1.7f), 0.06f, wood(rgb(90, 60, 35)), 6, true);
    b.addBox(translate(0.12f, -L + 3.3f, 0) * scale(0.04f, 2.6f, 3.2f), fabric(rgb(235, 225, 200)));
    b.addBox(translate(0.15f, -L + 3.3f, 0) * scale(0.02f, 0.5f, 3.2f), fabric(rgb(170, 25, 30)));
    b.addCylinder(translate(0, -L + 5.2f, 0) * scale(0.9f, 0.4f, 0.9f), wood(rgb(110, 70, 40)), 12, true);
    b.addTube(mastBase + vec3(0, 5.5f, 0), mastBase + vec3(0, 6.6f, 0), 0.03f, wood(rgb(90, 60, 35)), 6, true);
    mat4 flagPole = translate(0, -L + 6.2f, 0) * rotateY(-PI * 0.5f);      // the cloth extends along +Z
    Props::flag(b, flagPole, 0.0f, 1.0f, -0.30f, 0.30f, fabric(rgb(20, 20, 22)));
    Material bone = fabric(rgb(240, 240, 240));                            // skull and crossed bones
    Props::flag(b, flagPole, 0.38f, 0.62f, -0.02f, 0.18f, bone, 0.012f);
    Props::flag(b, flagPole, 0.44f, 0.56f, -0.08f, -0.02f, bone, 0.012f);
    Props::flag(b, flagPole, 0.28f, 0.72f, -0.19f, -0.13f, bone, 0.012f);
    float bowY = deckHeight(1.0f) - L;
    b.addTube(vec3(HULL_HALF_LENGTH - 0.3f, bowY - 0.1f, 0), vec3(HULL_HALF_LENGTH + 1.4f, bowY + 1.2f, 0), 0.08f, wood(rgb(90, 60, 35)), 8, true);
    b.addSphere(translate(HULL_HALF_LENGTH + 0.1f, bowY + 0.05f, 0) * scale(0.6f, 0.8f, 0.6f), goldTrim, 12, 8);

    // ---- swing arms from the pivot (origin) down to the hull ----
    for (int side = -1; side <= 1; side += 2) {
        float z = side * ARM_Z;
        vec3 hub(0, 0, z);
        b.addTube(hub, vec3(-3.6f, deckHeight(-0.6f) - L + 0.3f, z), 0.14f, armMat, 10, true);
        b.addTube(hub, vec3(3.6f, deckHeight(0.6f) - L + 0.3f, z), 0.14f, armMat, 10, true);
        b.addTube(hub, vec3(0.0f, -L + 0.3f, z), 0.12f, armMat, 10, true);
        b.addTube(vec3(-3.6f, deckHeight(-0.6f) - L + 0.3f, z), vec3(-3.6f, deckHeight(-0.6f) - L + 0.3f, z * 0.82f), 0.1f, armMat, 8, true);
        b.addTube(vec3(3.6f, deckHeight(0.6f) - L + 0.3f, z), vec3(3.6f, deckHeight(0.6f) - L + 0.3f, z * 0.82f), 0.1f, armMat, 8, true);
        b.addTube(vec3(0.0f, -L + 0.3f, z), vec3(0.0f, -L + 0.3f, z * 0.82f), 0.1f, armMat, 8, true);
        b.addCylinder(translate(hub) * rotateX(PI * 0.5f) * scale(0.7f, 0.4f, 0.7f), armMat, 14, true);
    }
    // lanterns at bow and stern (glow at night)
    b.addSphere(translate(-HULL_HALF_LENGTH + 0.6f, deckHeight(-0.9f) - L + 1.1f, 0) * scale(0.3f), emissive(rgb(255, 180, 80), 2.5f), 8, 6);
    b.addSphere(translate(HULL_HALF_LENGTH - 0.6f, deckHeight(0.9f) - L + 1.1f, 0) * scale(0.3f), emissive(rgb(255, 180, 80), 2.5f), 8, 6);
    // Distance of the farthest vertex from the pivot axis (Z through the origin): the circle
    // with this radius contains the ship at every swing angle.
    m_sweepRadius = 0.0f;
    for (size_t i = 0; i < b.vertices.size(); ++i) {
        const vec3& p = b.vertices[i].position;
        m_sweepRadius = maxf(m_sweepRadius, std::sqrt(p.x * p.x + p.y * p.y));
    }
    m_shipMesh.upload(b);
}

void PirateShip::update(float dt) {
    m_time += dt;
    controller.setDurations(cfg.pirateStartTime, cfg.pirateStopTime, cfg.rideRunTime);
    controller.update(dt);

    float omega0 = std::sqrt(cfg.gravity / m_armLength);     // natural pendulum frequency
    m_amplitude = radians(cfg.pirateMaxAmplitude) * controller.power();   // A(t)
    if (controller.state() == RideState::Stopped) {
        m_phase = 0.0f;                                       // restart from rest
    } else {
        m_phase += omega0 * dt;                               // phi(t)
    }
    float before = m_theta;
    m_theta = m_amplitude * std::sin(m_phase);                // theta(t) = A(t) sin(phi)
    if (dt > 0.0f) m_angularSpeed = (m_theta - before) / dt;
}

mat4 PirateShip::shipMatrix() const {
    return translate(m_pivot) * rotateZ(m_theta);             // rotate about the pivot axle
}

mat4 PirateShip::seatMatrix(int seat) const {
    const float benchX[6] = {4.5f, -4.5f, 3.0f, -3.0f, 1.5f, -1.5f};
    float x = benchX[seat % 6];
    float u = x / HULL_HALF_LENGTH;
    float y = deckHeight(u) - m_armLength + 1.25f;
    float yaw = x > 0 ? PI * 0.5f : -PI * 0.5f;              // face the centre of the ship
    return shipMatrix() * translate(x, y, 0.6f) * rotateY(yaw);
}

RiderFit PirateShip::riderFit(int) const { return RiderFit(RiderPose::Relaxed, BAR_RADIUS, vec3(0.13f, BAR_Y - 1.25f, -BAR_AHEAD), vec3(0, -1, 0)); }

std::vector<mat4> PirateShip::companionSeats(int seat) const {
    // seatMatrix() is at the +Z end of the bench; bow riders have -Z on their right, stern riders on their left
    float toward = seat % 2 == 0 ? 1.0f : -1.0f;
    std::vector<mat4> places;
    places.push_back(translate(toward * 0.6f, 0.0f, 0.0f));
    places.push_back(translate(toward * 1.2f, 0.0f, 0.0f));
    return places;
}

void PirateShip::draw(Renderer& r) const {
    r.draw(m_shipMesh, shipMatrix());
}

void PirateShip::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    vec3 lantern = transformPoint(shipMatrix(), vec3(HULL_HALF_LENGTH - 0.6f, deckHeight(0.9f) - m_armLength + 1.3f, 0));
    out.push_back(PointLight(lantern, vec3(1.0f, 0.65f, 0.3f), 4.0f * night, 10.0f));
    out.push_back(PointLight(m_pivot + vec3(0, 1.0f, 0), vec3(0.6f, 0.7f, 1.0f), 4.0f * night, 18.0f));
}
