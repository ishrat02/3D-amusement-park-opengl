#include "rides/ChairSwing.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;
using namespace sculpting;

namespace {
const float BAR_Y = 0.345f, BAR_Z = -0.230f, BAR_RADIUS = 0.016f;    // safety bar, seen from the seat
}

ChairSwing::ChairSwing(const vec3& base, StaticBatch& batch, CollisionWorld& collision)
    : Ride("CHAIR SWING", (int)cfg.priceSwing) {
    m_base = base;
    m_chairCount = (int)clampf(cfg.swingChairs, 4.0f, 32.0f);
    m_armRadius = clampf(cfg.swingArmRadius, 3.0f, 9.0f);
    m_chainLength = clampf(cfg.swingChainLength, 2.5f, 8.0f);
    m_topRestHeight = m_chainLength + 1.9f;     // chairs hang ~0.6 m above the floor at rest
    center = base;
    // just outside the fence gate (fence radius = arm + chain + 2.6 m)
    boardingPoint = base + vec3(0.0f, 0.0f, m_armRadius + m_chainLength + 3.6f);
    exitPoint = base + vec3(1.5f, 0.0f, m_armRadius + m_chainLength + 5.5f);
    buildStatic(batch, collision);
    buildMeshes();
}

void ChairSwing::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    // tower top: hidden in the finial at rest, still inside the sleeve when fully lifted
    float towerHeight = m_topRestHeight + clampf(cfg.swingLiftHeight, 0.0f, 2.8f) + 0.4f;
    Material tower = painted(rgb(240, 200, 60));
    Material stripe = painted(rgb(210, 40, 60));
    // circular base with a coloured ring
    float floorRadius = m_armRadius + m_chainLength + 2.0f;
    b.addCylinder(translate(m_base + vec3(0, 0.08f, 0)) * scale(floorRadius * 2.0f, 0.16f, floorRadius * 2.0f), concrete(rgb(175, 170, 165)), 48, true);
    b.addTorus(translate(m_base + vec3(0, 0.17f, 0)), painted(rgb(40, 110, 200)), floorRadius - 0.4f, 0.12f, 64, 6);
    // tower: column with stripes and a decorative crown
    b.addCylinder(translate(m_base + vec3(0, towerHeight * 0.5f, 0)) * scale(1.0f, towerHeight, 1.0f), tower, 20, true);
    for (int i = 1; i < 6; ++i)
        b.addCylinder(translate(m_base + vec3(0, i * towerHeight / 6.0f, 0)) * scale(1.08f, 0.25f, 1.08f), stripe, 20, true);
    b.addCylinder(translate(m_base + vec3(0, 0.6f, 0)) * scale(2.2f, 1.2f, 2.2f), stripe, 20, true);
    col.addCircle(m_base, 1.3f);
    // low fence around the swing area, open toward the boarding gate (+Z)
    Material fenceMat = metal(rgb(200, 200, 205));
    int posts = 40;
    float fr = floorRadius + 0.6f;
    for (int i = 0; i < posts; ++i) {
        float a0 = TWO_PI * i / posts, a1 = TWO_PI * (i + 1) / posts;
        vec3 p0 = m_base + vec3(std::cos(a0) * fr, 0, std::sin(a0) * fr);
        vec3 p1 = m_base + vec3(std::cos(a1) * fr, 0, std::sin(a1) * fr);
        float mid = (a0 + a1) * 0.5f;
        if (std::fabs(mid - PI * 0.5f) < 0.12f) continue;   // gate opening at +Z
        b.addTube(p0, p0 + vec3(0, 1.0f, 0), 0.04f, fenceMat, 6, false);
        b.addTube(p0 + vec3(0, 1.0f, 0), p1 + vec3(0, 1.0f, 0), 0.035f, fenceMat, 6, false);
        b.addTube(p0 + vec3(0, 0.5f, 0), p1 + vec3(0, 0.5f, 0), 0.03f, painted(rgb(40, 110, 200)), 6, false);
        col.addWall(p0, p1, 0.1f, 1.2f);
    }
}

void ChairSwing::buildMeshes() {
    // ---- rotating top (local origin = chain attachment plane, centre) ----
    {
        MeshBuilder b;
        float R = m_armRadius;
        Material canopyA = painted(rgb(210, 40, 60));
        Material canopyB = painted(rgb(250, 245, 235));
        Material gold = metal(Materials::gold());
        // striped canopy made of cone segments: alternate coloured wedges
        int wedges = 16;
        for (int i = 0; i < wedges; ++i) {
            float a0 = TWO_PI * i / wedges, a1 = TWO_PI * (i + 1) / wedges;
            Material m = (i % 2 == 0) ? canopyA : canopyB;
            vec3 apex(0, 2.6f, 0);
            vec3 e0(std::cos(a0) * (R + 0.9f), 0.5f, std::sin(a0) * (R + 0.9f));
            vec3 e1(std::cos(a1) * (R + 0.9f), 0.5f, std::sin(a1) * (R + 0.9f));
            vec3 n = normalize(cross(e1 - apex, e0 - apex));
            if (n.y < 0) n = -n;
            unsigned int i0 = b.addVertex(apex, n, m);
            unsigned int i1 = b.addVertex(e0, n, m);
            unsigned int i2 = b.addVertex(e1, n, m);
            b.addTriangle(i0, i1, i2);
            // skirt below the canopy edge
            vec3 d0 = e0 + vec3(0, -0.6f, 0), d1 = e1 + vec3(0, -0.6f, 0);
            vec3 sn = normalize(vec3(std::cos((a0 + a1) * 0.5f), 0, std::sin((a0 + a1) * 0.5f)));
            unsigned int s0 = b.addVertex(e0, sn, m), s1 = b.addVertex(e1, sn, m);
            unsigned int s2 = b.addVertex(d1, sn, m), s3 = b.addVertex(d0, sn, m);
            b.addTriangle(s0, s1, s2);
            b.addTriangle(s0, s2, s3);
        }
        // underside disc, sleeve around the tower, finial
        b.addDisc(translate(0, -0.1f, 0) * scale((R + 0.9f) * 2.0f, 1.0f, (R + 0.9f) * 2.0f), painted(rgb(240, 200, 60)), 32);
        b.addCylinder(translate(0, 0.6f, 0) * scale(1.5f, 1.8f, 1.5f), painted(rgb(40, 110, 200)), 20, true);
        b.addSphere(translate(0, 2.9f, 0) * scale(1.15f), gold, 12, 8);
        b.addCone(translate(0, 3.85f, 0) * scale(0.3f, 0.8f, 0.3f), gold, 10);
        // arms + attachment ring
        for (int i = 0; i < m_chairCount; ++i) {
            float a = TWO_PI * i / m_chairCount;
            b.addTube(vec3(0, 0.1f, 0), vec3(std::cos(a) * R, 0.0f, std::sin(a) * R), 0.06f, metal(steel()), 6, false);
        }
        b.addTorus(scale(1.0f), metal(steel()), R, 0.07f, 64, 6);
        // lamps on the canopy edge and on the seams of the cloth
        for (int i = 0; i < 48; ++i) {
            float a = TWO_PI * i / 48.0f;
            vec3 p(std::cos(a) * (R + 0.95f), -0.12f, std::sin(a) * (R + 0.95f));
            Props::led(b, p, 0.20f, Props::LED_CANOPY, i / 48.0f, 1.0f);
        }
        for (int i = 0; i < wedges; ++i)
            for (int k = 2; k < 10; ++k) {
                const float a = TWO_PI * i / wedges, t = k / 10.0f;
                Props::led(b, vec3(std::cos(a) * (R + 0.9f) * t, 2.62f - 2.1f * t, std::sin(a) * (R + 0.9f) * t), 0.17f, Props::LED_CANOPY, (float)i / wedges, t);
            }
        m_topMesh.upload(b);
    }
    // ---- chairs (local origin = chain anchor, chair hangs along -Y, faces -Z) ----
    const vec3 colors[4] = {rgb(220, 40, 50), rgb(40, 110, 210), rgb(245, 190, 40), rgb(60, 170, 90)};
    // shell of plastic: seat, back and two side cheeks (origin = middle of the seat)
    auto shell = [](const vec3& p) {
        const vec3 q(std::fabs(p.x), p.y, p.z);
        float d = roundBox(p, vec3(0, -0.004f, 0.020f), vec3(0.290f, 0.038f, 0.285f), 0.034f);
        d = smoothUnion(d, roundBox(p, vec3(0, 0.330f, 0.288f), vec3(0.285f, 0.350f, 0.032f), 0.030f), 0.050f);
        d = smoothUnion(d, roundBox(q, vec3(0.278f, 0.085f, 0.020f), vec3(0.020f, 0.110f, 0.270f), 0.018f), 0.030f);
        return smoothUnion(d, limb(q, vec3(0.278f, 0.215f, 0.260f), vec3(0.278f, 0.190f, -0.215f), 0.028f, 0.026f), 0.020f);      // armrest
    };
    for (int c = 0; c < 4; ++c) {
        MeshBuilder b, chair;
        const float L = m_chainLength;
        const Material chain = metal(rgb(185, 185, 190)), steelBar = metal(rgb(205, 207, 212)), dark = metal(rgb(70, 74, 82));
        RideShapes::solid(chair, Axis(-0.33f).to(0.33f, 0.020f), Axis(-0.06f).to(0.70f, 0.020f), Axis(-0.29f).to(0.34f, 0.020f), shell, plastic(colors[c]));
        for (int side = -1; side <= 1; side += 2) {
            // two chains on each side, in front and at the back
            chair.addTube(vec3(side * 0.25f, L, 0), vec3(side * 0.312f, 0.17f, -0.02f), 0.012f, chain, 8, false);
            chair.addTube(vec3(side * 0.25f, L, 0), vec3(side * 0.300f, 0.60f, 0.300f), 0.012f, chain, 8, false);
            chair.addSphere(translate(side * 0.306f, 0.17f, -0.02f) * scale(0.050f), dark, 12, 8);
            chair.addSphere(translate(side * 0.288f, 0.60f, 0.300f) * scale(0.050f), dark, 12, 8);
            chair.addSphere(translate(side * 0.278f, 0.215f, 0.070f) * scale(0.064f), dark, 12, 8);          // joint of the safety bar
        }
        // safety bar in front of the belly, footrest below the soles with its arms outside of the feet
        const std::vector<vec3> bar = {vec3(-0.278f, 0.215f, 0.070f), vec3(-0.278f, 0.375f, -0.050f), vec3(-0.278f, BAR_Y, BAR_Z), vec3(0.278f, BAR_Y, BAR_Z),
                                       vec3(0.278f, 0.375f, -0.050f), vec3(0.278f, 0.215f, 0.070f)};
        const std::vector<vec3> rest = {vec3(-0.250f, -0.02f, -0.130f), vec3(-0.250f, -0.388f, -0.370f), vec3(0.250f, -0.388f, -0.370f), vec3(0.250f, -0.02f, -0.130f)};
        RideShapes::pipe(chair, mat4(), bar, BAR_RADIUS, 0.060f, steelBar);
        RideShapes::pipe(chair, mat4(), rest, 0.016f, 0.060f, steelBar);
        b.append(chair, translate(0, -L, 0));
        m_chairMeshes[c].upload(b);
    }
}

RiderFit ChairSwing::riderFit(int) const { return RiderFit(RiderPose::Relaxed, BAR_RADIUS, vec3(0.135f, BAR_Y - 0.82f, BAR_Z - 0.08f), vec3(0, -1, 0)); }

void ChairSwing::update(float dt) {
    m_time += dt;
    controller.setDurations(cfg.swingStartTime, cfg.swingStopTime, cfg.rideRunTime);
    controller.update(dt);
    float power = controller.power();

    // rotation speed follows the power envelope
    float omegaMax = cfg.swingMaxRPM * TWO_PI / 60.0f;
    m_omega = omegaMax * power;
    m_phi = wrapf(m_phi + m_omega * dt, TWO_PI);

    // equilibrium swing-out angle: tan(theta) = omega^2 (R + L sin theta) / g
    float thetaEq = m_theta;
    for (int i = 0; i < 8; ++i)
        thetaEq = std::atan(m_omega * m_omega * (m_armRadius + m_chainLength * std::sin(thetaEq)) / cfg.gravity);
    // chains lag behind like a damped pendulum
    float k = cfg.gravity / m_chainLength, c = 1.1f;
    m_thetaVel += (-k * (m_theta - thetaEq) - c * m_thetaVel) * dt;
    m_theta += m_thetaVel * dt;

    // the top rises while running and wobbles (tilts) slightly
    m_lift = clampf(cfg.swingLiftHeight, 0.0f, 2.8f) * smoothstep01(power);
    m_tilt = radians(cfg.swingTiltDegrees) * power;
}

mat4 ChairSwing::topMatrix() const {
    float wobbleAxis = m_time * 0.35f;
    vec3 axis(std::cos(wobbleAxis), 0.0f, std::sin(wobbleAxis));
    return translate(m_base + vec3(0, m_topRestHeight + m_lift, 0))   // lift up the tower
         * rotate(m_tilt, axis)                                        // tilt (wave motion)
         * rotateY(m_phi);                                             // rotation
}

mat4 ChairSwing::chairMatrix(int i) const {
    float a = TWO_PI * i / m_chairCount;
    // Ry(-a) maps the local +X axis onto the arm direction (cos a, 0, sin a)
    return topMatrix() * rotateY(-a) * translate(m_armRadius, 0.0f, 0.0f) * rotateZ(m_theta);
}

mat4 ChairSwing::seatMatrix(int seat) const {
    return chairMatrix(seat % m_chairCount) * translate(0.0f, -m_chainLength + 0.82f, 0.08f);
}

void ChairSwing::draw(Renderer& r) const {
    r.setSnow(true);
    r.draw(m_topMesh, topMatrix());
    r.setSnow(false);
    for (int i = 0; i < m_chairCount; ++i) r.draw(m_chairMeshes[i % 4], chairMatrix(i));
}

void ChairSwing::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    vec3 p = transformPoint(topMatrix(), vec3(0, -1.0f, 0));
    out.push_back(PointLight(p, vec3(1.0f, 0.6f, 0.75f), 6.0f * night, 18.0f));
}
