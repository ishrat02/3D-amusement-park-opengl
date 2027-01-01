#include "park/Balloons.h"
#include "people/Crowd.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "scene/Collision.h"
#include "scene/Props.h"

using namespace Materials;

namespace {
const float STRING = 1.05f;                                  // length of the player's string (m)
const vec3 PALETTE[Balloons::COLORS] = {rgb(226, 34, 48), rgb(30, 110, 216), rgb(250, 196, 32), rgb(44, 168, 88), rgb(238, 96, 172), rgb(146, 78, 206)};
const vec3 BUNCH_AT(0.92f, 1.72f, 0.12f);                    // knot of the strings at the stand
const vec3 UMBRELLA(-0.66f, 0.0f, 0.20f);                    // its pole
const float UMBRELLA_RADIUS = 1.02f;

Material rubberSkin(const vec3& c) { return Material(c, 0.50f, 0.72f, 0.75f, 70.0f); }

// Origin at the knot, 0.36 m high
void balloonShape(MeshBuilder& b, const mat4& M, const vec3& color, int segments) {
    std::vector<vec2> p = {vec2(0.0f, -0.018f), vec2(0.017f, -0.018f), vec2(0.007f, 0.004f)};
    for (int i = 1; i <= 14; ++i) {
        const float t = PI * i / 14.0f;                      // egg: wide at the top, pointed at the knot
        p.push_back(vec2(0.007f * (1.0f - i / 14.0f) + 0.138f * std::sin(t) * (1.0f - 0.16f * std::cos(t)), 0.180f - 0.176f * std::cos(t)));
    }
    RideShapes::lathe(b, M, p, rubberSkin(color), segments);
}

struct Traveller { float radius, height, speed, start, size; };
const Traveller HOT_AIR[Balloons::HOT_AIR_COUNT] = {{125.0f, 66.0f, 0.0042f, 3.9f, 1.0f}, {160.0f, 92.0f, -0.0030f, 5.2f, 1.1f}, {185.0f, 58.0f, 0.0025f, 0.9f, 0.95f}};
}

const char* Balloons::colorName(int color) {
    static const char* const names[COLORS] = {"red", "blue", "yellow", "green", "pink", "purple"};
    return names[color % COLORS];
}

void Balloons::build(MeshBuilder& b, const vec3& pos, CollisionWorld& col) {
    m_pos = pos;
    const mat4 M = translate(pos);
    const Material teal = painted(rgb(30, 130, 136)), cream = painted(rgb(250, 242, 220)), gilt = metal(gold()), dark = metal(rgb(66, 68, 76));
    // cart with two wheels
    b.addBox(M * translate(0, 0.70f, 0.35f) * scale(1.50f, 0.62f, 0.75f), teal);
    b.addBox(M * translate(0, 1.04f, 0.35f) * scale(1.66f, 0.07f, 0.92f), wood(rgb(176, 124, 76)));
    b.addBox(M * translate(0, 0.70f, 0.735f) * scale(1.34f, 0.44f, 0.03f), cream);
    Props::text(b, "BALLOONS", M * translate(0, 0.70f, 0.755f), 0.026f, 0.018f, painted(rgb(206, 36, 60)));
    for (int side = -1; side <= 1; side += 2) {
        const mat4 W = M * translate(side * 0.84f, 0.38f, 0.35f) * rotateZ(PI * 0.5f);
        b.addTorus(W, dark, 0.35f, 0.030f, 32, 8);
        b.addTorus(W, painted(rgb(206, 36, 60)), 0.315f, 0.022f, 32, 6);
        for (int i = 0; i < 6; ++i) b.addTube(transformPoint(W, vec3(0)), transformPoint(W, vec3(0.31f * std::cos(i * PI / 3), 0, 0.31f * std::sin(i * PI / 3))), 0.012f, cream, 6, false);
        b.addSphere(W * scale(0.12f), gilt, 10, 6);
        b.addTube(pos + vec3(side * 0.62f, 0.0f, 0.62f), pos + vec3(side * 0.62f, 0.42f, 0.62f), 0.025f, dark, 8, true);
    }
    // striped umbrella
    b.addTube(pos + vec3(UMBRELLA.x, 1.05f, UMBRELLA.z), pos + vec3(UMBRELLA.x, 2.62f, UMBRELLA.z), 0.022f, cream, 10, false);
    const Material stripes[2] = {fabric(rgb(30, 130, 136)), fabric(rgb(252, 246, 228))};
    std::vector<vec2> cloth;
    for (int i = 0; i <= 8; ++i) { const float t = i / 8.0f; cloth.push_back(vec2(UMBRELLA_RADIUS * std::cos(t * PI * 0.5f), 2.14f + 0.50f * std::sin(t * PI * 0.5f))); }
    RideShapes::lathe(b, M * translate(UMBRELLA), cloth, stripes, 2, 16);
    b.addSphere(M * translate(UMBRELLA + vec3(0, 2.67f, 0)) * scale(0.09f), gilt, 10, 6);
    // bottle of helium, post for the balloons
    std::vector<vec2> bottle = {vec2(0.12f, 0.0f), vec2(0.13f, 0.03f), vec2(0.13f, 0.86f), vec2(0.10f, 0.97f), vec2(0.04f, 1.02f), vec2(0.04f, 1.10f), vec2(0.0f, 1.10f)};
    RideShapes::lathe(b, M * translate(1.10f, 0, -0.42f), bottle, painted(rgb(196, 120, 40)), 20);
    b.addTube(pos + vec3(0.72f, 1.05f, BUNCH_AT.z), pos + BUNCH_AT, 0.018f, gilt, 8, true);
    col.addBoxCentered(pos + vec3(0, 0, 0.30f), 1.9f, 1.0f, 2.0f);

    // ---- balloons at the stand: one bunch that sways around the knot ----
    MeshBuilder bunch;
    Random rng(8);
    std::vector<vec3> placed;                                // middles of the balloons, from the knot
    const float BODY = 0.19f, SWAY = 0.09f;                  // the whole bunch swings by a few degrees
    for (int tries = 0; tries < 6000 && placed.size() < 19; ++tries) {
        // random directions around an axis that leans away from the umbrella ...
        const float up = rng.range(0.42f, 1.0f), a = rng.range(0.0f, TWO_PI), side = std::sqrt(1.0f - up * up), len = rng.range(0.85f, 1.55f);
        const vec3 dir = normalize(vec3(side * std::cos(a) + 0.38f, up, side * std::sin(a))), middle = dir * len + vec3(dir.x * 0.09f, 0.17f, dir.z * 0.09f);
        // ... are taken if the balloon and its string touch neither the umbrella, the seller nor another balloon
        bool free = true;
        for (float t = 0.15f; t <= 1.0f && free; t += 0.05f) {
            const vec3 p = BUNCH_AT + (t < 1.0f ? dir * (len * t) : middle);
            const float room = (t > 0.99f ? BODY : 0.02f) + SWAY * t;
            const float dx = p.x - UMBRELLA.x, dz = p.z - UMBRELLA.z, out = std::sqrt(dx * dx + dz * dz);
            if (out < UMBRELLA_RADIUS + room && p.y > 2.10f - room && p.y < 2.75f + room) free = false;
            if (length(p - vec3(-0.20f, 1.55f, -0.40f)) < 0.24f + room) free = false;
        }
        const vec3 last = BUNCH_AT + middle;
        if (std::sqrt((last.x - UMBRELLA.x) * (last.x - UMBRELLA.x) + (last.z - UMBRELLA.z) * (last.z - UMBRELLA.z)) < UMBRELLA_RADIUS + BODY + SWAY && last.y < 2.75f + BODY + SWAY) free = false;
        for (size_t k = 0; k < placed.size() && free; ++k) {
            if (distance(placed[k], middle) < 0.335f) free = false;
            // strings pass beside the balloons that hang lower
            const vec3 q = placed[k];
            const float along = clampf(dot(q, dir), 0.0f, len), other = clampf(dot(middle, normalize(q)), 0.0f, length(q));
            if (length(q - dir * along) < 0.155f || length(middle - normalize(q) * other) < 0.155f) free = false;
        }
        if (!free) continue;
        const int i = (int)placed.size();
        placed.push_back(middle);
        const vec3 lean = normalize(dir * 0.45f + vec3(0, 1, 0)), right = normalize(cross(lean, vec3(0, 0, 1)));
        bunch.addTube(vec3(0.0f), dir * len, 0.0030f, plastic(rgb(238, 238, 238)), 4, false);
        balloonShape(bunch, frameMatrix(dir * len, right, lean, cross(lean, right)), PALETTE[i % COLORS], 22);
    }
    m_bunch.upload(bunch);
    for (int i = 0; i < COLORS; ++i) {
        MeshBuilder one;
        balloonShape(one, mat4(), PALETTE[i], 32);
        m_balloon[i].upload(one);
    }
    MeshBuilder string;                                      // unit length along +Y
    string.addTube(vec3(0.0f), vec3(0, 1, 0), 0.0022f, plastic(rgb(240, 240, 240)), 5, false);
    m_string.upload(string);

    // ---- hot-air balloons far away ----
    const vec3 cloths[3][3] = {{rgb(214, 48, 48), rgb(250, 196, 60), rgb(240, 120, 40)}, {rgb(40, 96, 190), rgb(240, 240, 236), rgb(90, 176, 226)}, {rgb(120, 60, 160), rgb(246, 170, 60), rgb(222, 80, 130)}};
    for (int k = 0; k < 3; ++k) {
        MeshBuilder h;
        std::vector<vec2> skin = {vec2(1.5f, 4.6f), vec2(2.1f, 5.6f)};
        for (int i = 0; i <= 18; ++i) { const float t = lerpf(0.62f, PI, i / 18.0f); skin.push_back(vec2(7.6f * std::sin(t) + 0.02f, 14.6f - 8.2f * std::cos(t) * (t < PI * 0.5f ? 1.18f : 1.0f))); }
        const Material gores[6] = {fabric(cloths[k][0]), fabric(cloths[k][0]), fabric(cloths[k][1]), fabric(cloths[k][2]), fabric(cloths[k][2]), fabric(cloths[k][1])};
        RideShapes::lathe(h, mat4(), skin, gores, 6, 36);
        h.addTorus(translate(0, 4.6f, 0), fabric(cloths[k][1]), 1.5f, 0.08f, 24, 6);
        // wicker basket: rolls of willow around upright canes
        std::vector<vec2> basket = {vec2(0.0f, 0.0f), vec2(0.84f, 0.0f)};
        const int ROLLS = 15, FINE = 5;
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i <= ROLLS * FINE; ++i) {
                const float t = (float)i / (ROLLS * FINE), high = side ? 1.0f - t : t, roll = 0.018f * std::fabs(std::sin(PI * ROLLS * high));
                basket.push_back(vec2((side ? 0.875f - roll : 0.915f + roll) + 0.06f * high, 0.06f + 1.05f * high));
            }
        basket.push_back(vec2(0.0f, 0.1f));
        RideShapes::lathe(h, mat4(), basket, plastic(rgb(176, 124, 74)), 36);
        for (int i = 0; i < 28; ++i) {
            const float a = TWO_PI * (i + 0.5f) / 28.0f;
            for (int side = 0; side < 2; ++side) {
                const float r = side ? 0.868f : 0.926f;
                h.addTube(vec3(r * std::cos(a), 0.10f, r * std::sin(a)), vec3((r + 0.06f) * std::cos(a), 1.10f, (r + 0.06f) * std::sin(a)), 0.012f, plastic(rgb(132, 86, 48)), 6, false);
            }
        }
        h.addCylinder(translate(0, 0.085f, 0) * scale(1.72f, 0.05f, 1.72f), planks(rgb(172, 128, 82)), 36, true);
        h.addTorus(translate(0, 1.12f, 0), wood(rgb(92, 58, 34)), 0.955f, 0.055f, 48, 10);
        for (int i = 0; i < 8; ++i) {
            const float a = TWO_PI * i / 8.0f;
            h.addTube(vec3(0.92f * std::cos(a), 1.1f, 0.92f * std::sin(a)), vec3(1.5f * std::cos(a), 4.6f, 1.5f * std::sin(a)), 0.010f, fabric(rgb(150, 128, 96)), 8, false);
        }
        h.addCylinder(translate(0, 2.9f, 0) * scale(0.45f, 0.35f, 0.45f), metal(steel()), 12, true);
        // frame that carries the burner, gas bottles in the corner
        for (int i = 0; i < 4; ++i) {
            const float a = TWO_PI * (i + 0.5f) / 4.0f;
            h.addTube(vec3(0.90f * std::cos(a), 1.12f, 0.90f * std::sin(a)), vec3(0.20f * std::cos(a), 2.80f, 0.20f * std::sin(a)), 0.014f, metal(steel()), 10, false);
        }
        for (int i = 0; i < 2; ++i) h.addCylinder(translate(0.62f - 0.10f * i, 0.42f, 0.34f + 0.26f * i) * scale(0.24f, 0.66f, 0.24f), metal(rgb(150, 156, 164)), 18, true);
        m_hotAir[k].upload(h);
    }
    MeshBuilder fire;                                         // starts at the burner, length 1
    fire.addCone(translate(0, 0.5f, 0) * scale(0.34f, 1.0f, 0.34f), emissive(rgb(255, 150, 60), 2.6f), 16);
    fire.addCone(translate(0, 0.3f, 0) * scale(0.20f, 0.6f, 0.20f), emissive(rgb(150, 190, 255), 3.0f), 12);
    m_flame.upload(fire);
}

void Balloons::give(int color, const vec3& hand) {
    if (m_held) letGo();
    m_held = true;
    m_hand = hand;
    m_mine.p = hand + vec3(0, 0.6f * STRING, 0);
    m_mine.v = vec3(0.0f);
    m_mine.color = color;
    m_mine.age = 0.0f;
}

void Balloons::letGo() {
    if (!m_held) return;
    m_held = false;
    m_flying.push_back(m_mine);
}

void Balloons::move(Balloon& b, float dt, const vec3& wind, bool tied) const {
    b.age += dt;
    const float lift = 3.0f, drag = 1.9f;                    // ends up rising with lift / drag = 1.6 m/s
    vec3 air = wind + vec3(0.25f * std::sin(1.3f * m_time + b.color), 0.0f, 0.25f * std::sin(1.7f * m_time + 2.0f * b.color));
    b.v += (vec3(0, lift, 0) + (air - b.v) * drag) * dt;
    b.p += b.v * dt;
    if (!tied) return;
    vec3 d = b.p - m_hand;
    const float len = length(d);
    if (len <= STRING) return;
    d = d / len;
    b.p = m_hand + d * STRING;
    const float out = dot(b.v, d);
    if (out > 0.0f) b.v = b.v - d * out;
}

void Balloons::update(float dt, const vec3& wind) {
    m_time += dt;
    for (int i = 0; i < HOT_AIR_COUNT; ++i)
        for (int k = 0; k < 2; ++k) {
            const float t = m_time + 3.1f * i + 1.7f * k;
            Pose p = idlePose(t, 0.6f + i + 0.5f * k);
            p.headYaw = 0.45f * std::sin(0.31f * t) + 0.15f * std::sin(0.83f * t);
            p.headPitch = -0.20f + 0.10f * std::sin(0.23f * t);
            p.blink = wrapf(t, 3.7f) < 0.2f ? std::sin(PI * wrapf(t, 3.7f) / 0.2f) : 0.1f;
            m_passengers[i][k].set(p);
        }
    if (m_held) {
        if (distance(m_mine.p, m_hand) > 6.0f) m_mine.p = m_hand + vec3(0, STRING, 0);         // after a journey by map
        const int steps = maxi(1, (int)std::ceil(dt / 0.01f));
        for (int i = 0; i < steps; ++i) move(m_mine, dt / steps, wind * 0.35f, true);
    }
    for (size_t i = 0; i < m_flying.size();) {
        move(m_flying[i], dt, wind * minf(0.35f + 0.1f * m_flying[i].age, 1.6f), false);
        if (m_flying[i].age > 90.0f) m_flying.erase(m_flying.begin() + i); else ++i;
    }
}

mat4 Balloons::balloonMatrix(const Balloon& b, const vec3& below) const {
    const vec3 up = normalize(normalize(b.p - below) * 0.7f + vec3(0, 0.6f, 0)), right = normalize(cross(up, vec3(0, 0, 1)));
    return frameMatrix(b.p, right, up, cross(up, right));
}

void Balloons::draw(Renderer& r) const {
    if (r.isVisible(m_pos - vec3(2.0f, 0.0f, 2.0f), m_pos + vec3(3.0f, 4.2f, 2.0f)))
        r.draw(m_bunch, translate(m_pos + BUNCH_AT) * rotateX(0.045f * std::sin(1.1f * m_time) + 0.02f * std::sin(2.7f * m_time)) * rotateZ(0.055f * std::sin(0.8f * m_time + 1.0f)));
    auto string = [&](const vec3& from, const vec3& to) {
        const vec3 up = to - from, right = normalize(cross(up, vec3(0.3f, 0, 1)));
        mat4 M = frameMatrix(from, right, normalize(up), normalize(cross(normalize(up), right)));
        r.draw(m_string, M * scale(1.0f, length(up), 1.0f));
    };
    if (m_held && visible) {
        r.draw(m_balloon[m_mine.color], balloonMatrix(m_mine, m_hand));
        string(m_hand, m_mine.p);
    }
    for (size_t i = 0; i < m_flying.size(); ++i) {
        r.draw(m_balloon[m_flying[i].color], balloonMatrix(m_flying[i], m_flying[i].p - vec3(0, 1, 0)));
        string(m_flying[i].p - vec3(0.02f * std::sin(3.0f * m_time), STRING, 0), m_flying[i].p);
    }
    if (r.isShadowPass()) return;
    for (int i = 0; i < 3; ++i) {
        const mat4 M = basket(i);
        const vec3 p = M.translation();
        if (!r.isVisible(p - vec3(10.0f, 1.0f, 10.0f), p + vec3(10.0f, 27.0f, 10.0f))) continue;
        r.draw(m_hotAir[i], M * scale(HOT_AIR[i].size));
        const float fire = burner(i) * (0.92f + 0.08f * std::sin(31.0f * m_time) * std::sin(23.0f * m_time + i));
        if (fire > 0.01f) r.draw(m_flame, M * scale(HOT_AIR[i].size) * translate(0.0f, 3.06f, 0.0f) * scale(0.5f + 0.5f * fire, 1.7f * fire, 0.5f + 0.5f * fire));
    }
}

mat4 Balloons::basket(int i) const {
    const Traveller& t = HOT_AIR[i];
    const float a = t.start + t.speed * m_time;
    const vec3 p(t.radius * std::cos(a), t.height + 5.0f * std::sin(0.06f * m_time + 2.0f * i), t.radius * std::sin(a));
    return translate(p) * rotateY(0.5f * PI - a + 0.06f * std::sin(0.11f * m_time + i)) * rotateX(0.010f * std::sin(0.7f * m_time + i)) * rotateZ(0.012f * std::sin(0.55f * m_time + 2.0f * i));
}

float Balloons::burner(int i) const {
    const float t = wrapf(m_time + 4.7f * i, 13.0f);
    return maxf(0.14f, smoothstep(0.0f, 0.25f, t) * smoothstep(3.4f, 3.0f, t));
}

void Balloons::drawPassengers(Renderer& r, const Crowd& crowd) const {
    if (r.isShadowPass()) return;
    const vec3 place[2] = {vec3(-0.44f, 0.0f, -0.22f), vec3(-0.05f, 0.0f, 0.50f)};
    const float yaw[2] = {0.35f, -0.25f};
    const int WHO[HOT_AIR_COUNT][2] = {{1, 6}, {9, 8}, {7, 10}};
    for (int i = 0; i < HOT_AIR_COUNT; ++i) {
        const mat4 M = basket(i);
        const vec3 p = M.translation();
        if (distance(p, r.cameraPosition()) > 150.0f || !r.isVisible(p - vec3(1.5f), p + vec3(1.5f, 3.0f, 1.5f))) continue;
        for (int k = 0; k < 2; ++k)
            crowd.drawFigure(r, WHO[i][k], M * translate(place[k] + vec3(0.0f, 0.11f * HOT_AIR[i].size + m_passengers[i][k].hipHeight, 0.0f)) * rotateY(yaw[k]), m_passengers[i][k]);
    }
}
