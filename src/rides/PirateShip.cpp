#include "rides/PirateShip.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;

namespace {
const float HULL_HALF_LENGTH = 6.0f;
const float HULL_HALF_WIDTH = 1.9f;
const float DECK_CLEARANCE = 1.7f;   // deck height above ground at rest
const float ARM_Z = 2.25f;           // arms run just outside the hull

// Hull shape functions of u = x / halfLength in [-1, 1]
float hullHalfWidth(float u) { return HULL_HALF_WIDTH * std::pow(maxf(0.0f, 1.0f - std::pow(std::fabs(u), 3.0f)), 0.55f); }
float deckHeight(float u)    { return 0.9f * u * u; }                 // raised bow and stern
float keelHeight(float u)    { return -1.3f + 0.7f * u * u; }
}

PirateShip::PirateShip(const vec3& base, StaticBatch& batch, CollisionWorld& collision)
    : Ride("PIRATE SHIP", (int)cfg.pricePirate) {
    m_base = base;
    m_armLength = clampf(cfg.pirateArmLength, 5.0f, 12.0f);
    m_pivot = base + vec3(0.0f, m_armLength + DECK_CLEARANCE, 0.0f);
    center = base;
    boardingPoint = base + vec3(0.0f, 0.0f, -7.2f);
    exitPoint = base + vec3(2.0f, 0.0f, -9.0f);
    buildStatic(batch, collision);
    buildShip();
}

void PirateShip::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    Material frame = painted(rgb(70, 45, 30));
    Material steelMat = metal(rgb(150, 150, 155));
    Material slab = concrete(concreteGray());

    b.addBlock(m_base + vec3(0, 0.1f, 0), vec3(20.0f, 0.2f, 11.0f), slab);
    // a shallow pit under the ship, painted like the sea
    b.addBlock(m_base + vec3(0, 0.21f, 0), vec3(15.0f, 0.02f, 4.6f), Materials::water(rgb(30, 90, 140)));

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
    b.addBlock(pc + vec3(0, 0.5f, 0), vec3(8.0f, 1.0f, 2.2f), concrete(rgb(150, 140, 130)));
    b.addBlock(pc + vec3(0, 1.01f, 0), vec3(8.0f, 0.03f, 2.2f), wood(rgb(140, 95, 60)));
    col.addPlatform(pc.x - 4.0f, pc.z - 1.1f, pc.x + 4.0f, pc.z + 1.1f, 1.0f);
    for (int k = 0; k < 2; ++k) {
        float h = 1.0f * (1.0f - (float)(k + 1) / 3.0f);
        float z1 = pc.z - 1.1f - k * 0.6f;
        b.addBlock(vec3(pc.x, h * 0.5f, z1 - 0.3f), vec3(3.0f, h, 0.6f), concrete(rgb(160, 150, 140)));
        col.addPlatform(pc.x - 1.5f, z1 - 0.6f, pc.x + 1.5f, z1, h);
    }
    // safety fence between platform and ship
    b.addTube(pc + vec3(-4.0f, 2.0f, 1.05f), pc + vec3(4.0f, 2.0f, 1.05f), 0.04f, metal(steel()), 6, true);
    for (int i = 0; i <= 5; ++i)
        b.addTube(pc + vec3(-4.0f + i * 1.6f, 1.0f, 1.05f), pc + vec3(-4.0f + i * 1.6f, 2.0f, 1.05f), 0.035f, metal(steel()), 6, false);
    col.addBox(pc.x - 4.0f, pc.z + 0.9f, pc.x + 4.0f, pc.z + 1.2f, 3.0f);
}

void PirateShip::buildShip() {
    MeshBuilder b;
    Material hullWood = wood(rgb(105, 62, 35));
    Material stripe = painted(rgb(170, 25, 30));
    Material deckWood = wood(rgb(175, 130, 85));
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
    for (int i = 0; i <= sections; ++i)
        for (int j = 0; j <= around; ++j) {
            const vec3& p = grid[i * (around + 1) + j];
            vec3 dx = grid[mini(i + 1, sections) * (around + 1) + j] - grid[maxi(i - 1, 0) * (around + 1) + j];
            vec3 dv = grid[i * (around + 1) + mini(j + 1, around)] - grid[i * (around + 1) + maxi(j - 1, 0)];
            vec3 n = normalize(cross(dx, dv));
            vec3 centerLine(p.x, -L - 0.3f, 0.0f);
            if (dot(n, p - centerLine) < 0.0f) n = -n;         // make the normal point outward
            bool isStripe = (j <= 2 || j >= around - 2);
            b.addVertex(p, n, isStripe ? stripe : hullWood);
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
        b.addTube(vec3(x - facing * 0.35f, y + 0.75f, -w * 0.5f), vec3(x - facing * 0.35f, y + 0.75f, w * 0.5f), 0.03f, goldTrim, 6, true);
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
    b.addBox(translate(0, -L + 6.2f, 0.45f) * scale(0.03f, 0.55f, 0.9f), fabric(rgb(20, 20, 22)));
    b.addSphere(translate(0.03f, -L + 6.25f, 0.45f) * scale(0.06f, 0.22f, 0.22f), fabric(rgb(240, 240, 240)), 8, 6);
    float bowY = deckHeight(1.0f) - L;
    b.addTube(vec3(HULL_HALF_LENGTH - 0.3f, bowY - 0.1f, 0), vec3(HULL_HALF_LENGTH + 1.6f, bowY + 0.6f, 0), 0.08f, wood(rgb(90, 60, 35)), 8, true);
    b.addSphere(translate(HULL_HALF_LENGTH + 0.2f, bowY - 0.3f, 0) * scale(0.6f, 0.8f, 0.6f), goldTrim, 12, 8);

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
    m_theta = m_amplitude * std::sin(m_phase);                // theta(t) = A(t) sin(phi)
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

void PirateShip::draw(Renderer& r) const {
    r.draw(m_shipMesh, shipMatrix());
}

void PirateShip::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    vec3 lantern = transformPoint(shipMatrix(), vec3(HULL_HALF_LENGTH - 0.6f, deckHeight(0.9f) - m_armLength + 1.3f, 0));
    out.push_back(PointLight(lantern, vec3(1.0f, 0.65f, 0.3f), 4.0f * night, 10.0f));
    out.push_back(PointLight(m_pivot + vec3(0, 1.0f, 0), vec3(0.6f, 0.7f, 1.0f), 4.0f * night, 18.0f));
}
