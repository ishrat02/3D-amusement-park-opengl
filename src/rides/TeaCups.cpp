#include "rides/TeaCups.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/StaticBatch.h"

using namespace Materials;

namespace {
const float R1 = 2.95f, R2 = 1.27f;                        // axis -> turntable -> cup
const float PLATFORM = 5.50f, TABLE = 2.33f, FENCE = 6.05f;
const float PLATFORM_Y = 0.24f, TABLE_Y = 0.33f;
const float WHEEL_Y = 0.94f, WHEEL_R = 0.215f, RIM = 0.018f;
const float SEAT_R = 0.57f, SEAT_Y = 0.64f, FOOT_Y = 0.22f;

Material porcelain(const vec3& c) { return Material(c, 0.38f, 0.78f, 0.80f, 110.0f); }

// Flower with five petals painted on a curved wall; M: origin on the surface, +Y = outwards
void flower(MeshBuilder& b, const mat4& M, float size, const vec3& petals) {
    for (int i = 0; i < 5; ++i) {
        const float a = TWO_PI * i / 5.0f;
        b.addSphere(M * rotateY(a) * translate(0.52f * size, 0, 0) * scale(0.70f * size, 0.10f * size, 0.52f * size), porcelain(petals), 12, 6);
    }
    b.addSphere(M * scale(0.46f * size, 0.20f * size, 0.46f * size), porcelain(rgb(250, 200, 60)), 12, 6);
}
}

TeaCups::TeaCups(const vec3& base, StaticBatch& batch, CollisionWorld& collision) : Ride("TEA CUPS", (int)cfg.priceTeaCups) {
    m_base = base;
    center = base;
    boardingPoint = base + vec3(0.0f, 0.0f, -FENCE - 0.3f);
    exitPoint = base + vec3(0.8f, 0.0f, -FENCE - 1.1f);
    for (int i = 0; i < CUPS; ++i) { m_a3[i] = 1.7f * i; m_w3[i] = 0.0f; }
    buildStatic(batch, collision);
    buildMeshes();
}

void TeaCups::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    std::vector<vec2> slab = {vec2(FENCE + 0.25f, 0.0f), vec2(FENCE + 0.25f, 0.09f), vec2(PLATFORM + 0.03f, 0.10f), vec2(PLATFORM + 0.03f, 0.0f)};
    RideShapes::lathe(b, translate(m_base), slab, concrete(rgb(200, 190, 184)), 64);
    RideShapes::roundFence(b, col, m_base, FENCE, -PI * 0.5f, rgb(226, 110, 160));
    col.addCircle(m_base, PLATFORM, 4.0f);
}

void TeaCups::buildMeshes() {
    const Material gilt = metal(gold());
    {   // big platform with the tea pot in the middle
        MeshBuilder b;
        std::vector<vec2> deck = {vec2(PLATFORM, 0.06f), vec2(PLATFORM, PLATFORM_Y - 0.04f), vec2(PLATFORM - 0.05f, PLATFORM_Y), vec2(0.0f, PLATFORM_Y)};
        Material fields[2] = {painted(rgb(250, 238, 226)), painted(rgb(246, 206, 218))};
        RideShapes::lathe(b, mat4(), deck, fields, 2, 48);
        b.addTorus(translate(0, PLATFORM_Y - 0.03f, 0), gilt, PLATFORM, 0.035f, 72, 6);
        for (int i = 0; i < 36; ++i) {
            const float a = TWO_PI * i / 36.0f;
            b.addSphere(translate(std::cos(a) * (PLATFORM + 0.02f), 0.14f, std::sin(a) * (PLATFORM + 0.02f)) * scale(0.08f), emissive(i % 2 ? rgb(255, 230, 170) : rgb(255, 150, 200), 2.2f), 6, 4);
        }
        const vec3 rose = rgb(226, 110, 160), sky = rgb(96, 164, 216);
        std::vector<vec2> column = {vec2(0.50f, PLATFORM_Y), vec2(0.42f, 0.42f), vec2(0.20f, 0.62f), vec2(0.17f, 1.60f), vec2(0.26f, 1.85f), vec2(0.62f, 1.98f), vec2(0.64f, 2.03f), vec2(0.0f, 2.03f)};
        RideShapes::lathe(b, mat4(), column, porcelain(rgb(250, 246, 240)), 32);
        b.addTorus(translate(0, 2.018f, 0), gilt, 0.63f, 0.022f, 32, 6);
        std::vector<vec2> pot = {vec2(0.40f, 2.03f), vec2(0.44f, 2.09f)};
        for (int i = 0; i <= 16; ++i) { const float t = PI * (0.16f + 0.72f * i / 16.0f); pot.push_back(vec2(0.86f * std::sin(t), 2.66f - 0.66f * std::cos(t))); }
        RideShapes::lathe(b, mat4(), pot, porcelain(rgb(252, 248, 240)), 40);
        std::vector<vec2> lid = {vec2(0.36f, 3.265f), vec2(0.38f, 3.30f), vec2(0.30f, 3.39f), vec2(0.14f, 3.46f), vec2(0.05f, 3.48f), vec2(0.05f, 3.52f)};
        RideShapes::lathe(b, mat4(), lid, porcelain(rose), 32);
        b.addSphere(translate(0, 3.58f, 0) * scale(0.17f), gilt, 14, 10);
        b.addTorus(translate(0, 3.275f, 0), gilt, 0.37f, 0.020f, 32, 6);
        b.addTorus(translate(0, 2.66f, 0), porcelain(sky), 0.855f, 0.028f, 48, 8);
        // spout and handle follow curves
        auto tube = [&](const vec3* p, int n, float r0, float r1, const Material& m) {
            const int STEPS = 18;
            auto at = [&](float t) {                         // Bezier curve (de Casteljau)
                vec3 q[4] = {p[0], p[1], p[2], p[3]};
                for (int k = n - 1; k > 0; --k) for (int i = 0; i < k; ++i) q[i] = mix(q[i], q[i + 1], t);
                return q[0];
            };
            for (int i = 0; i < STEPS; ++i) {
                const float t0 = (float)i / STEPS, t1 = (float)(i + 1) / STEPS, r = lerpf(r0, r1, t0);
                b.addTube(at(t0), at(t1), r, m, 14, false);
                b.addSphere(translate(at(t1)) * scale(2.0f * lerpf(r0, r1, t1)), m, 14, 8);
            }
        };
        const vec3 spout[4] = {vec3(0.70f, 2.45f, 0), vec3(1.18f, 2.45f, 0), vec3(1.00f, 3.00f, 0), vec3(1.42f, 3.16f, 0)};
        const vec3 handle[4] = {vec3(-0.70f, 3.02f, 0), vec3(-1.55f, 3.36f, 0), vec3(-1.45f, 2.20f, 0), vec3(-0.76f, 2.36f, 0)};
        tube(spout, 4, 0.165f, 0.070f, porcelain(rgb(252, 248, 240)));
        tube(handle, 4, 0.065f, 0.065f, porcelain(rose));
        for (int i = 0; i < 6; ++i) {
            const float a = TWO_PI * (i + 0.5f) / 6.0f;
            flower(b, rotateY(-a) * translate(0.835f, 2.48f, 0) * rotateZ(-PI * 0.5f - 0.22f), 0.20f, i % 2 ? rose : sky);
        }
        m_platform.upload(b);
    }
    {   // turntable
        MeshBuilder b;
        std::vector<vec2> disc = {vec2(TABLE, PLATFORM_Y + 0.01f), vec2(TABLE, TABLE_Y - 0.02f), vec2(TABLE - 0.03f, TABLE_Y), vec2(0.0f, TABLE_Y)};
        Material fields[2] = {painted(rgb(142, 200, 214)), painted(rgb(250, 246, 236))};
        RideShapes::lathe(b, mat4(), disc, fields, 2, 24);
        b.addTorus(translate(0, TABLE_Y - 0.01f, 0), gilt, TABLE, 0.022f, 56, 6);
        std::vector<vec2> hub = {vec2(0.26f, TABLE_Y), vec2(0.20f, 0.52f), vec2(0.07f, 0.66f), vec2(0.0f, 0.68f)};
        RideShapes::lathe(b, mat4(), hub, gilt, 20);
        m_table.upload(b);
    }
    const vec3 colors[COLORS] = {rgb(232, 92, 120), rgb(88, 158, 214), rgb(246, 190, 70), rgb(116, 188, 132), rgb(168, 120, 204)};
    for (int c = 0; c < COLORS; ++c) {                      // cup on a saucer, origin on the turntable
        MeshBuilder b;
        const Material white = porcelain(rgb(252, 249, 242)), color = porcelain(colors[c]);
        std::vector<vec2> saucer = {vec2(0.50f, 0.01f), vec2(0.80f, 0.03f), vec2(1.05f, 0.10f), vec2(1.06f, 0.125f), vec2(0.80f, 0.065f), vec2(0.48f, 0.05f)};
        RideShapes::lathe(b, mat4(), saucer, white, 48);
        b.addTorus(translate(0, 0.115f, 0), color, 1.05f, 0.022f, 48, 6);
        std::vector<vec2> outside = {vec2(0.46f, 0.05f), vec2(0.50f, 0.12f), vec2(0.66f, 0.20f), vec2(0.80f, 0.34f), vec2(0.89f, 0.54f), vec2(0.93f, 0.76f)};
        std::vector<vec2> band = {vec2(0.93f, 0.76f), vec2(0.955f, 0.92f), vec2(0.965f, 0.97f), vec2(0.950f, 0.99f), vec2(0.915f, 0.97f), vec2(0.900f, 0.90f), vec2(0.875f, 0.72f)};
        std::vector<vec2> inside = {vec2(0.875f, 0.72f), vec2(0.855f, SEAT_Y + 0.03f), vec2(0.82f, SEAT_Y), vec2(0.42f, SEAT_Y), vec2(0.39f, SEAT_Y - 0.03f), vec2(0.39f, FOOT_Y), vec2(0.0f, FOOT_Y)};
        RideShapes::lathe(b, mat4(), outside, white, 48);
        RideShapes::lathe(b, mat4(), band, color, 48);
        RideShapes::lathe(b, mat4(), inside, porcelain(mix(colors[c], vec3(1.0f), 0.55f)), 48);
        b.addTorus(translate(0, 0.985f, 0), gilt, 0.945f, 0.014f, 48, 6);
        for (int i = 0; i < 7; ++i) {
            const float a = TWO_PI * (i + 0.8f) / 8.0f;
            flower(b, rotateY(-a) * translate(0.862f, 0.48f, 0) * rotateZ(-PI * 0.5f + 0.42f), 0.115f, colors[(c + i % 2) % COLORS]);
        }
        // handle: an ear at one side
        for (int i = 0; i < 14; ++i) {
            auto at = [](float t) { const float a = lerpf(1.25f, -1.45f, t); return vec3(0.90f + 0.30f * std::cos(a), 0.62f + 0.235f * std::sin(a), 0.0f); };
            b.addTube(at(i / 14.0f), at((i + 1) / 14.0f), 0.045f, color, 12, false);
            b.addSphere(translate(at((i + 1) / 14.0f)) * scale(0.09f), color, 12, 6);
        }
        // the wheel in the middle that everybody pulls
        b.addTube(vec3(0, FOOT_Y, 0), vec3(0, 0.92f, 0), 0.040f, gilt, 12, false);
        b.addTorus(translate(0, WHEEL_Y, 0), gilt, WHEEL_R, RIM, 40, 8);
        b.addCylinder(translate(0, WHEEL_Y - 0.01f, 0) * scale(0.24f, 0.022f, 0.24f), white, 28, true);
        for (int i = 0; i < 4; ++i)                                                       // spokes; the fingers need the gaps
            b.addTube(vec3(0, WHEEL_Y - 0.01f, 0), vec3(std::cos(i * PI * 0.5f), 0, std::sin(i * PI * 0.5f)) * WHEEL_R + vec3(0, WHEEL_Y, 0), 0.013f, gilt, 10, false);
        b.addSphere(translate(0, 0.95f, 0) * scale(0.11f, 0.05f, 0.11f), color, 14, 6);
        m_cups[c].upload(b);
    }
}

void TeaCups::update(float dt) {
    m_time += dt;
    controller.setDurations(5.0f, 6.0f, cfg.rideRunTime);
    controller.update(dt);
    const float power = controller.power();
    m_w1 = cfg.teaCupsRPM * TWO_PI / 60.0f * power;
    m_a1 = wrapf(m_a1 + m_w1 * dt, TWO_PI);
    m_a2 = wrapf(m_a2 - 2.1f * m_w1 * dt, TWO_PI);
    for (int i = 0; i < CUPS; ++i) {
        float torque;                                       // of the hands, already divided by the inertia
        if (i == m_player) torque = 3.4f * -m_side * maxf(power, 0.35f);
        else torque = power * (i % 2 ? 1.0f : -1.0f) * (0.9f + 0.6f * std::sin(0.5f * m_time + 2.4f * i));
        m_w3[i] += (torque - 0.75f * m_w3[i]) * dt;
        m_a3[i] = wrapf(m_a3[i] + m_w3[i] * dt, TWO_PI);
    }
}

float TeaCups::speedValue() const {
    if (m_player >= 0) return std::fabs(m_w3[m_player]) * 60.0f / TWO_PI;
    return m_w1 * 60.0f / TWO_PI;
}

mat4 TeaCups::tableMatrix(int table) const {
    return translate(m_base) * rotateY(m_a1 + table * TWO_PI / TABLES) * translate(R1, 0.0f, 0.0f) * rotateY(m_a2);
}

mat4 TeaCups::cupMatrix(int cup) const {
    return tableMatrix(cup % TABLES) * rotateY(cup / TABLES * TWO_PI / 3.0f) * translate(R2, TABLE_Y, 0.0f) * rotateY(m_a3[cup]);
}

mat4 TeaCups::seatMatrix(int seat) const {
    return cupMatrix(seat % CUPS) * translate(0.0f, SEAT_Y + 0.75f, SEAT_R);       // looks at the wheel in the middle
}

// Eight hands of four people, 45 degrees apart
RiderFit TeaCups::riderFit(int) const {
    const float a = PI / 8.0f;
    return RiderFit(RiderPose::Steering, RIM, vec3(WHEEL_R * std::sin(a), WHEEL_Y - SEAT_Y - 0.75f, WHEEL_R * std::cos(a) - SEAT_R), vec3(0, -1, 0));
}

std::vector<mat4> TeaCups::companionSeats(int) const {
    std::vector<mat4> places;                              // seat^-1 * turn around the axis of the cup * seat
    for (int i = 1; i < 4; ++i) places.push_back(translate(0.0f, 0.0f, -SEAT_R) * rotateY(i * PI * 0.5f) * translate(0.0f, 0.0f, SEAT_R));
    return places;
}

void TeaCups::draw(Renderer& r) const {
    if (!r.isVisible(m_base - vec3(6.0f, 0.0f, 6.0f), m_base + vec3(6.0f, 4.0f, 6.0f))) return;
    r.draw(m_platform, translate(m_base) * rotateY(m_a1));
    for (int i = 0; i < TABLES; ++i) r.draw(m_table, tableMatrix(i));
    for (int i = 0; i < CUPS; ++i) r.draw(m_cups[i % COLORS], cupMatrix(i));
}

void TeaCups::collectLights(std::vector<PointLight>& out, float night) const {
    if (night <= 0.01f) return;
    out.push_back(PointLight(m_base + vec3(0, 4.2f, 0), vec3(1.0f, 0.78f, 0.82f), 7.0f * night, 13.0f));
}
