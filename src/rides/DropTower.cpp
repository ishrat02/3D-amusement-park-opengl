#include "rides/DropTower.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;
using namespace sculpting;

namespace {
const float SEAT_RING = 1.62f, STATION_Y = 0.62f;       // seats: distance from the axis, height of the seat surface
const float MAST = 0.72f;                               // half width of the lattice mast
const float FENCE = 5.0f;
const vec3 HARNESS_TOP(0.145f, 0.510f, -0.205f), HARNESS_LOW(0.115f, 0.235f, -0.225f);    // corners of the harness, seen from the seat
const float HARNESS_RADIUS = 0.024f;
const float BRAKE_K = 4.5f, BRAKE_MAX = 34.0f;   // 1/s, m/s^2 (acceleration of the magnets alone)
const float LIFT_SPEED = 3.4f, LAND_SPEED = 1.3f;
}

DropTower::DropTower(const vec3& base, StaticBatch& batch, CollisionWorld& collision) : Ride("SKY DROP", (int)cfg.priceTower) {
    m_base = base;
    m_top = clampf(cfg.towerHeight, 18.0f, 60.0f) - 4.5f;
    // energy of the fall = work of the brake:  g (top - b) = (a_max - g) (b - 4.5 m),  solved for b
    const float ratio = cfg.gravity / maxf(BRAKE_MAX - cfg.gravity, 1.0f);
    m_brakeHeight = minf(maxf(11.5f, (ratio * m_top + 4.5f) / (1.0f + ratio)), m_top - 1.0f);
    center = base;
    boardingPoint = base + vec3(FENCE + 0.4f, 0.0f, 0.0f);          // opening of the fence in the east
    exitPoint = base + vec3(FENCE + 1.3f, 0.0f, 0.8f);
    buildStatic(batch, collision);
    buildCarriage();
}

void DropTower::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    const mat4 B = translate(m_base);
    const Material white = painted(rgb(236, 238, 242)), violet = painted(rgb(92, 48, 150)), dark = metal(rgb(74, 78, 88));
    const float H = m_top + 4.5f;
    std::vector<vec2> slab = {vec2(FENCE + 0.3f, 0.0f), vec2(FENCE + 0.3f, 0.12f), vec2(3.0f, 0.13f), vec2(3.0f, 0.20f), vec2(0.0f, 0.20f)};
    RideShapes::lathe(b, B, slab, concrete(rgb(178, 176, 172)), 64);
    b.addTorus(B * translate(0, 0.20f, 0), painted(rgb(250, 200, 40)), 2.98f, 0.04f, 64, 6);
    RideShapes::roundFence(b, col, m_base, FENCE, 0.0f, rgb(92, 48, 150));
    col.addCircle(m_base, 2.6f, 60.0f);

    // lattice mast: four corner posts, a frame every two metres, crossed diagonals
    const vec3 corner[4] = {vec3(-MAST, 0, -MAST), vec3(MAST, 0, -MAST), vec3(MAST, 0, MAST), vec3(-MAST, 0, MAST)};
    const int FLOORS = (int)(H / 2.0f + 0.5f);
    const float floorH = H / FLOORS;
    for (int i = 0; i < 4; ++i) {
        const vec3 a = m_base + corner[i], c = m_base + corner[(i + 1) % 4];
        b.addTube(a, a + vec3(0, H, 0), 0.10f, white, 12, true);
        b.addBlock(a + vec3(0, 0.30f, 0), vec3(0.42f, 0.30f, 0.42f), dark);
        for (int k = 0; k < FLOORS; ++k) {
            const vec3 lo(0, k * floorH + 0.2f, 0), hi(0, (k + 1) * floorH - 0.02f, 0);
            const Material& m = k % 4 == 3 ? violet : white;
            b.addTube(a + hi, c + hi, 0.050f, m, 8, false);
            b.addTube(a + lo, c + hi, 0.032f, m, 6, false);
            b.addTube(c + lo, a + hi, 0.032f, m, 6, false);
        }
        // guide rail for the rollers of the carriage and, below, the copper fins of the brake
        const vec3 mid = (a + c) * 0.5f, out = normalize(mid - m_base);
        b.addTube(mid + out * 0.10f + vec3(0, 0.2f, 0), mid + out * 0.10f + vec3(0, H - 1.0f, 0), 0.055f, dark, 8, true);
        for (int k = 0; k < (int)(m_brakeHeight / 0.62f); ++k)
            b.addBeam(mid + out * 0.14f + vec3(0, 0.7f + k * 0.62f, 0), mid + out * 0.14f + vec3(0, 1.24f + k * 0.62f, 0), 0.02f, 0.16f, metal(rgb(196, 118, 70)), out);
        // strip of lights along the corner posts
        const vec3 edge = normalize(corner[i]) * 0.11f;
        for (float y = 3.0f; y < H; y += 0.45f)
            Props::led(b, a + edge + vec3(0, y, 0), 0.17f, Props::LED_TOWER, (y - 3.0f) / (H - 3.0f), 0.25f * i);
    }
    // head of the tower: machine house, wheels of the cable, crown
    b.addBlock(m_base + vec3(0, H + 0.12f, 0), vec3(2.3f, 0.24f, 2.3f), violet);
    b.addBlock(m_base + vec3(0, H + 0.95f, 0), vec3(1.7f, 1.45f, 1.7f), white);
    for (int side = -1; side <= 1; side += 2) {
        b.addCylinder(translate(m_base + vec3(side * 0.95f, H + 0.75f, 0)) * rotateZ(PI * 0.5f) * scale(1.15f, 0.12f, 1.15f), dark, 28, true);
        b.addTorus(translate(m_base + vec3(side * 0.95f, H + 0.75f, 0)) * rotateZ(PI * 0.5f), painted(rgb(250, 200, 40)), 0.56f, 0.05f, 28, 6);
        b.addTube(m_base + vec3(side * 0.95f, H + 0.2f, 0.56f), m_base + vec3(side * 0.95f, H + 0.2f, 0.56f) - vec3(0, 0.9f, 0), 0.02f, dark, 6, false);
        const mat4 front = B * translate(0, H + 0.95f, side * 0.86f) * rotateY(side > 0 ? 0.0f : PI);
        Props::text(b, "SKY", front * translate(0, 0.32f, 0), 0.070f, 0.06f, emissive(rgb(130, 220, 255), 1.8f));
        Props::text(b, "DROP", front * translate(0, -0.34f, 0), 0.064f, 0.06f, emissive(rgb(255, 214, 90), 1.8f));
    }
    std::vector<vec2> crown = {vec2(1.30f, H + 1.68f), vec2(1.30f, H + 1.80f), vec2(0.72f, H + 2.10f), vec2(0.24f, H + 2.95f), vec2(0.04f, H + 4.1f)};
    RideShapes::lathe(b, B, crown, violet, 28);
    b.addSphere(B * translate(0, H + 4.2f, 0) * scale(0.34f), emissive(rgb(255, 70, 60), 2.6f), 12, 8);          // warning light for aircraft
}

void DropTower::buildCarriage() {
    MeshBuilder b;                                          // origin: axis of the tower, height of the seats
    const Material violet = painted(rgb(92, 48, 150)), yellow = plastic(rgb(250, 200, 40)), dark = metal(rgb(74, 78, 88)), shell = plastic(rgb(34, 36, 46));
    // ring that carries the seats, a square frame with rollers inside
    std::vector<vec2> ring = {vec2(1.18f, -0.22f), vec2(1.42f, -0.16f), vec2(1.45f, 0.10f), vec2(1.40f, 1.02f), vec2(1.24f, 1.20f), vec2(1.10f, 1.16f), vec2(1.10f, -0.16f), vec2(1.18f, -0.22f)};
    RideShapes::lathe(b, mat4(), ring, violet, 48);
    b.addTorus(translate(0, 1.19f, 0), yellow, 1.26f, 0.045f, 48, 8);
    b.addTorus(translate(0, -0.20f, 0), yellow, 1.34f, 0.045f, 48, 8);
    for (int i = 0; i < 4; ++i) {
        const mat4 M = rotateY(i * PI * 0.5f);
        b.addBox(M * translate(1.00f, 0.95f, 0) * scale(0.32f, 0.12f, 0.36f), dark);
        b.addBox(M * translate(1.00f, 0.00f, 0) * scale(0.32f, 0.12f, 0.36f), dark);
        for (int k = 0; k < 2; ++k) b.addCylinder(M * translate(0.90f, k ? 0.80f : 0.15f, 0) * rotateX(PI * 0.5f) * scale(0.17f, 0.10f, 0.17f), shell, 14, true);
    }
    // seat: a shell of plastic with side cheeks, a headrest and a cushion
    auto seat = [](const vec3& p) {
        float back = roundBox(p, vec3(0, 0.42f, 0.170f), vec3(0.225f, 0.52f, 0.055f), 0.05f);
        float base = roundBox(p, vec3(0, -0.055f, -0.09f), vec3(0.225f, 0.055f, 0.27f), 0.045f);
        float d = smoothUnion(back, base, 0.10f);
        vec3 q(std::fabs(p.x), p.y, p.z);
        d = smoothUnion(d, limb(q, vec3(0.225f, 0.02f, -0.22f), vec3(0.225f, 0.06f, 0.14f), 0.030f, 0.040f), 0.03f);
        d = smoothUnion(d, limb(q, vec3(0.215f, 0.62f, 0.12f), vec3(0.190f, 0.90f, 0.11f), 0.035f, 0.045f), 0.04f);
        return d;
    };
    MeshBuilder one;
    RideShapes::solid(one, Axis(-0.30f).to(0.30f, 0.024f), Axis(-0.16f).to(1.00f, 0.026f), Axis(-0.42f).to(0.28f, 0.024f), seat, shell);
    // shoulder harness: one bar from the backrest over both shoulders and across the lap, with soft pads on the chest
    const std::vector<vec3> frame = {vec3(-0.155f, 0.62f, 0.15f), vec3(-0.155f, 0.72f, 0.00f), HARNESS_TOP * vec3(-1, 1, 1), HARNESS_LOW * vec3(-1, 1, 1),
                                     HARNESS_LOW, HARNESS_TOP, vec3(0.155f, 0.72f, 0.00f), vec3(0.155f, 0.62f, 0.15f)};
    RideShapes::pipe(one, mat4(), frame, HARNESS_RADIUS, 0.075f, yellow);
    for (int side = -1; side <= 1; side += 2) {
        const vec3 mirror((float)side, 1.0f, 1.0f), top(0.155f, 0.72f, 0.00f);
        const std::vector<vec3> pad = {mix(top, HARNESS_TOP, 0.42f) * mirror, mix(top, HARNESS_TOP, 0.90f) * mirror};
        RideShapes::pipe(one, mat4(), pad, 0.038f, 0.0f, shell);
    }
    one.addTube(vec3(0, HARNESS_LOW.y, HARNESS_LOW.z), vec3(0, 0.00f, -0.24f), 0.012f, fabric(rgb(30, 30, 34)), 6, false);          // belt
    for (int i = 0; i < SEATS; ++i) {
        const float a = TWO_PI * (i + 0.5f) / SEATS;
        b.append(one, rotateY(-a) * translate(SEAT_RING, 0.0f, 0.0f) * rotateY(-PI * 0.5f));
        b.addSphere(translate(std::cos(a) * 1.33f, 1.24f, std::sin(a) * 1.33f) * scale(0.10f), emissive(i % 2 ? rgb(190, 120, 255) : rgb(110, 210, 255), 2.4f), 8, 6);
    }
    m_carriage.upload(b);
}

const char* DropTower::phaseName() const {
    switch (m_phase) {
        case Phase::Lift:  return "going up";
        case Phase::Hold:  return "wait for it...";
        case Phase::Fall:  return "FREE FALL";
        case Phase::Brake: return "magnetic brake";
        case Phase::Land:  return "landing";
        default:           return "station";
    }
}

void DropTower::requestStart() {
    if (controller.isActive()) return;
    controller.setState(RideState::Starting);
    m_phase = Phase::Station;
    m_timer = 1.6f;                                         // the harnesses close
    m_dropsLeft = 2;
}

void DropTower::requestStop() {
    if (!controller.isActive()) return;
    m_dropsLeft = 0;
    controller.setState(RideState::Stopping);
    if (m_phase == Phase::Lift || m_phase == Phase::Hold) m_phase = Phase::Land;      // comes down on the cable
}

void DropTower::step(float dt) {
    float a = 0.0f;
    switch (m_phase) {
        case Phase::Station:
            m_h = m_v = 0.0f;
            m_timer -= dt;
            if (m_timer > 0.0f) break;
            if (m_dropsLeft > 0) { m_phase = Phase::Lift; controller.setState(RideState::Running); }
            else controller.setState(RideState::Stopped);
            break;
        case Phase::Lift: {
            // as fast as possible, but able to stop at the top with 1.2 m/s^2
            float wanted = minf(LIFT_SPEED, std::sqrt(2.0f * 1.2f * maxf(m_top - m_h, 0.0f)) + 0.04f);
            a = clampf((wanted - m_v) * 6.0f, -3.0f, 1.2f);
            if (m_h >= m_top - 0.01f) { m_phase = Phase::Hold; m_v = a = 0.0f; m_timer = m_rng.range(1.8f, 4.8f); }
            break;
        }
        case Phase::Hold:
            m_v = 0.0f;
            m_timer -= dt;
            if (m_timer <= 0.0f) { m_phase = Phase::Fall; --m_dropsLeft; }
            break;
        case Phase::Fall:
            a = -cfg.gravity + 0.0035f * m_v * m_v;
            if (m_h < m_brakeHeight) m_phase = Phase::Brake;
            break;
        case Phase::Brake:
            a = minf(BRAKE_K * -m_v, BRAKE_MAX) - cfg.gravity;
            if (m_v > -cfg.gravity / BRAKE_K * 1.25f) m_phase = Phase::Land;
            break;
        case Phase::Land: {
            float wanted = -minf(m_h > 9.0f ? 2.6f : LAND_SPEED, std::sqrt(2.0f * 0.8f * maxf(m_h, 0.0f)) + 0.03f);
            a = clampf((wanted - m_v) * 4.0f, -2.5f, 6.0f);
            if (m_h <= 0.005f) { m_phase = Phase::Station; m_h = m_v = a = 0.0f; m_timer = m_dropsLeft > 0 ? 2.5f : 1.2f; if (m_dropsLeft == 0) controller.setState(RideState::Stopping); }
            break;
        }
    }
    m_v += a * dt;
    m_h = clampf(m_h + m_v * dt, 0.0f, m_top + 0.05f);
    m_weight = expApproach(m_weight, 1.0f + a / cfg.gravity, 14.0f, dt);
}

void DropTower::update(float dt) {
    m_time += dt;
    if (!controller.isActive()) { m_weight = 1.0f; return; }
    const int steps = maxi(1, (int)std::ceil(dt / 0.005f));
    for (int i = 0; i < steps && controller.isActive(); ++i) step(dt / steps);
}

mat4 DropTower::seatMatrix(int seat) const {
    const float a = TWO_PI * (seat % SEATS + 0.5f) / SEATS;
    return translate(m_base + vec3(0, STATION_Y + m_h, 0)) * rotateY(-a) * translate(SEAT_RING, 0.76f, 0.0f) * rotateY(-PI * 0.5f);
}

RiderFit DropTower::riderFit(int) const {
    return RiderFit(RiderPose::Harness, HARNESS_RADIUS, mix(HARNESS_LOW, HARNESS_TOP, 0.42f) - vec3(0.0f, 0.76f, 0.0f), vec3(-1, 0, 0));
}

void DropTower::draw(Renderer& r) const {
    const vec3 at = m_base + vec3(0, STATION_Y + m_h, 0);
    if (!r.isVisible(at - vec3(2.4f, 1.0f, 2.4f), at + vec3(2.4f, 2.0f, 2.4f))) return;
    r.draw(m_carriage, translate(at));
}

void DropTower::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    out.push_back(PointLight(m_base + vec3(2.6f, 3.6f, 0), vec3(0.75f, 0.62f, 1.0f), 5.5f * night, 13.0f));
    out.push_back(PointLight(m_base + vec3(0, STATION_Y + m_h + 1.7f, 0), vec3(0.62f, 0.72f, 1.0f), 3.0f * night, 9.0f));
}
