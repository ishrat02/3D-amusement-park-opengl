#include "rides/FerrisWheel.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;

namespace {
const float RIM_HALF_WIDTH = 1.25f;   // distance of each rim from the wheel centre plane
const float CABIN_HANG = 3.275f;      // pivot -> cabin floor bottom
const float GROUND_CLEARANCE = 1.33f; // cabin floor height at the bottom position
}

FerrisWheel::FerrisWheel(const vec3& base, StaticBatch& batch, CollisionWorld& collision)
    : Ride("FERRIS WHEEL", (int)cfg.priceFerris) {
    m_base = base;
    m_radius = clampf(cfg.ferrisRadius, 6.0f, 30.0f);
    m_cabinCount = (int)clampf(cfg.ferrisCabins, 4.0f, 32.0f);
    m_hub = base + vec3(0.0f, m_radius + CABIN_HANG + GROUND_CLEARANCE, 0.0f);
    m_sway.assign(m_cabinCount, 0.0f);
    m_swayVel.assign(m_cabinCount, 0.0f);

    center = base;
    boardingPoint = base + vec3(0.0f, 0.0f, 7.2f);
    exitPoint = base + vec3(2.5f, 0.0f, 9.0f);

    buildStatic(batch, collision);
    buildWheelMesh();
    buildCabinMeshes();
}

void FerrisWheel::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    Material frame = painted(rgb(235, 235, 240));
    Material steelMat = metal(steel());
    Material slab = concrete(concreteGray());

    b.addBlock(m_base + vec3(0, 0.1f, 0), vec3(22.0f, 0.2f, 13.0f), slab);

    // two A-frame supports (front and back of the wheel)
    float spread = m_radius * 0.52f;
    for (int side = -1; side <= 1; side += 2) {
        vec3 top = m_hub + vec3(0, 0, side * 1.9f);
        vec3 left = m_base + vec3(-spread, 0.2f, side * 4.4f);
        vec3 right = m_base + vec3(spread, 0.2f, side * 4.4f);
        b.addTube(left, top, 0.32f, frame, 12, true);
        b.addTube(right, top, 0.32f, frame, 12, true);
        b.addBlock(left + vec3(0, 0.15f, 0), vec3(1.4f, 0.3f, 1.4f), slab);
        b.addBlock(right + vec3(0, 0.15f, 0), vec3(1.4f, 0.3f, 1.4f), slab);
        const float levels[3] = {0.25f, 0.5f, 0.75f};
        for (int i = 0; i < 3; ++i)
            b.addTube(mix(left, top, levels[i]), mix(right, top, levels[i]), 0.14f, frame, 8, false);
        b.addTube(mix(left, top, 0.25f), mix(right, top, 0.5f), 0.1f, frame, 6, false);
        b.addTube(mix(right, top, 0.25f), mix(left, top, 0.5f), 0.1f, frame, 6, false);
        col.addCircle(vec3(left.x, 0, left.z), 0.7f);
        col.addCircle(vec3(right.x, 0, right.z), 0.7f);
        // bearing housing
        b.addCylinder(translate(m_hub + vec3(0, 0, side * 1.95f)) * rotateX(PI * 0.5f) * scale(1.1f, 0.5f, 1.1f), steelMat, 16, true);
    }
    // main axle
    b.addTube(m_hub + vec3(0, 0, -2.3f), m_hub + vec3(0, 0, 2.3f), 0.3f, steelMat, 16, true);

    // the player cannot walk through the turning cabins
    col.addBox(m_base.x - 7.5f, m_base.z - 1.2f, m_base.x + 7.5f, m_base.z + 1.15f);

    // boarding platform + stairs (walkable)
    float px = m_base.x, pz = m_base.z;
    b.addBlock(vec3(px, 0.65f, pz + 3.1f), vec3(6.5f, 1.3f, 3.8f), concrete(rgb(150, 140, 130)));
    b.addBlock(vec3(px, 1.32f, pz + 3.1f), vec3(6.6f, 0.04f, 3.9f), planks(rgb(140, 95, 60)));
    col.addPlatform(px - 3.25f, pz + 1.2f, px + 3.25f, pz + 5.0f, 1.32f);
    for (int k = 0; k < 4; ++k) {
        float h = 1.32f * (1.0f - (float)(k + 1) / 5.0f);
        float z0 = pz + 5.0f + k * 0.65f;
        b.addBlock(vec3(px, h * 0.5f, z0 + 0.325f), vec3(3.0f, h, 0.65f), concrete(rgb(160, 150, 140)));
        col.addPlatform(px - 1.5f, z0, px + 1.5f, z0 + 0.65f, h);
    }
    Material rail = metal(rgb(200, 200, 205));
    for (int side = -1; side <= 1; side += 2) {
        vec3 a = vec3(px + side * 3.2f, 2.3f, pz + 1.4f);
        vec3 c = vec3(px + side * 3.2f, 2.3f, pz + 4.9f);
        b.addTube(a, c, 0.04f, rail, 6, true);
        for (int i = 0; i <= 3; ++i) {
            vec3 p = mix(a, c, i / 3.0f);
            b.addTube(p, vec3(p.x, 1.32f, p.z), 0.035f, rail, 6, false);
        }
    }
}

void FerrisWheel::buildWheelMesh() {
    MeshBuilder b;
    const float R = m_radius;
    Material rimMat = metal(rgb(240, 240, 245));
    Material spokeMat = painted(rgb(235, 235, 240));
    // Shiny, low-polygon hub: the best object to compare Gouraud and Phong shading
    Material hubMat(rgb(200, 30, 40), 0.30f, 0.75f, 1.0f, 90.0f);

    for (int side = -1; side <= 1; side += 2) {
        float z = side * RIM_HALF_WIDTH;
        b.addTorus(translate(0, 0, z) * rotateX(PI * 0.5f), rimMat, R, 0.16f, 96, 8);
        b.addTorus(translate(0, 0, z * 0.8f) * rotateX(PI * 0.5f), rimMat, R * 0.5f, 0.1f, 64, 6);
        int spokes = m_cabinCount * 2;
        for (int k = 0; k < spokes; ++k) {
            float a = TWO_PI * (float)k / (float)spokes;
            float an = TWO_PI * (float)(k + 1) / (float)spokes;
            vec3 inner(std::cos(a) * 1.2f, std::sin(a) * 1.2f, z * 0.6f);
            vec3 rim(std::cos(a) * R, std::sin(a) * R, z);
            b.addTube(inner, rim, 0.07f, spokeMat, 6, false);
            for (int i = 1; i < 12; ++i) {                   // lamps along the spoke
                const float t = i / 12.0f;
                const vec3 p = mix(inner, rim, t) + vec3(0, 0, side * 0.10f);
                Props::led(b, p, 0.21f, Props::LED_WHEEL, (float)k / spokes, std::sqrt(p.x * p.x + p.y * p.y) / R);
            }
            // zig-zag truss between inner ring and rim
            vec3 mid(std::cos(a) * R * 0.5f, std::sin(a) * R * 0.5f, z * 0.8f);
            vec3 rimNext(std::cos(an) * R, std::sin(an) * R, z);
            b.addTube(mid, rimNext, 0.045f, spokeMat, 5, false);
        }
        // lamps along the rim
        int bulbs = 72;
        for (int k = 0; k < bulbs; ++k) {
            float a = TWO_PI * (float)k / (float)bulbs;
            Props::led(b, vec3(std::cos(a) * R, std::sin(a) * R, z + side * 0.2f), 0.25f, Props::LED_WHEEL, (float)k / bulbs, 1.0f);
        }
    }
    // cross bars where the cabins hang
    for (int i = 0; i < m_cabinCount; ++i) {
        float a = TWO_PI * (float)i / (float)m_cabinCount;
        vec3 p(std::cos(a) * R, std::sin(a) * R, 0);
        b.addTube(p + vec3(0, 0, -RIM_HALF_WIDTH - 0.1f), p + vec3(0, 0, RIM_HALF_WIDTH + 0.1f), 0.1f, rimMat, 8, true);
    }
    // hub (sphere + caps)
    b.addSphere(scale(2.6f, 2.6f, 2.9f), hubMat, 14, 9);
    for (int side = -1; side <= 1; side += 2)
        b.addCylinder(translate(0, 0, side * 1.45f) * rotateX(PI * 0.5f) * scale(1.5f, 0.25f, 1.5f), metal(Materials::gold()), 16, true);
    m_wheelMesh.upload(b);
}

void FerrisWheel::buildCabinMeshes() {
    const vec3 colors[6] = {rgb(215, 40, 45), rgb(245, 195, 35), rgb(40, 110, 215),
                            rgb(50, 170, 80), rgb(245, 130, 30), rgb(140, 70, 190)};
    for (int c = 0; c < 6; ++c) {
        MeshBuilder b;
        Material body = painted(colors[c]);
        Material dark = metal(rgb(60, 62, 66));
        Material chrome = metal(rgb(215, 215, 220));
        // hanger + collar around the cross bar
        b.addCylinder(rotateX(PI * 0.5f) * scale(0.32f, 2.0f, 0.32f), dark, 10, true);
        b.addTube(vec3(0, 0, 0), vec3(0, -0.55f, 0), 0.08f, dark, 8, false);
        // roof: slab + dome + finial
        b.addBox(translate(0, -1.0f, 0) * scale(2.15f, 0.12f, 2.15f), body);
        b.addHemisphere(translate(0, -0.95f, 0) * scale(2.0f, 0.9f, 2.0f), body, 14, 5);
        // floor
        b.addBox(translate(0, -3.2f, 0) * scale(2.0f, 0.15f, 2.0f), dark);
        // corner posts
        for (int i = 0; i < 4; ++i) {
            float x = (i & 1) ? 0.94f : -0.94f, z = (i & 2) ? 0.94f : -0.94f;
            b.addTube(vec3(x, -3.13f, z), vec3(x, -1.0f, z), 0.045f, chrome, 6, false);
        }
        // lower walls: back, left, right
        b.addBox(translate(0, -2.62f, -0.97f) * scale(1.94f, 1.0f, 0.06f), body);
        b.addBox(translate(-0.97f, -2.62f, 0) * scale(0.06f, 1.0f, 1.94f), body);
        b.addBox(translate(0.97f, -2.62f, 0) * scale(0.06f, 1.0f, 1.94f), body);
        // front: fixed half + door (darker) with handle
        b.addBox(translate(-0.485f, -2.62f, 0.97f) * scale(0.97f, 1.0f, 0.06f), body);
        b.addBox(translate(0.485f, -2.62f, 0.985f) * scale(0.95f, 0.98f, 0.05f), painted(colors[c] * 0.75f));
        b.addTube(vec3(0.15f, -2.45f, 1.04f), vec3(0.15f, -2.25f, 1.04f), 0.025f, chrome, 6, true);
        // rail around the window opening
        b.addTube(vec3(-0.97f, -2.1f, 0.97f), vec3(0.97f, -2.1f, 0.97f), 0.035f, chrome, 6, false);
        b.addTube(vec3(-0.97f, -2.1f, -0.97f), vec3(0.97f, -2.1f, -0.97f), 0.035f, chrome, 6, false);
        b.addTube(vec3(-0.97f, -2.1f, -0.97f), vec3(-0.97f, -2.1f, 0.97f), 0.035f, chrome, 6, false);
        b.addTube(vec3(0.97f, -2.1f, -0.97f), vec3(0.97f, -2.1f, 0.97f), 0.035f, chrome, 6, false);
        // two benches facing each other
        Material seat = plastic(rgb(240, 235, 225));
        for (int s = -1; s <= 1; s += 2) {
            b.addBox(translate(0, -2.75f, s * 0.62f) * scale(1.7f, 0.1f, 0.5f), seat);
            b.addBox(translate(0, -2.45f, s * 0.86f) * scale(1.7f, 0.55f, 0.08f), seat);
            b.addBox(translate(0, -2.95f, s * 0.62f) * scale(1.6f, 0.4f, 0.4f), dark);
        }
        // interior lamp
        b.addSphere(translate(0, -1.15f, 0) * scale(0.22f), emissive(rgb(255, 235, 190), 2.0f), 8, 6);
        m_cabinMeshes[c].upload(b);
    }
}

void FerrisWheel::update(float dt) {
    m_time += dt;
    controller.setDurations(cfg.ferrisStartTime, cfg.ferrisStopTime, cfg.rideRunTime);
    controller.update(dt);

    // angular velocity follows the smooth power envelope
    float omega = radians(cfg.ferrisMaxSpeed) * controller.power();
    float alpha = dt > 0.0f ? (omega - m_omega) / dt : 0.0f;
    m_alpha = expApproach(m_alpha, alpha, 10.0f, dt);
    m_omega = omega;
    m_angle = wrapf(m_angle + m_omega * dt, TWO_PI);   // theta += omega * dt

    // cabin pendulum sway driven by the pivot's horizontal acceleration
    const float g = cfg.gravity;
    const float stiffness = g / 2.2f, damping = 0.9f;
    for (int i = 0; i < m_cabinCount; ++i) {
        float phi = m_angle + TWO_PI * (float)i / (float)m_cabinCount;
        float ax = m_alpha * m_radius * (-std::sin(phi)) - m_omega * m_omega * m_radius * std::cos(phi);
        float target = -std::atan(ax / g) + 0.008f * std::sin(m_time * 0.7f + i * 1.3f);
        m_swayVel[i] += (-stiffness * (m_sway[i] - target) - damping * m_swayVel[i]) * dt;
        m_sway[i] += m_swayVel[i] * dt;
    }
}

mat4 FerrisWheel::cabinMatrix(int i) const {
    float a = TWO_PI * (float)i / (float)m_cabinCount;
    return translate(m_hub)                                           // hub position in the world
         * rotateZ(m_angle)                                           // wheel rotation
         * translate(m_radius * std::cos(a), m_radius * std::sin(a), 0.0f) // out along spoke i
         * rotateZ(-m_angle)                                          // undo rotation -> upright
         * rotateZ(m_sway[i]);                                        // small pendulum swing
}

mat4 FerrisWheel::seatMatrix(int seat) const {
    int i = ((seat % m_cabinCount) + m_cabinCount) % m_cabinCount;
    // eye of a passenger sitting on the back bench, looking out of the front (+Z)
    return cabinMatrix(i) * translate(0.0f, -1.95f, -0.5f) * rotateY(PI);
}

std::vector<mat4> FerrisWheel::companionSeats(int) const {
    return std::vector<mat4>(1, translate(0.46f, 0.0f, -1.0f) * rotateY(PI));   // opposite bench, not exactly face to face: room for the feet
}

void FerrisWheel::selectCabin(int delta) {
    selectedCabin = ((selectedCabin + delta) % m_cabinCount + m_cabinCount) % m_cabinCount;
}

void FerrisWheel::draw(Renderer& r) const {
    r.draw(m_wheelMesh, translate(m_hub) * rotateZ(m_angle));
    float pulse = 0.5f + 0.5f * std::sin(m_time * 6.0f);
    for (int i = 0; i < m_cabinCount; ++i) {
        vec3 highlight(0.0f);
        if (showSelection && i == selectedCabin) highlight = vec3(0.35f, 0.30f, 0.05f) * (0.4f + 0.6f * pulse);
        r.draw(m_cabinMeshes[i % 6], cabinMatrix(i), highlight);
    }
}

void FerrisWheel::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    float h = m_time * 0.4f;
    vec3 hue(0.6f + 0.4f * std::sin(h), 0.6f + 0.4f * std::sin(h + 2.1f), 0.6f + 0.4f * std::sin(h + 4.2f));
    out.push_back(PointLight(m_hub + vec3(0, 0, 3.0f), hue, 6.0f * night, 24.0f));
    out.push_back(PointLight(m_base + vec3(0, 4.0f, 5.5f), vec3(1.0f, 0.85f, 0.6f), 4.0f * night, 10.0f));
}
