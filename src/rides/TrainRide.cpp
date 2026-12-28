#include "rides/TrainRide.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;

namespace {
const float HALF_STRAIGHT = 9.0f;    // half length of the straight sections
const float TURN_RADIUS = 11.0f;
const float RAIL_TOP = 0.25f;
const float RAIL_HALF_GAUGE = 0.62f;
const float WHEEL_RADIUS = 0.35f;
const float LOCO_LENGTH = 4.0f, CAR_LENGTH = 3.4f, COUPLING_GAP = 0.5f;
const float STATION_STOP_X = 7.0f;   // locomotive front stops here (relative to centre)
}

TrainRide::TrainRide(const vec3& c, StaticBatch& batch, CollisionWorld& collision)
    : Ride("PARK TRAIN", (int)cfg.priceTrain) {
    m_center = c;
    m_carCount = (int)clampf(cfg.trainCars, 1.0f, 6.0f);

    // stadium-shaped closed track: straight, semicircle, straight, semicircle
    std::vector<vec3> pts;
    const float step = 0.5f;
    for (float x = -HALF_STRAIGHT; x < HALF_STRAIGHT; x += step)
        pts.push_back(c + vec3(x, RAIL_TOP, TURN_RADIUS));
    for (float a = 0.0f; a < PI; a += step / TURN_RADIUS)
        pts.push_back(c + vec3(HALF_STRAIGHT + std::sin(a) * TURN_RADIUS, RAIL_TOP, std::cos(a) * TURN_RADIUS));
    for (float x = HALF_STRAIGHT; x > -HALF_STRAIGHT; x -= step)
        pts.push_back(c + vec3(x, RAIL_TOP, -TURN_RADIUS));
    for (float a = PI; a < TWO_PI; a += step / TURN_RADIUS)
        pts.push_back(c + vec3(-HALF_STRAIGHT + std::sin(a) * TURN_RADIUS, RAIL_TOP, std::cos(a) * TURN_RADIUS));
    m_track.buildFromPolyline(pts, 0.25f);

    m_stopS = HALF_STRAIGHT + STATION_STOP_X;   // distance from the start of the south straight
    m_s = m_stopS;

    center = c;
    boardingPoint = c + vec3(0.0f, 0.65f, TURN_RADIUS + 2.6f);
    exitPoint = c + vec3(-3.0f, 0.0f, TURN_RADIUS + 7.0f);

    buildTrack(batch, collision);
    buildMeshes();
}

void TrainRide::buildTrack(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_center);
    Material ballast = granular(rgb(120, 110, 100));
    Material sleeper = wood(rgb(95, 65, 45));
    Material rail = metal(rgb(150, 150, 155));
    const float L = m_track.length();

    // gravel bed: one continuous band with sloping sides, so that it stays closed in the bends
    const int pieces = (int)std::ceil(L / 0.5f);
    const float across[4] = {-1.32f, -1.16f, 1.16f, 1.32f}, height[4] = {0.0f, 0.10f, 0.10f, 0.0f};
    const vec3 slope[3] = {vec3(-0.10f, 0.16f, 0), vec3(0, 1, 0), vec3(0.10f, 0.16f, 0)};
    for (int strip = 0; strip < 3; ++strip) {
        unsigned int last = 0;
        for (int i = 0; i <= pieces; ++i) {
            vec3 p, f, u, r;
            m_track.frame(L * (i % pieces) / pieces, p, f, u, r);
            const vec3 n = r * slope[strip].x + vec3(0, slope[strip].y, 0), ground(p.x, 0.0f, p.z);
            const unsigned int v = b.addVertex(ground + r * across[strip] + vec3(0, height[strip], 0), n, ballast);
            b.addVertex(ground + r * across[strip + 1] + vec3(0, height[strip + 1], 0), n, ballast);
            if (i > 0) { b.addTriangle(last, last + 1, v + 1); b.addTriangle(last, v + 1, v); }
            last = v;
        }
    }
    for (float s = 0.0f; s < L; s += 0.7f) {
        vec3 p, f, u, r;
        m_track.frame(s, p, f, u, r);
        b.addBeam(p - r * 0.85f - vec3(0, 0.13f, 0), p + r * 0.85f - vec3(0, 0.13f, 0), 0.22f, 0.08f, sleeper, vec3(0, 1, 0));
    }
    for (float s = 0.0f; s < L; s += 0.5f) {
        vec3 p0, f0, u0, r0, p1, f1, u1, r1;
        m_track.frame(s, p0, f0, u0, r0);
        m_track.frame(s + 0.5f, p1, f1, u1, r1);
        for (int side = -1; side <= 1; side += 2)
            b.addBeam(p0 + r0 * (side * RAIL_HALF_GAUGE) - vec3(0, 0.04f, 0),
                      p1 + r1 * (side * RAIL_HALF_GAUGE) - vec3(0, 0.04f, 0), 0.07f, 0.08f, rail, vec3(0, 1, 0));
    }

    // ---- station: platform, roof, sign ----
    vec3 c = m_center;
    float pz0 = c.z + TURN_RADIUS + 1.1f, pz1 = c.z + TURN_RADIUS + 3.9f;
    float px0 = c.x - 9.5f, px1 = c.x + 9.5f;
    vec3 pc((px0 + px1) * 0.5f, 0.0f, (pz0 + pz1) * 0.5f);
    b.addBlock(pc + vec3(0, 0.32f, 0), vec3(px1 - px0, 0.64f, pz1 - pz0), concrete(rgb(175, 165, 150)));
    b.addBlock(pc + vec3(0, 0.655f, 0), vec3(px1 - px0 + 0.06f, 0.03f, pz1 - pz0 + 0.06f), planks(rgb(150, 105, 65)));
    b.addBlock(vec3(pc.x, 0.67f, pz0 + 0.1f), vec3(px1 - px0, 0.02f, 0.15f), painted(Materials::yellow()));
    col.addPlatform(px0, pz0, px1, pz1 + 1.4f, 0.65f);
    // a wide step on the path side
    b.addBlock(vec3(pc.x, 0.16f, pz1 + 0.7f), vec3(6.0f, 0.32f, 1.4f), concrete(rgb(165, 155, 140)));

    Material post = painted(rgb(120, 40, 35));
    Material roof = painted(rgb(40, 90, 60));
    for (int i = 0; i < 4; ++i) {
        float x = px0 + 1.0f + i * ((px1 - px0 - 2.0f) / 3.0f);
        b.addTube(vec3(x, 0.65f, pz1 - 0.4f), vec3(x, 3.6f, pz1 - 0.4f), 0.12f, post, 10, false);
        col.addCircle(vec3(x, 0.0f, pz1 - 0.4f), 0.25f);
    }
    // sloped roof
    b.addBox(translate(pc.x, 3.85f, pc.z - 0.8f) * rotateX(-0.18f) * scale(px1 - px0 + 1.0f, 0.15f, 5.0f), roof);
    b.addBox(translate(pc.x, 3.6f, pz1 - 0.4f) * scale(px1 - px0 + 0.4f, 0.3f, 0.2f), post);
    // name board: stands on the front edge of the roof (y 4.37 at z + 1.66), readable from both sides
    const vec3 board(pc.x, 4.98f, pc.z + 1.56f);
    b.addBlock(board, vec3(7.6f, 1.04f, 0.12f), painted(rgb(245, 235, 210)));
    b.addBlock(board + vec3(0, 0.55f, 0), vec3(7.8f, 0.10f, 0.18f), post);
    b.addBlock(board - vec3(0, 0.55f, 0), vec3(7.8f, 0.10f, 0.18f), post);
    for (int side = -1; side <= 1; side += 2) {
        b.addBlock(board + vec3(side * 3.85f, 0, 0), vec3(0.10f, 1.2f, 0.18f), post);
        b.addTube(board + vec3(side * 3.60f, 0.45f, -0.05f), vec3(pc.x + side * 3.60f, 4.12f, pc.z + 0.35f), 0.03f, metal(steel()), 8, true);
        Props::text(b, "PARK TRAIN", translate(board) * rotateY(side > 0 ? 0.0f : PI) * translate(0, 0, 0.07f), 0.11f, 0.05f, emissive(rgb(190, 32, 30), 1.0f));
    }
    Props::bulbString(b, vec3(px0, 3.45f, pz1 - 0.25f), vec3(px1, 3.45f, pz1 - 0.25f), 16, rgb(255, 230, 160));
    // benches on the platform
    benches.push_back(vec3(pc.x - 7.0f, 0.65f, pz1 - 0.8f));
    benches.push_back(vec3(pc.x + 6.0f, 0.65f, pz1 - 0.8f));
    for (size_t i = 0; i < benches.size(); ++i) {
        Props::bench(b, benches[i], PI);
        col.addCircle(benches[i], 0.6f, 1.6f);
    }

    // central island inside the loop: flower beds (Park adds the trees)
    Random rng(77);
    Props::flowerBed(b, c + vec3(-8.0f, 0.0f, 0.0f), 6.0f, 3.0f, rng);
    Props::flowerBed(b, c + vec3(8.0f, 0.0f, 0.0f), 6.0f, 3.0f, rng);
}

void TrainRide::buildMeshes() {
    // ---- locomotive (forward = -Z, origin = rail top, centre of the vehicle) ----
    {
        MeshBuilder b;
        Material black = metal(rgb(30, 30, 32));
        Material boiler = painted(rgb(30, 110, 60));
        Material red = painted(rgb(190, 35, 35));
        Material gold = metal(Materials::gold());
        b.addBox(translate(0, 0.65f, 0) * scale(1.5f, 0.25f, 4.0f), black);
        b.addCylinder(translate(0, 1.35f, -0.55f) * rotateX(PI * 0.5f) * scale(1.1f, 2.6f, 1.1f), boiler, 20, true);
        for (int i = 0; i < 3; ++i)
            b.addCylinder(translate(0, 1.35f, -1.5f + i * 0.9f) * rotateX(PI * 0.5f) * scale(1.16f, 0.08f, 1.16f), gold, 20, false);
        // smokebox with a round door: rim, bolts, two hinges and the locking wheel
        const float AXIS = 1.35f, FRONT = -2.03f;
        Material iron = Material(rgb(58, 61, 66), 0.38f, 0.80f, 0.45f, 38.0f);
        Material bright = metal(rgb(176, 180, 186));
        b.addCylinder(translate(0, AXIS, FRONT + 0.115f) * rotateX(PI * 0.5f) * scale(1.17f, 0.23f, 1.17f), iron, 40, true);
        const mat4 door = translate(0, AXIS, FRONT) * rotateX(-PI * 0.5f);      // +Y points forward
        std::vector<vec2> dome = {vec2(0.450f, -0.01f), vec2(0.450f, 0.030f)};
        for (int i = 0; i <= 8; ++i) dome.push_back(vec2(0.435f * (1.0f - i / 8.0f), 0.040f + 0.050f * (1.0f - (1.0f - i / 8.0f) * (1.0f - i / 8.0f))));
        RideShapes::lathe(b, door, dome, Material(rgb(74, 78, 84), 0.38f, 0.80f, 0.55f, 46.0f), 40);
        b.addTorus(door * translate(0, 0.022f, 0), gold, 0.465f, 0.018f, 40, 8);
        for (int i = 0; i < 16; ++i) {
            const float a = TWO_PI * (i + 0.5f) / 16.0f;
            b.addSphere(door * translate(0.530f * std::cos(a), 0.002f, 0.530f * std::sin(a)) * scale(0.036f), bright, 8, 6);
        }
        for (int side = -1; side <= 1; side += 2) {
            b.addBox(translate(0.235f, AXIS + side * 0.19f, FRONT - 0.068f) * rotateY(0.13f) * scale(0.42f, 0.045f, 0.022f), iron);
            b.addTube(vec3(0.462f, AXIS + side * 0.19f - 0.05f, FRONT - 0.040f), vec3(0.462f, AXIS + side * 0.19f + 0.05f, FRONT - 0.040f), 0.022f, bright, 10, true);
        }
        b.addTube(vec3(0, AXIS, FRONT - 0.07f), vec3(0, AXIS, FRONT - 0.17f), 0.026f, bright, 12, true);
        b.addTorus(door * translate(0, 0.135f, 0), bright, 0.105f, 0.012f, 28, 8);
        for (int i = 0; i < 3; ++i) {
            const float a = PI * i / 3.0f + 0.3f;
            const vec3 d(0.105f * std::cos(a), 0.105f * std::sin(a), 0.0f), c(0, AXIS, FRONT - 0.135f);
            b.addTube(c - d, c + d, 0.008f, bright, 6, false);
        }
        // number plate below the locking wheel
        b.addBlock(vec3(0, AXIS - 0.275f, FRONT - 0.075f), vec3(0.22f, 0.17f, 0.04f), gold);
        b.addBlock(vec3(0, AXIS - 0.275f, FRONT - 0.085f), vec3(0.19f, 0.14f, 0.04f), red);
        Props::text(b, "7", translate(0, AXIS - 0.275f, FRONT - 0.107f) * rotateY(PI), 0.015f, 0.010f, gold);
        // chimney with a flared rim
        std::vector<vec2> chimney = {vec2(0.27f, -0.02f), vec2(0.20f, 0.08f), vec2(0.165f, 0.18f), vec2(0.18f, 0.62f), vec2(0.29f, 0.80f), vec2(0.31f, 0.81f),
                                     vec2(0.31f, 0.87f), vec2(0.27f, 0.88f), vec2(0.15f, 0.70f), vec2(0.0f, 0.68f)};
        RideShapes::lathe(b, translate(0, 1.90f, -1.45f), chimney, iron, 32);
        b.addTorus(translate(0, 2.745f, -1.45f), gold, 0.312f, 0.014f, 32, 6);
        b.addHemisphere(translate(0, 1.85f, -0.4f) * scale(0.6f, 0.6f, 0.6f), gold, 24, 10);
        // headlamp on a bracket above the door
        const vec3 lamp(0, 2.06f, -1.98f);
        b.addBlock(lamp - vec3(0, 0.155f, 0), vec3(0.16f, 0.06f, 0.20f), iron);
        b.addTube(lamp + vec3(0, 0, 0.13f), lamp - vec3(0, 0, 0.13f), 0.140f, iron, 28, true);
        b.addHemisphere(translate(lamp + vec3(0, 0, 0.13f)) * rotateX(PI * 0.5f) * scale(0.28f, 0.10f, 0.28f), iron, 28, 6);
        b.addTorus(translate(lamp - vec3(0, 0, 0.13f)) * rotateX(PI * 0.5f), gold, 0.137f, 0.016f, 32, 8);
        b.addSphere(translate(lamp - vec3(0, 0, 0.125f)) * scale(0.250f, 0.250f, 0.060f), emissive(rgb(255, 244, 205), 1.5f), 24, 10);
        // cab
        b.addBox(translate(0, 1.06f, 1.34f) * scale(1.46f, 0.58f, 1.28f), red);
        b.addBox(translate(-0.72f, 1.75f, 1.35f) * scale(0.07f, 0.9f, 1.3f), red);
        b.addBox(translate(0.72f, 1.75f, 1.35f) * scale(0.07f, 0.9f, 1.3f), red);
        b.addBox(translate(0, 1.75f, 0.73f) * scale(1.5f, 0.9f, 0.07f), red);
        b.addBox(translate(0, 1.85f, 0.69f) * scale(1.0f, 0.4f, 0.02f), Materials::glass(rgb(120, 160, 190)));
        b.addBox(translate(0, 2.35f, 1.35f) * scale(1.8f, 0.1f, 1.7f), black);
        // buffer beam with two buffers, cow-catcher below
        b.addBlock(vec3(0, 0.72f, -2.13f), vec3(1.6f, 0.24f, 0.12f), red);
        for (int side = -1; side <= 1; side += 2) {
            const float x = side * 0.56f;
            b.addTube(vec3(x, 0.72f, -2.18f), vec3(x, 0.72f, -2.31f), 0.055f, iron, 16, false);
            b.addTube(vec3(x, 0.72f, -2.31f), vec3(x, 0.72f, -2.345f), 0.125f, bright, 24, true);
        }
        for (int i = -4; i <= 4; ++i)
            b.addBeam(vec3(i * 0.135f, 0.62f, -2.17f), vec3(i * 0.115f, 0.13f, -2.44f + 0.030f * std::abs(i)), 0.045f, 0.035f, painted(Materials::yellow()), vec3(0, 0, 1));
        for (int side = -1; side <= 1; side += 2)
            b.addBeam(vec3(0, 0.13f, -2.44f), vec3(side * 0.48f, 0.13f, -2.31f), 0.050f, 0.050f, painted(Materials::yellow()), vec3(0, 1, 0));
        m_locoMesh.upload(b);
    }
    // ---- passenger car ----
    {
        MeshBuilder b;
        Material black = metal(rgb(30, 30, 32));
        Material body = painted(rgb(40, 95, 190));
        Material seat = wood(rgb(160, 110, 70));
        b.addBox(translate(0, 0.65f, 0) * scale(1.5f, 0.2f, CAR_LENGTH - 0.1f), black);
        b.addBox(translate(0, 0.8f, 0) * scale(1.6f, 0.1f, CAR_LENGTH), seat);
        b.addBox(translate(-0.78f, 1.15f, 0) * scale(0.06f, 0.6f, CAR_LENGTH), body);
        b.addBox(translate(0.78f, 1.15f, 0) * scale(0.06f, 0.6f, CAR_LENGTH), body);
        b.addBox(translate(0, 1.15f, -1.68f) * scale(1.6f, 0.6f, 0.06f), body);
        b.addBox(translate(0, 1.15f, 1.68f) * scale(1.6f, 0.6f, 0.06f), body);
        b.addBox(translate(-0.8f, 1.47f, 0) * scale(0.08f, 0.05f, CAR_LENGTH), metal(Materials::gold()));
        b.addBox(translate(0.8f, 1.47f, 0) * scale(0.08f, 0.05f, CAR_LENGTH), metal(Materials::gold()));
        for (int row = 0; row < 2; ++row) {
            float z = row == 0 ? -0.75f : 0.75f;
            b.addBox(translate(0, 1.2f, z) * scale(1.4f, 0.1f, 0.45f), seat);
            b.addBox(translate(0, 1.45f, z + 0.25f) * scale(1.4f, 0.55f, 0.08f), seat);
            b.addBox(translate(0, 1.0f, z) * scale(1.3f, 0.35f, 0.35f), black);
        }
        for (int i = 0; i < 4; ++i) {
            float x = (i & 1) ? 0.74f : -0.74f, z = (i & 2) ? 1.6f : -1.6f;
            b.addTube(vec3(x, 1.4f, z), vec3(x, 2.5f, z), 0.04f, metal(steel()), 6, false);
        }
        for (int i = 0; i < 6; ++i) {
            Material stripe = fabric(i % 2 == 0 ? rgb(220, 40, 45) : rgb(250, 245, 235));
            b.addBox(translate(0, 2.55f, -1.5f + i * 0.6f) * scale(1.8f, 0.07f, 0.6f), stripe);
        }
        m_carMesh.upload(b);
    }
    // ---- wheel set (axle with two wheels) ----
    {
        MeshBuilder b;
        Material wheel = painted(rgb(170, 30, 30));
        Material dark = metal(rgb(40, 40, 42));
        for (int side = -1; side <= 1; side += 2) {
            float x = side * RAIL_HALF_GAUGE;
            b.addCylinder(translate(x, 0, 0) * rotateZ(PI * 0.5f) * scale(WHEEL_RADIUS * 2.0f, 0.1f, WHEEL_RADIUS * 2.0f), wheel, 16, true);
            b.addCylinder(translate(x - side * 0.07f, 0, 0) * rotateZ(PI * 0.5f) * scale(WHEEL_RADIUS * 2.2f, 0.03f, WHEEL_RADIUS * 2.2f), dark, 16, true);
            // spokes make the rotation visible
            b.addBox(translate(x + side * 0.06f, 0, 0) * scale(0.03f, WHEEL_RADIUS * 1.8f, 0.07f), dark);
            b.addBox(translate(x + side * 0.06f, 0, 0) * scale(0.03f, 0.07f, WHEEL_RADIUS * 1.8f), dark);
        }
        b.addTube(vec3(-RAIL_HALF_GAUGE, 0, 0), vec3(RAIL_HALF_GAUGE, 0, 0), 0.05f, dark, 8, false);
        m_wheelMesh.upload(b);
    }
}

float TrainRide::vehicleLength(int index) const { return index == 0 ? LOCO_LENGTH : CAR_LENGTH; }

float TrainRide::vehicleCenter(int index) const {
    if (index == 0) return m_s - LOCO_LENGTH * 0.5f;
    return m_s - LOCO_LENGTH - COUPLING_GAP - (index - 1) * (CAR_LENGTH + COUPLING_GAP) - CAR_LENGTH * 0.5f;
}

void TrainRide::requestStart() {
    if (controller.state() != RideState::Stopped) return;
    m_travelled = 0.0f;
    m_targetDistance = maxf(1.0f, std::floor(cfg.trainLaps)) * m_track.length();
    controller.setState(RideState::Starting);
}

// Stop at the station the next time the train reaches it.
void TrainRide::requestStop() {
    RideState s = controller.state();
    if (s != RideState::Starting && s != RideState::Running) return;
    float d = m_track.forwardDistance(m_s, m_stopS);
    float braking = m_velocity * m_velocity / (2.0f * cfg.trainBrakeDecel);
    if (d < braking + 1.0f) d += m_track.length();
    m_targetDistance = m_travelled + d;
}

int TrainRide::lapsRemaining() const {
    if (controller.state() == RideState::Stopped) return 0;
    return (int)std::ceil((m_targetDistance - m_travelled) / m_track.length() - 0.001f);
}

void TrainRide::update(float dt) {
    RideState state = controller.state();
    float remaining = m_targetDistance - m_travelled;

    if (state == RideState::Starting || state == RideState::Running) {
        if (state == RideState::Starting) {
            m_velocity += cfg.trainAccel * dt;                         // gradual acceleration
            if (m_velocity >= cfg.trainCruiseSpeed) {
                m_velocity = cfg.trainCruiseSpeed;
                controller.setState(RideState::Running);
            }
        } else {
            m_velocity = cfg.trainCruiseSpeed;                         // cruise
        }
        float brakingDistance = m_velocity * m_velocity / (2.0f * cfg.trainBrakeDecel);
        if (remaining <= brakingDistance + 0.05f) controller.setState(RideState::Stopping);
    } else if (state == RideState::Stopping) {
        if (remaining <= 0.01f || m_velocity * dt >= remaining) {
            m_s = m_stopS;
            m_velocity = 0.0f;
            m_travelled = m_targetDistance = 0.0f;
            controller.setState(RideState::Stopped);
            return;
        }
        float decel = m_velocity * m_velocity / (2.0f * remaining);   // a = v^2 / (2 d)
        m_velocity = maxf(m_velocity - decel * dt, 0.3f);
    } else {
        m_velocity = 0.0f;
        return;
    }
    m_s = wrapf(m_s + m_velocity * dt, m_track.length());
    m_travelled += m_velocity * dt;
}

mat4 TrainRide::seatMatrix(int seat) const {
    int car = 1 + (seat / 4) % m_carCount;
    int row = (seat % 4) / 2;
    float x = (seat % 2 == 0) ? -0.35f : 0.35f;
    float z = row == 0 ? -0.75f : 0.75f;
    return m_track.transform(vehicleCenter(car)) * translate(x, 1.95f, z);
}

void TrainRide::draw(Renderer& r) const {
    float spin = -m_s / WHEEL_RADIUS;   // rolling without slipping: angle = s / r
    for (int i = 0; i <= m_carCount; ++i) {
        mat4 M = m_track.transform(vehicleCenter(i));
        r.draw(i == 0 ? m_locoMesh : m_carMesh, M);
        if (i == 0) {
            for (int a = -1; a <= 1; ++a)
                r.draw(m_wheelMesh, M * translate(0, WHEEL_RADIUS, a * 1.2f) * rotateX(spin));
        } else {
            for (int a = -1; a <= 1; a += 2)
                r.draw(m_wheelMesh, M * translate(0, WHEEL_RADIUS, a * 1.1f) * rotateX(spin));
        }
    }
}

void TrainRide::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    mat4 loco = m_track.transform(vehicleCenter(0));
    out.push_back(PointLight(transformPoint(loco, vec3(0, 1.6f, -3.5f)), vec3(1.0f, 0.95f, 0.8f), 4.0f * night, 12.0f));
    out.push_back(PointLight(m_center + vec3(-1.0f, 3.2f, TURN_RADIUS + 2.5f), vec3(1.0f, 0.85f, 0.6f), 4.0f * night, 12.0f));
}
