#include "park/CanToss.h"
#include "gfx/Renderer.h"
#include "scene/Props.h"

using namespace Materials;

constexpr float CanToss::SHELF_Z, CanToss::SHELF_TOP, CanToss::FLOOR;
constexpr float CanToss::CAN_RADIUS, CanToss::CAN_HEIGHT, CanToss::BALL_RADIUS;

namespace {
const float GRAVITY = 9.81f;
const float SLOWEST = 5.0f, FASTEST = 11.5f;        // speed of a throw (m/s)

vec3 rotate(const vec4& q, const vec3& v) {
    vec3 u(q.x, q.y, q.z);
    return v + 2.0f * cross(u, cross(u, v) + q.w * v);
}

mat4 bodyMatrix(const vec3& p, const vec4& q) {
    return frameMatrix(p, rotate(q, vec3(1, 0, 0)), rotate(q, vec3(0, 1, 0)), rotate(q, vec3(0, 0, -1)));
}

// Teddy bear, sitting, looking along +Z; about 0.5 m high
void teddy(MeshBuilder& b, const mat4& M, const vec3& color) {
    Material fur = fabric(color), pale = fabric(mix(color, vec3(1.0f, 0.95f, 0.85f), 0.6f)), dark = plastic(rgb(25, 20, 20));
    auto ball = [&](float x, float y, float z, float w, float h, float d, const Material& m, int detail) {
        b.addSphere(M * translate(x, y, z) * scale(w, h, d), m, detail, detail * 2 / 3);
    };
    ball(0, 0.15f, 0, 0.26f, 0.30f, 0.22f, fur, 12);
    ball(0, 0.15f, 0.05f, 0.18f, 0.21f, 0.16f, pale, 10);
    ball(0, 0.37f, 0.01f, 0.22f, 0.20f, 0.20f, fur, 12);
    ball(0, 0.345f, 0.095f, 0.10f, 0.08f, 0.09f, pale, 8);
    ball(0, 0.365f, 0.14f, 0.032f, 0.024f, 0.02f, dark, 6);
    for (int s = -1; s <= 1; s += 2) {
        ball(s * 0.09f, 0.46f, 0, 0.09f, 0.09f, 0.05f, fur, 8);
        ball(s * 0.09f, 0.46f, 0.015f, 0.055f, 0.055f, 0.04f, pale, 6);
        ball(s * 0.045f, 0.395f, 0.095f, 0.024f, 0.028f, 0.018f, dark, 6);
        ball(s * 0.14f, 0.20f, 0.05f, 0.085f, 0.17f, 0.10f, fur, 8);
        ball(s * 0.09f, 0.045f, 0.12f, 0.10f, 0.09f, 0.18f, fur, 8);
        ball(s * 0.09f, 0.05f, 0.20f, 0.07f, 0.07f, 0.03f, pale, 6);
    }
}
}

// ------------------------------------------------------------------- booth ---
void CanToss::build(MeshBuilder& b, const vec3& pos, float yaw, CollisionWorld& collision) {
    m_place = translate(pos) * rotateY(yaw);
    const mat4& M = m_place;
    Material blue = painted(rgb(35, 90, 170)), cream = painted(rgb(250, 240, 215)), gold = painted(rgb(245, 185, 45));
    Material dark = painted(rgb(24, 40, 84));
    const float W = 5.6f, H = 3.0f, BACK = -2.2f, FRONT = 2.2f;

    b.addBox(M * translate(0, 0.075f, 0) * scale(W + 0.5f, 0.15f, 5.0f), concrete(rgb(190, 185, 175)));
    for (int i = 0; i < 14; ++i)                                       // striped back wall
        b.addBox(M * translate(-W * 0.5f + (i + 0.5f) * W / 14.0f, FLOOR + H * 0.5f, BACK) * scale(W / 14.0f, H, 0.12f), i % 2 ? dark : blue);
    for (int s = -1; s <= 1; s += 2) {
        b.addBox(M * translate(s * W * 0.5f, FLOOR + H * 0.5f, 0) * scale(0.12f, H, 4.5f), blue);
        b.addBox(M * translate(s * W * 0.5f, FLOOR + H * 0.5f, FRONT) * scale(0.24f, H, 0.24f), gold);
    }
    for (int i = 0; i < 14; ++i)                                       // counter
        b.addBox(M * translate(-W * 0.5f + (i + 0.5f) * W / 14.0f, 0.58f, FRONT) * scale(W / 14.0f, 0.86f, 0.12f), i % 2 ? cream : blue);
    b.addBox(M * translate(0, 1.03f, FRONT + 0.05f) * scale(W + 0.2f, 0.06f, 0.55f), wood(rgb(170, 120, 70)));
    b.addBox(M * translate(0, FLOOR + H + 0.09f, 0) * scale(W + 0.6f, 0.18f, 5.2f), dark);
    for (int i = 0; i < 14; ++i)                                       // awning
        b.addBox(M * translate(-W * 0.5f + (i + 0.5f) * W / 14.0f, 2.84f, FRONT + 0.62f) * rotateX(0.42f) * scale(W / 14.0f, 0.04f, 1.1f),
                 fabric(i % 2 ? rgb(250, 240, 215) : rgb(35, 90, 170)));
    b.addBox(M * translate(0, 3.95f, FRONT - 0.3f) * scale(4.4f, 1.15f, 0.15f), gold);
    for (int s = -1; s <= 1; s += 2)
        Props::text(b, "CAN TOSS", M * translate(0, 3.95f, FRONT - 0.3f + s * 0.1f) * rotateY(s > 0 ? 0.0f : PI), 0.088f, 0.07f, emissive(rgb(30, 60, 160), 1.0f));
    for (int i = 0; i < 12; ++i)
        for (int s = 0; s < 2; ++s)
            b.addSphere(M * translate(-2.1f + i * (4.2f / 11.0f), s ? 4.6f : 3.3f, FRONT - 0.18f) * scale(0.12f), emissive(rgb(255, 240, 200), 2.2f), 6, 4);

    // table with the cans
    b.addBox(M * translate(0, SHELF_TOP - 0.03f, SHELF_Z) * scale(1.7f, 0.06f, 0.5f), wood(rgb(150, 100, 60)));
    b.addBox(M * translate(0, 0.5f * (FLOOR + SHELF_TOP - 0.06f), SHELF_Z) * scale(1.5f, SHELF_TOP - 0.06f - FLOOR, 0.36f), fabric(rgb(170, 35, 45)));
    // prizes along the walls
    const vec3 colors[6] = {rgb(150, 95, 55), rgb(205, 150, 95), rgb(235, 150, 175), rgb(120, 160, 215), rgb(240, 225, 200), rgb(110, 75, 50)};
    for (int s = -1; s <= 1; s += 2)
        for (int row = 0; row < 2; ++row) {
            float y = 1.15f + row * 0.75f;
            b.addBox(M * translate(s * 1.95f, y - 0.02f, BACK + 0.28f) * scale(1.45f, 0.04f, 0.42f), wood(rgb(170, 120, 70)));
            for (int i = 0; i < 3; ++i)
                teddy(b, M * translate(s * 1.95f + (i - 1) * 0.45f, y, BACK + 0.24f) * rotateY(-s * 0.25f + (i - 1) * 0.1f) * scale(1.0f + 0.12f * ((i + row) % 2)),
                      colors[(i + row * 2 + (s > 0 ? 3 : 0)) % 6]);
        }
    b.addBox(M * translate(0, 2.62f, BACK + 0.08f) * scale(2.0f, 0.5f, 0.03f), cream);
    Props::text(b, "ALL CANS OFF = TEDDY", M * translate(0, 2.62f, BACK + 0.10f), 0.0155f, 0.02f, painted(rgb(170, 35, 45)));

    collision.addBoxCentered(pos, W + 0.5f, 5.0f, 3.5f);

    // what the balls and cans bounce off
    auto box = [&](const vec3& lo, const vec3& hi) { Box x = {lo, hi}; m_boxes.push_back(x); };
    box(vec3(-0.85f, SHELF_TOP - 0.06f, SHELF_Z - 0.25f), vec3(0.85f, SHELF_TOP, SHELF_Z + 0.25f));
    box(vec3(-0.75f, 0.0f, SHELF_Z - 0.18f), vec3(0.75f, SHELF_TOP - 0.06f, SHELF_Z + 0.18f));
    box(vec3(-5.0f, -1.0f, -5.0f), vec3(5.0f, FLOOR, FRONT + 0.3f));
    box(vec3(-5.0f, 0.0f, -5.0f), vec3(5.0f, 5.0f, BACK + 0.06f));
    box(vec3(-5.0f, 0.0f, -5.0f), vec3(-W * 0.5f + 0.06f, 5.0f, FRONT));
    box(vec3(W * 0.5f - 0.06f, 0.0f, -5.0f), vec3(5.0f, 5.0f, FRONT));
    box(vec3(-W * 0.5f, 0.0f, FRONT - 0.2f), vec3(W * 0.5f, 1.06f, FRONT + 0.3f));
    box(vec3(-5.0f, FLOOR + H, -5.0f), vec3(5.0f, 5.0f, FRONT + 0.3f));
    for (int s = -1; s <= 1; s += 2)
        for (int row = 0; row < 2; ++row) {                            // prizes
            float y = 1.15f + row * 0.75f;
            box(vec3(s * 1.95f - 0.72f, y - 0.04f, BACK), vec3(s * 1.95f + 0.72f, y + 0.45f, BACK + 0.45f));
        }

    // ---- moving parts ----
    MeshBuilder can;
    const float R = CAN_RADIUS * 2.0f, h = CAN_HEIGHT;
    can.addCylinder(scale(R, h, R), metal(steel()), 20, true);
    can.addCylinder(scale(R * 1.02f, h * 0.90f, R * 1.02f), painted(rgb(205, 35, 45)), 20, false);
    can.addCylinder(scale(R * 1.035f, h * 0.34f, R * 1.035f), painted(rgb(250, 245, 235)), 20, false);
    for (int i = 0; i < 4; ++i)
        can.addSphere(rotateY(i * PI * 0.5f) * translate(0, 0, R * 0.515f) * scale(0.055f, 0.055f, 0.008f), painted(rgb(35, 90, 170)), 10, 6);
    m_canMesh.upload(can);
    MeshBuilder ball;
    const float D = 2.0f * BALL_RADIUS;
    ball.addSphere(scale(D), painted(rgb(250, 200, 50)), 20, 14);
    ball.addTorus(mat4(), painted(rgb(200, 40, 40)), BALL_RADIUS * 0.95f, BALL_RADIUS * 0.12f, 24, 6);
    m_ballMesh.upload(ball);
    MeshBuilder dot;
    dot.addSphere(scale(0.028f), emissive(rgb(255, 235, 150), 1.5f), 6, 4);
    m_dotMesh.upload(dot);
    setUpCans();
}

// ------------------------------------------------------------------- rules ---
void CanToss::setUpCans() {
    m_cans.clear();
    for (int row = 0; row < 4; ++row)
        for (int i = 0; i < 4 - row; ++i) {
            Body c;
            c.can = c.resting = true;
            c.p = c.home = vec3((i - (3 - row) * 0.5f) * (2.0f * CAN_RADIUS + 0.018f), SHELF_TOP + (row + 0.5f) * CAN_HEIGHT, SHELF_Z);
            float turn = 0.5f * (row * 1.7f + i * 2.3f);
            c.q = vec4(0.0f, std::sin(turn), 0.0f, std::cos(turn));
            c.invMass = 1.0f / 0.10f;
            c.invInertia = 1.0f / (0.10f * 0.0062f);                   // m k^2 of an empty can
            m_cans.push_back(c);
        }
}

void CanToss::start() {
    setUpCans();
    m_balls.clear();
    m_ballsLeft = BALLS;
    m_phase = Phase::Playing;
    m_aiming = false;
    m_power = m_calm = m_rest = 0.0f;
}

void CanToss::reset() {
    setUpCans();
    m_balls.clear();
    m_phase = Phase::Idle;
    m_aiming = false;
}

int CanToss::cansDown() const {
    int n = 0;
    for (size_t i = 0; i < m_cans.size(); ++i)
        if (!m_cans[i].resting && m_cans[i].p.y < SHELF_TOP) ++n;      // fell off the table
    return n;
}

vec3 CanToss::throwVelocity(const vec3& start) const {
    // aim at the point under the crosshair; the lift makes up for the fall on the way
    const float reach = 4.35f, ideal = lerpf(SLOWEST, FASTEST, idealPower());
    vec3 d = normalize(m_hand + m_look * reach - start);
    return d * lerpf(SLOWEST, FASTEST, m_power) + vec3(0.0f, 0.5f * GRAVITY * reach / ideal, 0.0f);
}

void CanToss::aim(bool held, const vec3& eye, const vec3& direction, float dt) {
    const mat4 back = inverse(m_place);
    m_hand = transformPoint(back, eye);
    m_look = transformVector(back, direction);
    if (m_phase != Phase::Playing || m_ballsLeft <= 0) { m_aiming = false; return; }
    if (held) {
        if (!m_aiming) { m_aiming = true; m_powerTime = 0.0f; }
        m_powerTime += dt;
        m_power = 0.5f - 0.5f * std::cos(PI * m_powerTime / 1.15f);    // up and down again
    } else if (m_aiming) {
        m_aiming = false;
        --m_ballsLeft;
        m_calm = 0.0f;
        Body b;
        vec3 side = normalize(cross(m_look, vec3(0, 1, 0)));
        b.p = m_hand + m_look * 0.40f + side * 0.16f - vec3(0.0f, 0.14f, 0.0f);
        b.v = throwVelocity(b.p);
        b.w = side * -9.0f;
        b.invMass = 1.0f / 0.24f;
        b.invInertia = 1.0f / (0.24f * 0.4f * BALL_RADIUS * BALL_RADIUS);
        m_balls.push_back(b);
    }
}

// ----------------------------------------------------------------- physics ---
vec3 CanToss::axis(const Body& b) { return rotate(b.q, vec3(0, 1, 0)); }

void CanToss::wake(Body& b) { b.resting = false; }

void CanToss::impulse(Body& a, Body* b, const vec3& point, const vec3& n, float depth) {
    const vec3 ra = point - a.p, rb = b ? point - b->p : vec3(0.0f);
    vec3 v = a.v + cross(a.w, ra);
    if (b) v = v - b->v - cross(b->w, rb);
    const float approach = dot(v, n);

    // resting cans are part of the world until they are hit hard enough
    if (b && b->resting && approach < -0.35f) wake(*b);
    Body* other = b && !b->resting ? b : nullptr;

    a.p += n * (depth * (other ? 0.5f : 1.0f) * 0.6f);
    if (other) other->p = other->p - n * (depth * 0.3f);
    if (approach >= 0.0f) return;

    // effective mass at the contact along a direction d
    auto softness = [&](const vec3& d) {
        vec3 ca = cross(ra, d);
        float k = a.invMass + a.invInertia * dot(ca, ca);
        if (other) { vec3 cb = cross(rb, d); k += other->invMass + other->invInertia * dot(cb, cb); }
        return k;
    };
    auto apply = [&](const vec3& J) {
        a.v += J * a.invMass;
        a.w += cross(ra, J) * a.invInertia;
        if (other) { other->v = other->v - J * other->invMass; other->w = other->w - cross(rb, J) * other->invInertia; }
    };
    const float bounce = approach < -0.5f ? 0.34f : 0.0f;              // no trembling at rest
    const float j = -(1.0f + bounce) * approach / softness(n);
    apply(n * j);
    vec3 slide = v - n * approach;
    const float speed = length(slide);
    if (speed > 1e-4f) {
        vec3 t = slide / speed;
        apply(t * -minf(0.42f * j, speed / softness(t)));
    }
    if (approach < -0.7f && (a.can || (b && b->can))) {
        float strength = clampf(-approach / 6.0f, 0.1f, 1.0f);
        if (m_calm > 0.05f || strength > m_impactStrength) { ++m_impacts; m_impactStrength = strength; m_calm = 0.0f; }
    }
}

void CanToss::collideWithBooth(Body& a) {
    // can: the two spheres and eight small ones around the flat ends, on which it can stand
    const float RIM = 0.012f;
    const int parts = a.can ? 10 : 1;
    for (int k = 0; k < parts; ++k)
        for (size_t i = 0; i < m_boxes.size(); ++i) {
            const Box& x = m_boxes[i];
            const float radius = !a.can ? BALL_RADIUS : (k < 2 ? CAN_RADIUS - 0.002f : RIM), end = k & 1 ? 1.0f : -1.0f;
            vec3 c = a.p;
            if (a.can && k < 2) c += axis(a) * (end * (0.5f * CAN_HEIGHT - CAN_RADIUS));
            else if (a.can) {
                const float angle = PI * 0.5f * ((k - 2) / 2);
                c += rotate(a.q, vec3((CAN_RADIUS - RIM) * std::cos(angle), end * (0.5f * CAN_HEIGHT - RIM), (CAN_RADIUS - RIM) * std::sin(angle)));
            }
            vec3 closest = minv(maxv(c, x.lo), x.hi), d = c - closest;
            float len = length(d);
            if (len >= radius) continue;
            vec3 n;
            float depth;
            if (len > 1e-5f) { n = d / len; depth = radius - len; }
            else {                                                     // centre inside: out through the nearest side
                float best = 1e9f;
                for (int s = 0; s < 6; ++s) {
                    vec3 dir(s == 0 ? 1.0f : (s == 1 ? -1.0f : 0.0f), s == 2 ? 1.0f : (s == 3 ? -1.0f : 0.0f), s == 4 ? 1.0f : (s == 5 ? -1.0f : 0.0f));
                    float out = dot((s & 1) ? x.lo - c : x.hi - c, dir);
                    if (out < best) { best = out; n = dir; }
                }
                depth = best + radius;
            }
            impulse(a, nullptr, c - n * radius, n, depth);
        }
}

void CanToss::collide(Body& a, Body& b) {
    const float ra = a.can ? CAN_RADIUS : BALL_RADIUS, rb = b.can ? CAN_RADIUS : BALL_RADIUS;
    vec3 d = a.p - b.p;
    if (dot(d, d) > 0.09f) return;
    const float half = 0.5f * CAN_HEIGHT - CAN_RADIUS;
    for (int i = 0; i < (a.can ? 2 : 1); ++i)
        for (int k = 0; k < (b.can ? 2 : 1); ++k) {
            vec3 ca = a.can ? a.p + axis(a) * (i ? half : -half) : a.p;
            vec3 cb = b.can ? b.p + axis(b) * (k ? half : -half) : b.p;
            vec3 n = ca - cb;
            float len = length(n);
            if (len >= ra + rb || len < 1e-5f) continue;
            n = n / len;
            impulse(a, &b, cb + n * rb, n, ra + rb - len);
        }
}

void CanToss::step(float dt) {
    std::vector<Body*> moving;
    for (size_t i = 0; i < m_balls.size(); ++i) moving.push_back(&m_balls[i]);
    for (size_t i = 0; i < m_cans.size(); ++i) if (!m_cans[i].resting) moving.push_back(&m_cans[i]);

    for (size_t i = 0; i < moving.size(); ++i) {
        Body& b = *moving[i];
        b.v.y -= GRAVITY * dt;
        b.p += b.v * dt;
        b.w = b.w * std::exp(-1.2f * dt);
        vec4 w(b.w.x, b.w.y, b.w.z, 0.0f), q = b.q;
        vec3 u(q.x, q.y, q.z), s = b.w * q.w + cross(b.w, u);
        float r = -dot(b.w, u);
        q = vec4(q.x + 0.5f * dt * s.x, q.y + 0.5f * dt * s.y, q.z + 0.5f * dt * s.z, q.w + 0.5f * dt * r);
        float len = std::sqrt(dot(q, q));
        b.q = vec4(q.x / len, q.y / len, q.z / len, q.w / len);
    }
    for (size_t i = 0; i < moving.size(); ++i) {
        collideWithBooth(*moving[i]);
        for (size_t k = i + 1; k < moving.size(); ++k) collide(*moving[i], *moving[k]);
        for (size_t k = 0; k < m_cans.size(); ++k) if (m_cans[k].resting) collide(*moving[i], m_cans[k]);
    }
    // a can falls when one of the two cans below has moved
    size_t row = 0, count = 4;
    for (size_t first = 4; first < m_cans.size(); first += count) {
        --count;
        for (size_t i = 0; i < count; ++i)
            if (m_cans[first + i].resting)
                for (int side = 0; side < 2; ++side) {
                    const Body& below = m_cans[row + i + side];
                    if (!below.resting && distance(below.p, below.home) > 0.03f) wake(m_cans[first + i]);
                }
        row = first;
    }
}

void CanToss::update(float dt) {
    if (m_balls.empty()) return;
    const float STEP = 1.0f / 300.0f;
    m_calm += dt;
    m_rest += dt;
    for (int i = 0; m_rest >= STEP && i < 30; ++i) { m_rest -= STEP; step(STEP); }

    if (m_phase != Phase::Playing) return;
    const bool all = cansDown() == CANS;
    float fastest = 0.0f;
    for (size_t i = 0; i < m_cans.size(); ++i) if (!m_cans[i].resting) fastest = maxf(fastest, length(m_cans[i].v));
    if (all || (m_ballsLeft == 0 && length(m_balls.back().v) < 2.5f && fastest < 0.5f && m_calm > 0.7f)) m_phase = Phase::Finished;
}

// -------------------------------------------------------------------- draw ---
void CanToss::draw(Renderer& r) const {
    if (!r.isVisible(toWorld(vec3(0.0f)) - vec3(4.0f, 0.0f, 4.0f), toWorld(vec3(0.0f)) + vec3(4.0f, 5.0f, 4.0f))) return;
    for (size_t i = 0; i < m_cans.size(); ++i) r.draw(m_canMesh, m_place * bodyMatrix(m_cans[i].p, m_cans[i].q));
    for (size_t i = 0; i < m_balls.size(); ++i) r.draw(m_ballMesh, m_place * bodyMatrix(m_balls[i].p, m_balls[i].q));
    // balls that are left lie on the counter
    int waiting = m_phase == Phase::Playing ? m_ballsLeft : BALLS;
    for (int i = 0; i < waiting; ++i) r.draw(m_ballMesh, m_place * translate(1.0f + i * 0.17f, 1.06f + BALL_RADIUS, 2.2f) * rotateX(0.5f + i));
    if (m_aiming && !r.isShadowPass()) {                               // first part of the path: p = p0 + v t + g t^2 / 2
        vec3 side = normalize(cross(m_look, vec3(0, 1, 0)));
        vec3 p = m_hand + m_look * 0.40f + side * 0.16f - vec3(0.0f, 0.14f, 0.0f), v = throwVelocity(p);
        for (int i = 1; i <= 9; ++i) {
            float t = 0.034f * i;
            r.draw(m_dotMesh, m_place * translate(p + v * t - vec3(0.0f, 0.5f * GRAVITY * t * t, 0.0f)) * scale(1.1f - 0.07f * i));
        }
    }
}
