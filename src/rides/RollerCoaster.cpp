#include "rides/RollerCoaster.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;
using namespace sculpting;

namespace {
// Control points of the closed track (x, rail height, z) in world space.
// 0-2 station, 3-6 chain lift, 7-9 crest, 10-12 first drop, 13-16 camel-back hill,
// 17-21 low turn back into the station (brake run).
const float TRACK_POINTS[][3] = {
    {66.0f, 1.0f, 2.0f},  {66.0f, 1.0f, -6.0f},  {66.0f, 1.0f, -14.0f},
    {66.0f, 2.2f, -22.0f}, {66.0f, 11.5f, -36.0f}, {66.0f, 21.0f, -50.0f},
    {65.0f, 25.0f, -60.0f}, {60.0f, 26.0f, -68.0f}, {52.0f, 26.0f, -72.0f},
    {44.0f, 25.0f, -70.0f}, {39.0f, 20.0f, -63.0f}, {38.0f, 9.0f, -54.0f},
    {38.0f, 2.5f, -45.0f}, {38.0f, 4.0f, -38.0f},  {38.0f, 13.0f, -29.0f},
    {38.0f, 14.5f, -24.0f}, {38.0f, 6.0f, -15.0f},  {39.0f, 2.5f, -7.0f},
    {43.0f, 2.5f, 1.0f},  {50.0f, 2.3f, 6.0f},    {58.0f, 1.8f, 7.0f},
    {63.0f, 1.3f, 5.5f},
};
const int STATION_STOP_POINT = 1;
const int LIFT_START_POINT = 3;
const int LIFT_END_POINT = 7;
const int BRAKE_START_POINT = 18;
const float RAIL_HALF_GAUGE = 0.55f;
const float EYE_Y = 1.32f, BAR_Y = 0.905f, BAR_Z = -0.230f, BAR_RADIUS = 0.020f;    // eye and lap bar in the car, BAR_Z from the middle of the seat
const float STATION_SPEED = 3.0f;

enum Phase { PHASE_STATION, PHASE_DISPATCH, PHASE_LIFT, PHASE_FREE, PHASE_BRAKES };

// Sweeps a circle along a list of frames -> a smooth closed tube (rails, spine)
void sweepTube(MeshBuilder& b, const std::vector<vec3>& centers, const std::vector<vec3>& rights,
               const std::vector<vec3>& ups, float radius, int sides, const Material& mat) {
    const int n = (int)centers.size();
    unsigned int base = (unsigned int)b.vertices.size();
    for (int i = 0; i < n; ++i)
        for (int k = 0; k <= sides; ++k) {
            float a = TWO_PI * (float)k / (float)sides;
            vec3 normal = rights[i] * std::cos(a) + ups[i] * std::sin(a);
            b.addVertex(centers[i] + normal * radius, normal, mat);
        }
    int ring = sides + 1;
    for (int i = 0; i < n; ++i) {
        int next = (i + 1) % n;
        for (int k = 0; k < sides; ++k) {
            unsigned int a0 = base + i * ring + k, a1 = a0 + 1;
            unsigned int b0 = base + next * ring + k, b1 = b0 + 1;
            b.addTriangle(a0, b0, a1);
            b.addTriangle(a1, b0, b1);
        }
    }
}
} // namespace

RollerCoaster::RollerCoaster(const vec3& offset, StaticBatch& batch, CollisionWorld& collision)
    : Ride("ROLLER COASTER", (int)cfg.priceCoaster), m_offset(offset) {
    std::vector<vec3> ctrl;
    for (size_t i = 0; i < sizeof(TRACK_POINTS) / sizeof(TRACK_POINTS[0]); ++i)
        ctrl.push_back(vec3(TRACK_POINTS[i][0], TRACK_POINTS[i][1], TRACK_POINTS[i][2]) + m_offset);
    m_track.buildFromCatmullRom(ctrl, 0.25f);
    m_track.computeBanking(12.0f, cfg.coasterMaxBank, cfg.gravity);

    m_stopS = m_track.controlPointDistance(STATION_STOP_POINT);
    m_liftStartS = m_track.controlPointDistance(LIFT_START_POINT);
    m_liftEndS = m_track.controlPointDistance(LIFT_END_POINT);
    m_brakeStartS = m_track.controlPointDistance(BRAKE_START_POINT);
    m_s = m_stopS;
    m_carCount = (int)clampf(cfg.coasterCars, 1.0f, 5.0f);

    center = vec3(52.0f, 0.0f, -30.0f) + m_offset;
    boardingPoint = vec3(69.2f, 1.0f, -6.0f) + m_offset;
    exitPoint = vec3(70.0f, 0.0f, 8.0f) + m_offset;

    buildTrack(batch, collision);
    buildStation(batch, collision);
    buildCarMesh();
}

void RollerCoaster::buildTrack(StaticBatch& batch, CollisionWorld& collision) {
    MeshBuilder& b = batch.at(vec3(52.0f, 0.0f, -30.0f) + m_offset);
    Material railMat = metal(rgb(190, 192, 198));
    Material spineMat = painted(rgb(0, 140, 160));
    Material supportMat = painted(rgb(238, 238, 232));
    Material footing = concrete(concreteGray());
    Material chain = metal(rgb(50, 50, 55));
    Material walkway = metal(rgb(110, 115, 120));

    const float L = m_track.length();
    const float ds = 0.5f;
    const int n = (int)(L / ds);
    std::vector<vec3> leftC, rightC, spineC, rights, ups;
    for (int i = 0; i < n; ++i) {
        vec3 p, f, u, r;
        m_track.frame(i * ds, p, f, u, r);
        leftC.push_back(p - r * RAIL_HALF_GAUGE - u * 0.06f);
        rightC.push_back(p + r * RAIL_HALF_GAUGE - u * 0.06f);
        spineC.push_back(p - u * 0.48f);
        rights.push_back(r);
        ups.push_back(u);
    }
    sweepTube(b, leftC, rights, ups, 0.065f, 8, railMat);
    sweepTube(b, rightC, rights, ups, 0.065f, 8, railMat);
    sweepTube(b, spineC, rights, ups, 0.17f, 8, spineMat);

    // cross ties (V-shaped brackets from both rails to the spine)
    for (float s = 0.0f; s < L; s += 1.2f) {
        vec3 p, f, u, r;
        m_track.frame(s, p, f, u, r);
        vec3 spine = p - u * 0.48f;
        b.addBeam(p - r * RAIL_HALF_GAUGE - u * 0.08f, spine, 0.07f, 0.07f, spineMat, f);
        b.addBeam(p + r * RAIL_HALF_GAUGE - u * 0.08f, spine, 0.07f, 0.07f, spineMat, f);
    }

    // lamps of the light show on both sides of the spine
    for (float s = 0.4f; s < L; s += 0.8f) {
        vec3 p, f, u, r;
        m_track.frame(s, p, f, u, r);
        for (int side = -1; side <= 1; side += 2)
            Props::led(b, p - u * 0.48f + r * (side * 0.185f), 0.17f, Props::LED_TRACK, s);
    }

    // chain lift: chain between the rails + maintenance walkway with railing and bulbs
    for (float s = m_liftStartS; s < m_liftEndS; s += 1.0f) {
        vec3 p0, f0, u0, r0, p1, f1, u1, r1;
        m_track.frame(s, p0, f0, u0, r0);
        m_track.frame(s + 1.0f, p1, f1, u1, r1);
        b.addBeam(p0 - u0 * 0.05f, p1 - u1 * 0.05f, 0.12f, 0.04f, chain, u0);
        b.addBeam(p0 + r0 * 1.15f - u0 * 0.35f, p1 + r1 * 1.15f - u1 * 0.35f, 0.8f, 0.05f, walkway, u0);
        b.addTube(p0 + r0 * 1.5f + u0 * 0.6f, p1 + r1 * 1.5f + u1 * 0.6f, 0.03f, railMat, 5, false);
        b.addTube(p0 + r0 * 1.5f - u0 * 0.35f, p0 + r0 * 1.5f + u0 * 0.6f, 0.03f, railMat, 5, false);
        if (((int)(s - m_liftStartS)) % 3 == 0)
            b.addSphere(translate(p0 + r0 * 1.5f + u0 * 0.68f) * scale(0.14f), emissive(rgb(255, 230, 120), 2.5f), 6, 4);
    }

    // support columns: one every 3.5 m, skipped where another part of the track
    // passes underneath (so columns never pierce the track)
    for (float s = 0.0f; s < L; s += 3.5f) {
        vec3 p, f, u, r;
        m_track.frame(s, p, f, u, r);
        vec3 attach = p - u * 0.6f;
        if (attach.y < 0.9f) continue;            // station area sits on its own deck
        bool blocked = false;
        for (float s2 = 0.0f; s2 < L && !blocked; s2 += 1.0f) {
            if (std::fabs(wrapf(s2 - s + L * 0.5f, L) - L * 0.5f) < 6.0f) continue;
            vec3 q = m_track.position(s2);
            if (q.y < attach.y - 0.5f && horizontalDistance(q, attach) < 1.6f) blocked = true;
        }
        if (blocked) continue;
        float radius = attach.y > 12.0f ? 0.24f : 0.17f;
        vec3 ground(attach.x, 0.0f, attach.z);
        b.addTube(ground, attach, radius, supportMat, 10, false);
        collision.addCircle(ground, 0.45f, attach.y);
        b.addBlock(ground + vec3(0, 0.15f, 0), vec3(0.9f, 0.3f, 0.9f), footing);
        if (attach.y > 9.0f) {
            // A-frame legs for tall supports (spread sideways to the track)
            vec3 side = normalize(vec3(r.x, 0.0f, r.z)) * (attach.y * 0.22f);
            b.addTube(ground + side, attach - u * 0.1f, radius * 0.8f, supportMat, 8, false);
            b.addTube(ground - side, attach - u * 0.1f, radius * 0.8f, supportMat, 8, false);
            b.addTube(mix(ground + side, attach, 0.5f), mix(ground - side, attach, 0.5f), radius * 0.5f, supportMat, 6, false);
            b.addBlock(ground + side + vec3(0, 0.15f, 0), vec3(0.8f, 0.3f, 0.8f), footing);
            b.addBlock(ground - side + vec3(0, 0.15f, 0), vec3(0.8f, 0.3f, 0.8f), footing);
        }
    }
}

void RollerCoaster::buildStation(StaticBatch& batch, CollisionWorld& col) {
    // The station is modelled in the coaster's local layout coordinates and then
    // moved into place with the translation T(offset).
    MeshBuilder b;
    const float ox = m_offset.x, oz = m_offset.z;
    Material slab = concrete(rgb(170, 165, 158));
    Material roofMat = painted(rgb(0, 120, 140));
    Material post = painted(rgb(240, 240, 235));
    Material deck = planks(rgb(150, 105, 65));

    // deck under the track and the passenger platform (walkable)
    b.addBlock(vec3(66.0f, 0.27f, -7.0f), vec3(2.8f, 0.55f, 20.0f), slab);
    b.addBlock(vec3(69.2f, 0.5f, -7.0f), vec3(3.6f, 1.0f, 20.0f), slab);
    b.addBlock(vec3(69.2f, 1.01f, -7.0f), vec3(3.66f, 0.03f, 20.06f), deck);
    col.addPlatform(67.4f + ox, -17.0f + oz, 71.0f + ox, 3.0f + oz, 1.0f);
    for (int k = 0; k < 3; ++k) {
        float h = 1.0f * (1.0f - (float)(k + 1) / 4.0f);
        float z0 = 3.0f + k * 0.7f;
        b.addBlock(vec3(69.2f, h * 0.5f, z0 + 0.35f), vec3(3.6f, h, 0.7f), slab);
        col.addPlatform(67.4f + ox, z0 + oz, 71.0f + ox, z0 + 0.7f + oz, h);
    }
    // yellow safety line at the platform edge
    b.addBlock(vec3(67.55f, 1.03f, -7.0f), vec3(0.15f, 0.02f, 20.0f), painted(Materials::yellow()));
    // back railing
    for (int i = 0; i <= 8; ++i) {
        float z = -17.0f + i * 2.5f;
        b.addTube(vec3(70.9f, 1.0f, z), vec3(70.9f, 2.0f, z), 0.04f, metal(steel()), 6, false);
    }
    b.addTube(vec3(70.9f, 2.0f, -17.0f), vec3(70.9f, 2.0f, 3.0f), 0.04f, metal(steel()), 6, false);
    col.addBox(70.8f + ox, -17.0f + oz, 71.2f + ox, 3.0f + oz, 3.0f);

    // roof on posts
    const float postZ[4] = {-16.5f, -10.5f, -4.5f, 1.5f};
    for (int i = 0; i < 4; ++i) {
        b.addTube(vec3(63.8f, 0.0f, postZ[i]), vec3(63.8f, 5.2f, postZ[i]), 0.15f, post, 10, false);
        b.addTube(vec3(71.3f, 1.0f, postZ[i]), vec3(71.3f, 5.2f, postZ[i]), 0.15f, post, 10, false);
        col.addCircle(vec3(71.3f + ox, 0.0f, postZ[i] + oz), 0.3f);
        col.addCircle(vec3(63.8f + ox, 0.0f, postZ[i] + oz), 0.3f);
    }
    b.addBlock(vec3(67.5f, 5.35f, -7.0f), vec3(8.6f, 0.3f, 21.0f), roofMat);
    b.addBlock(vec3(67.5f, 5.6f, -7.0f), vec3(7.6f, 0.2f, 20.0f), painted(rgb(240, 240, 240)));
    // light panels under the roof
    for (int i = 0; i < 5; ++i)
        b.addBlock(vec3(68.5f, 5.18f, -15.0f + i * 4.0f), vec3(1.2f, 0.04f, 0.4f), emissive(rgb(255, 245, 225), 2.0f));

    // sign above the station entrance (facing south toward the main path)
    b.addBlock(vec3(67.5f, 6.6f, 3.4f), vec3(8.2f, 1.6f, 0.2f), painted(rgb(25, 25, 50)));
    Props::text(b, "ROLLER", translate(67.5f, 7.0f, 3.55f), 0.11f, 0.08f, emissive(rgb(255, 60, 60), 2.0f));
    Props::text(b, "COASTER", translate(67.5f, 6.15f, 3.55f), 0.11f, 0.08f, emissive(rgb(255, 210, 50), 2.0f));
    Props::bulbString(b, vec3(63.6f, 7.45f, 3.55f), vec3(71.4f, 7.45f, 3.55f), 14, rgb(255, 240, 200));

    // operator booth on the platform
    b.addBlock(vec3(70.2f, 1.6f, -15.2f), vec3(1.2f, 1.2f, 1.2f), painted(rgb(230, 225, 210)));
    b.addBlock(vec3(69.5f, 1.55f, -15.2f), vec3(0.2f, 0.4f, 0.9f), painted(rgb(40, 40, 45)));
    b.addSphere(translate(69.38f, 1.8f, -15.4f) * scale(0.12f), emissive(rgb(40, 255, 60), 2.0f), 8, 6);
    b.addSphere(translate(69.38f, 1.8f, -15.0f) * scale(0.12f), emissive(rgb(255, 40, 40), 2.0f), 8, 6);
    col.addBoxCentered(vec3(70.2f + ox, 1.0f, -15.2f + oz), 1.2f, 1.2f, 2.0f);

    batch.at(vec3(68.0f, 0.0f, -7.0f) + m_offset).append(b, translate(m_offset));
}

void RollerCoaster::buildCarMesh() {
    for (int variant = 0; variant < 2; ++variant) {
        MeshBuilder b;
        Material body = painted(rgb(205, 30, 40));
        Material trim = metal(Materials::gold());
        Material dark = metal(rgb(45, 45, 50));
        Material seat = plastic(rgb(62, 66, 76));
        Material bar = painted(Materials::yellow());
        Material wheel = plastic(rgb(30, 30, 30));

        b.addBox(translate(0, 0.25f, 0) * scale(1.34f, 0.14f, 2.3f), dark);             // chassis
        for (int i = 0; i < 4; ++i) {                                                   // road wheels on the rails
            float x = (i & 1) ? RAIL_HALF_GAUGE : -RAIL_HALF_GAUGE, z = (i & 2) ? 0.8f : -0.8f;
            b.addCylinder(translate(x, 0.1f, z) * rotateZ(PI * 0.5f) * scale(0.2f, 0.12f, 0.2f), wheel, 10, true);
            b.addCylinder(translate(x, -0.13f, z) * rotateZ(PI * 0.5f) * scale(0.14f, 0.1f, 0.14f), wheel, 8, true);
        }
        // tub: side walls, back
        for (int side = -1; side <= 1; side += 2) {
            b.addBox(translate(side * 0.68f, 0.66f, 0.05f) * scale(0.08f, 0.68f, 2.2f), body);
            const std::vector<vec3> rim = {vec3(side * 0.68f, 1.005f, -1.02f), vec3(side * 0.68f, 1.005f, 1.10f)};
            RideShapes::pipe(b, mat4(), rim, 0.048f, 0.0f, trim);
        }
        b.addBox(translate(0, 0.66f, 1.15f) * scale(1.44f, 0.68f, 0.08f), body);
        // front: rounded nose with a chrome strip and headlights on the first car, a plain wall on the others
        if (variant == 1) {
            auto nose = [](const vec3& p) {
                const float wall = roundBox(p, vec3(0, 0.655f, -1.095f), vec3(0.728f, 0.345f, 0.110f), 0.045f);
                const float front = ellipsoid(p, vec3(0, 0.56f, -1.10f), vec3(0.650f, 0.400f, 0.780f));
                return smoothUnion(wall, maxf(front, p.z + 1.04f), 0.070f);                                    // nothing grows into the leg room
            };
            RideShapes::solid(b, Axis(-0.76f).to(0.76f, 0.034f), Axis(0.12f).to(1.10f, 0.030f), Axis(-1.94f).to(-0.93f, 0.030f), nose, body);
            for (int side = -1; side <= 1; side += 2) {
                const vec3 lamp(side * 0.36f, 0.62f, -1.68f);
                b.addSphere(translate(lamp) * scale(0.25f, 0.25f, 0.22f), metal(rgb(205, 207, 212)), 20, 14);
                b.addSphere(translate(lamp + vec3(0, 0, -0.045f)) * scale(0.20f, 0.20f, 0.16f), emissive(rgb(255, 250, 220), 2.5f), 20, 14);
            }
        } else {
            b.addBox(translate(0, 0.66f, -1.09f) * scale(1.44f, 0.68f, 0.09f), body);
        }
        const std::vector<vec3> frontRim = {vec3(-0.68f, 1.005f, -1.02f), vec3(-0.68f, 1.005f, -1.095f), vec3(0.68f, 1.005f, -1.095f), vec3(0.68f, 1.005f, -1.02f)};
        const std::vector<vec3> backRim = {vec3(-0.68f, 1.005f, 1.10f), vec3(-0.68f, 1.005f, 1.15f), vec3(0.68f, 1.005f, 1.15f), vec3(0.68f, 1.005f, 1.10f)};
        RideShapes::pipe(b, mat4(), frontRim, 0.048f, 0.060f, trim);
        RideShapes::pipe(b, mat4(), backRim, 0.048f, 0.060f, trim);
        // two rows of two seats with rounded cushions; one lap bar for each row, hinged at the side walls
        for (int row = 0; row < 2; ++row) {
            const float z = row == 0 ? -0.45f : 0.55f;
            for (int side = -1; side <= 1; side += 2) {
                MeshBuilder one;
                const float x = side * 0.3f;
                auto cushion = [](const vec3& p) {
                    float d = roundBox(p, vec3(0, 0.515f, 0.0f), vec3(0.285f, 0.080f, 0.255f), 0.060f);
                    d = smoothUnion(d, roundBox(p, vec3(0, 0.86f, 0.295f), vec3(0.285f, 0.40f, 0.060f), 0.050f), 0.060f);
                    return smoothUnion(d, roundBox(p, vec3(0, 1.36f, 0.310f), vec3(0.150f, 0.140f, 0.050f), 0.045f), 0.040f);           // headrest
                };
                RideShapes::solid(one, Axis(-0.31f).to(0.31f, 0.028f), Axis(0.41f).to(1.53f, 0.028f), Axis(-0.28f).to(0.38f, 0.026f), cushion, seat);
                b.append(one, translate(x, 0, z));
                b.addSphere(translate(side * 0.60f, 0.62f, z + 0.05f) * scale(0.085f), dark, 12, 8);
            }
            const std::vector<vec3> lap = {vec3(-0.60f, 0.62f, z + 0.05f), vec3(-0.60f, 0.93f, z - 0.08f), vec3(-0.60f, BAR_Y, z + BAR_Z), vec3(0.60f, BAR_Y, z + BAR_Z),
                                           vec3(0.60f, 0.93f, z - 0.08f), vec3(0.60f, 0.62f, z + 0.05f)};
            RideShapes::pipe(b, mat4(), lap, BAR_RADIUS, 0.070f, bar);
        }
        if (variant == 0) m_carMesh.upload(b);
        else m_frontCarMesh.upload(b);
    }
}

bool RollerCoaster::inLift(float s) const {
    return m_track.forwardDistance(m_liftStartS, s) < m_track.forwardDistance(m_liftStartS, m_liftEndS);
}

void RollerCoaster::requestStart() {
    if (controller.state() == RideState::Stopped) {
        controller.setState(RideState::Starting);
        m_phase = PHASE_DISPATCH;
    }
}

// A real coaster cannot stop on the track: the train always completes its lap
// and is stopped by the brakes in the station.
void RollerCoaster::requestStop() {}

void RollerCoaster::step(float dt) {
    const float g = cfg.gravity;
    const float L = m_track.length();
    vec3 T = m_track.tangent(m_s);
    float gravityAccel = -g * T.y;                                  // component of g along the track
    float resistance = cfg.coasterFriction + cfg.coasterDrag * m_velocity * m_velocity;
    float travelled = m_track.forwardDistance(m_stopS, m_s);       // distance since leaving the station

    switch (controller.state()) {
    case RideState::Stopped:
        m_velocity = 0.0f;
        m_s = m_stopS;
        m_phase = PHASE_STATION;
        return;

    case RideState::Starting:
        if (inLift(m_s)) {
            // chain lift: constant speed, smoothly reached
            m_phase = PHASE_LIFT;
            float target = cfg.coasterLiftSpeed;
            float maxChange = 1.5f * dt;
            m_velocity += clampf(target - m_velocity, -maxChange, maxChange);
        } else if (travelled < m_track.forwardDistance(m_stopS, m_liftStartS)) {
            // station drive tyres: gentle acceleration
            m_phase = PHASE_DISPATCH;
            m_velocity = minf(m_velocity + cfg.coasterLaunchAccel * dt, STATION_SPEED);
        } else {
            controller.setState(RideState::Running);   // released at the top of the lift
        }
        break;

    case RideState::Running:
        m_phase = PHASE_FREE;
        m_velocity += (gravityAccel - resistance) * dt;   // dv/dt = -g T.y - friction - drag v^2
        m_velocity = maxf(m_velocity, 1.0f);              // booster tyres prevent roll-back
        if (travelled >= m_track.forwardDistance(m_stopS, m_brakeStartS)) controller.setState(RideState::Stopping);
        break;

    case RideState::Stopping: {
        m_phase = PHASE_BRAKES;
        float remaining = L - travelled;
        if (travelled < 1.0f) remaining = 0.0f;           // already past the stop point
        float vMax = std::sqrt(2.0f * cfg.coasterBrakeDecel * maxf(remaining, 0.0f));
        m_velocity += (gravityAccel - resistance) * dt;
        m_velocity = minf(m_velocity, vMax);
        m_velocity = maxf(m_velocity, minf(1.2f, vMax));
        if (remaining <= 0.02f || m_velocity * dt >= remaining) {
            m_s = m_stopS;
            m_velocity = 0.0f;
            controller.setState(RideState::Stopped);
            m_phase = PHASE_STATION;
            return;
        }
        break;
    }
    }
    m_s = wrapf(m_s + m_velocity * dt, L);   // ds/dt = v
}

void RollerCoaster::update(float dt) {
    const int substeps = 4;
    for (int i = 0; i < substeps; ++i) step(dt / substeps);
}

mat4 RollerCoaster::carMatrix(int car) const {
    return m_track.transform(m_s - car * m_carSpacing);
}

mat4 RollerCoaster::seatMatrix(int seat) const {
    int car = (seat / 4) % m_carCount;
    int row = (seat % 4) / 2;
    float x = (seat % 2 == 0) ? -0.3f : 0.3f;
    float z = row == 0 ? -0.4f : 0.6f;
    return carMatrix(car) * translate(x, EYE_Y, z);
}

RiderFit RollerCoaster::riderFit(int) const {
    RiderFit f(RiderPose::Relaxed, BAR_RADIUS, vec3(0.13f, BAR_Y - EYE_Y, BAR_Z - 0.05f), vec3(0, -1, 0));
    f.legs = true;                                              // low car: the knees are higher than the hips
    f.hip = 1.78f; f.knee = 1.58f; f.ankle = -0.20f;
    return f;
}

void RollerCoaster::draw(Renderer& r) const {
    for (int i = 0; i < m_carCount; ++i)
        r.draw(i == 0 ? m_frontCarMesh : m_carMesh, carMatrix(i));
}

const char* RollerCoaster::phaseName() const {
    switch (m_phase) {
    case PHASE_STATION:  return "IN STATION";
    case PHASE_DISPATCH: return "DISPATCH";
    case PHASE_LIFT:     return "CHAIN LIFT";
    case PHASE_FREE:     return "FREE RUN (GRAVITY)";
    case PHASE_BRAKES:   return "BRAKE RUN";
    }
    return "";
}

void RollerCoaster::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    out.push_back(PointLight(vec3(68.5f, 4.6f, -11.0f) + m_offset, vec3(1.0f, 0.92f, 0.8f), 5.0f * night, 13.0f));
    out.push_back(PointLight(vec3(68.5f, 4.6f, -2.0f) + m_offset, vec3(1.0f, 0.92f, 0.8f), 5.0f * night, 13.0f));
}
