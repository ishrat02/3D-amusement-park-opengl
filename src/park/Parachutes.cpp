#include "park/Parachutes.h"
#include "gfx/Renderer.h"
#include "people/Crowd.h"
#include "people/PlayerHands.h"

using namespace Materials;

namespace {
const int   CELLS = 9;
const float ARC = 6.2f, HALF_ANGLE = radians(41.0f), CHORD = 2.7f, THICK = 0.36f;    // the wing is bent around the person
const float SPEED = 6.5f, SINK = 2.4f, TURN_RATE = 0.62f;                            // m/s, m/s, rad/s
const vec3  RISER(0.215f, 0.98f, 0.02f), SHOULDER(0.135f, 0.500f, 0.02f);
const float TOP = 122.0f;

float wrapAngle(float a) { return wrapf(a + PI, TWO_PI) - PI; }

// Point of the wing: s = -1 .. 1 along the span, c = 0 (nose) .. 1 (tail), upper or lower skin.
vec3 wing(float s, float c, bool upper) {
    const float cell = 0.5f * (s + 1.0f) * CELLS, inCell = cell - std::floor(cell);
    const float puff = std::sqrt(maxf(0.0f, 4.0f * inCell * (1.0f - inCell)));               // the air blows every cell up
    const float narrow = 1.0f - 0.16f * s * s * s * s;
    const float profile = 1.9f * (std::sqrt(c + 0.004f) - c * 0.98f) * (1.0f - 0.35f * c);   // thick near the nose, thin at the tail
    float h = upper ? 0.62f * profile * THICK + 0.10f * puff * minf(1.0f, 6.0f * (1.0f - c)) : -0.38f * profile * THICK - 0.05f * puff * minf(1.0f, 6.0f * (1.0f - c));
    const float a = s * HALF_ANGLE, r = ARC + h;
    return vec3(r * std::sin(a), r * std::cos(a), (c - 0.36f) * CHORD * narrow);
}

vec3 handAt(int side, float pull) {
    return vec3((side ? 1.0f : -1.0f) * (0.30f + 0.08f * pull), 0.90f - 0.42f * pull, -0.10f - 0.05f * pull);
}
}

void Parachutes::build() {
    const vec3 colors[COUNT][3] = {{rgb(226, 50, 44), rgb(250, 200, 48), rgb(246, 244, 238)}, {rgb(36, 96, 196), rgb(244, 246, 248), rgb(64, 180, 214)},
                                   {rgb(64, 160, 76), rgb(248, 214, 60), rgb(30, 92, 68)}, {rgb(238, 92, 36), rgb(74, 44, 130), rgb(250, 206, 60)}};
    for (int k = 0; k < COUNT; ++k) {
        MeshBuilder b;
        const int U = CELLS * 5, V = 12;
        for (int skin = 0; skin < 2; ++skin)
            for (int cell = 0; cell < CELLS; ++cell) {
                const int band = std::abs(cell - CELLS / 2);
                Material m = fabric(colors[k][band == 0 ? 2 : (band % 2 ? 0 : 1)] * (skin ? 0.82f : 1.0f));
                const unsigned int first = (unsigned int)b.vertices.size();
                for (int i = 0; i <= 5; ++i)
                    for (int j = 0; j <= V; ++j) {
                        const float s = clampf(2.0f * (cell * 5 + minf(maxf((float)i, 0.004f), 4.996f)) / U - 1.0f, -0.9999f, 0.9999f), c = std::pow((float)j / V, 1.5f), e = 0.002f;
                        const vec3 du = wing(minf(s + e, 0.9999f), c, !skin) - wing(maxf(s - e, -0.9999f), c, !skin), dv = wing(s, minf(1.0f, c + e), !skin) - wing(s, maxf(0.0f, c - e), !skin);
                        vec3 n = normalize(cross(dv, du));
                        const vec3 p = wing(s, c, !skin);
                        if (dot(n, vec3(p.x, p.y, 0.0f)) * (skin ? -1.0f : 1.0f) < 0.0f) n = n * -1.0f;
                        b.addVertex(p, n, m, vec3(p.x, p.z, 0.0f));
                    }
                for (int i = 0; i < 5; ++i)
                    for (int j = 0; j < V; ++j) {
                        const unsigned int a = first + i * (V + 1) + j, c = a + V + 1;
                        b.addTriangle(a, c, c + 1);
                        b.addTriangle(a, c + 1, a + 1);
                    }
            }
        // ribs at both ends close the wing
        for (int side = -1; side <= 1; side += 2)
            for (int j = 0; j < V; ++j) {
                const float s = side * 0.9999f, c0 = std::pow((float)j / V, 1.5f), c1 = std::pow((float)(j + 1) / V, 1.5f);
                const Material m = fabric(colors[k][1]);
                const vec3 n(side * 0.8f, -0.5f, 0.0f);
                const unsigned int a = b.addVertex(wing(s, c0, true), n, m);
                b.addVertex(wing(s, c1, true), n, m);
                b.addVertex(wing(s, c1, false), n, m);
                b.addVertex(wing(s, c0, false), n, m);
                b.addTriangle(a, a + 1, a + 2);
                b.addTriangle(a, a + 2, a + 3);
            }
        // lines: from every second rib to a knot, from there to the riser of that side
        const Material cord = fabric(rgb(216, 214, 206)), web = fabric(rgb(38, 40, 46));
        for (int side = 0; side < 2; ++side) {
            const float sign = side ? 1.0f : -1.0f;
            const vec3 riser(sign * RISER.x, RISER.y, RISER.z);
            for (int rib = 0; rib <= CELLS / 2; ++rib) {
                const float s = clampf(sign * (rib * 2.0f + 1.0f) / CELLS, -0.999f, 0.999f);
                for (int row = 0; row < 4; ++row) {
                    const vec3 at = wing(s, 0.10f + 0.24f * row, false), from = riser + vec3(0.0f, 0.0f, -0.05f + 0.035f * row);
                    b.addTube(from, at, 0.0042f, cord, 4, false);
                }
            }
            for (int row = 0; row < 2; ++row)
                b.addTube(vec3(sign * SHOULDER.x, SHOULDER.y, SHOULDER.z), riser + vec3(0.0f, 0.0f, -0.045f + 0.09f * row), 0.0125f, web, 6, true);
        }
        // slider: the piece of cloth that slows down the opening
        b.addBox(translate(0.0f, 1.62f, 0.02f) * scale(0.66f, 0.012f, 0.40f), fabric(colors[k][0] * 0.9f));
        m_canopy[k].upload(b);
    }
    MeshBuilder pack;                                         // container on the back
    const Material bag = fabric(rgb(44, 48, 60)), strap = fabric(rgb(30, 32, 38));
    pack.addSphere(translate(0.0f, 0.300f, 0.185f) * rotateX(-0.06f) * scale(0.31f, 0.50f, 0.17f), bag, 18, 12);
    for (int side = -1; side <= 1; side += 2)
        pack.addTube(vec3(side * 0.10f, 0.470f, 0.150f), vec3(side * SHOULDER.x, SHOULDER.y + 0.02f, SHOULDER.z), 0.018f, strap, 7, true);
    m_pack.upload(pack);
    MeshBuilder line;                                         // unit length along +Y
    line.addTube(vec3(0.0f), vec3(0, 1, 0), 0.0042f, fabric(rgb(240, 206, 60)), 4, false);
    m_line.upload(line);

    for (int i = 0; i < GUESTS; ++i) {
        Flight& f = m_flights[i];
        const float a = 2.1f * i;
        start(f, vec3(34.0f * std::cos(a), 62.0f + 21.0f * i, 10.0f + 34.0f * std::sin(a)), -a);
        f.open = 1.0f;
        f.age = 9.0f;
        f.model = 3 * i;
        f.spot = meadow() + vec3(4.0f * i, 0.0f, 14.0f * (i - 1) + 11.0f);
    }
    m_flights[PLAYER].active = false;
}

void Parachutes::start(Flight& f, const vec3& from, float yaw) const {
    f.active = true;
    f.pos = from;
    f.yaw = yaw;
    f.turn = f.bank = f.pitch = f.brake = 0.0f;
    f.speed = 3.0f;
    f.sink = 0.0f;
    f.open = f.age = 0.0f;
    f.landed = -1.0f;
}

void Parachutes::jump(const vec3& from, float yaw) {
    start(m_flights[PLAYER], from, yaw);
    m_steerForward = m_steerSide = 0.0f;
}

void Parachutes::steer(float forward, float side) { m_steerForward = forward; m_steerSide = side; }

void Parachutes::fly(Flight& f, float dt, float turn, float brake) const {
    f.age += dt;
    const float ground = m_ground ? m_ground(f.pos.x, f.pos.z) : 0.0f;
    f.turn = expApproach(f.turn, turn, 2.2f, dt);
    f.brake = expApproach(f.brake, brake, 2.5f, dt);
    for (int side = 0; side < 2; ++side) f.pull[side] = clampf(0.10f + 0.80f * maxf(0.0f, f.brake) + (side ? 0.62f : -0.62f) * f.turn, 0.0f, 1.0f) * f.open;
    // free fall for a moment, then the canopy opens and catches the person
    f.open = smoothstep(2.0f, 3.6f, f.age);
    const float fast = maxf(0.0f, -f.brake), slow = maxf(0.0f, f.brake);
    const float speed = SPEED + 3.6f * fast - 3.2f * slow;
    const float sink = SINK + 1.9f * fast - 0.8f * slow + 1.1f * f.turn * f.turn;
    if (f.open <= 0.0f) f.sink += (9.81f - 0.012f * f.sink * f.sink) * dt;
    else f.sink = expApproach(f.sink, sink, 2.6f * f.open + 0.3f, dt);
    f.speed = expApproach(f.speed, speed * maxf(f.open, 0.4f), 1.6f, dt);
    f.yaw = wrapAngle(f.yaw - TURN_RATE * f.turn * f.open * dt);
    f.bank = expApproach(f.bank, -0.42f * f.turn * f.open, 3.0f, dt);
    f.pitch = expApproach(f.pitch, 0.16f * slow - 0.14f * fast, 2.5f, dt);
    const vec3 ahead(-std::sin(f.yaw), 0.0f, -std::cos(f.yaw));
    f.pos += ahead * (f.speed * dt) - vec3(0.0f, f.sink * dt, 0.0f);
    if (m_avoid) f.pos = m_avoid(f.pos, dt);
    const float legs = 0.80f;                                 // hips above the ground at the touch-down
    if (f.pos.y <= ground + legs) { f.pos.y = ground + legs; f.landed = 0.0f; }
}

void Parachutes::update(float dt) {
    m_time += dt;
    for (int i = 0; i < GUESTS; ++i) {
        Flight& f = m_flights[i];
        if (f.landed >= 0.0f) {
            f.landed += dt;
            f.bank = expApproach(f.bank, 0.0f, 3.0f, dt);
            f.pitch = expApproach(f.pitch, 0.0f, 3.0f, dt);
            if (f.landed > 11.0f) start(f, vec3(38.0f * std::cos(2.1f * i + 0.7f * m_time), TOP, 10.0f + 38.0f * std::sin(2.1f * i + 0.7f * m_time)), m_time);
        } else {
            // where to: a wide circle over the park, then the meadow; over the meadow small circles
            const float height = f.pos.y;
            vec3 to = f.spot - f.pos; to.y = 0.0f;
            const float away = length(to), glide = 2.6f * height;
            float turn = 0.0f;
            if (glide > away + 95.0f) {
                const vec3 out = f.pos - vec3(0.0f, f.pos.y, 10.0f);
                const float r = maxf(length(out), 1.0f);
                const vec3 along = normalize(vec3(-out.z, 0.0f, out.x) / r - out * ((r - 40.0f) / (30.0f * r)));
                turn = clampf(-2.0f * wrapAngle(std::atan2(-along.x, -along.z) - f.yaw), -0.7f, 0.7f);
            } else if (away > 13.0f || glide < 22.0f) {
                turn = away > 3.0f && height > 2.5f ? clampf(-1.6f * wrapAngle(std::atan2(-to.x, -to.z) - f.yaw), -0.9f, 0.9f) : 0.0f;
            } else turn = 0.85f;
            fly(f, dt, turn, height < 4.5f ? 1.0f : 0.0f);
        }
        const float stand = f.landed < 0.0f ? 0.0f : smoothstep(0.0f, 0.7f, f.landed);
        Pose p = chutePose(f.pull[0], f.pull[1], lerpf(0.62f, 0.25f, smoothstep(8.0f, 2.0f, f.pos.y)));
        const float swing = f.landed < 0.0f ? 0.05f * std::sin(1.3f * m_time + 2.0f * i) : 0.0f;
        p.hip[0] += swing; p.hip[1] -= swing;
        p.headYaw = 0.35f * std::sin(0.37f * m_time + 1.9f * i);
        p.headPitch = f.landed < 0.0f ? -0.18f : 0.0f;
        if (stand > 0.0f) p = mix(p, idlePose(m_time, 1.3f + i), stand);
        f.bones.set(p);
        if (f.landed >= 0.0f) f.pos.y = lerpf(f.pos.y, (m_ground ? m_ground(f.pos.x, f.pos.z) : 0.0f) + f.bones.hipHeight, stand);
    }
    Flight& me = m_flights[PLAYER];
    if (me.active && me.landed < 0.0f) {
        fly(me, dt, m_steerSide, -m_steerForward);
        me.bones.set(chutePose(me.pull[0], me.pull[1], 1.10f));
    }
}

mat4 Parachutes::hips(const Flight& f) const {
    return translate(f.pos) * rotateY(f.yaw) * rotateZ(f.bank) * rotateX(f.pitch);
}
mat4 Parachutes::hips(int who) const { return hips(m_flights[who]); }
mat4 Parachutes::head(int who) const { return hips(m_flights[who]) * m_flights[who].bones.head; }

mat4 Parachutes::canopy(const Flight& f) const {
    mat4 M = hips(f);
    if (f.landed >= 0.0f) {                                   // falls down behind the person and loses its air
        const float down = smoothstep(0.2f, 2.0f, f.landed);
        M = M * translate(0.0f, 0.15f * down, 0.0f) * rotateX(1.62f * down) * scale(1.0f - 0.25f * down, 1.0f, 1.0f - 0.88f * down);
    } else if (f.open < 1.0f) {                               // a narrow bundle spreads out
        M = M * translate(0.0f, 0.9f, 0.0f) * scale(0.10f + 0.90f * f.open, 0.55f + 0.45f * f.open, 0.20f + 0.80f * f.open) * translate(0.0f, -0.9f, 0.0f);
    }
    return M;
}

void Parachutes::draw(Renderer& r, const Crowd& crowd, const PlayerHands& hands) const {
    for (int i = 0; i < COUNT; ++i) {
        const Flight& f = m_flights[i];
        if (!f.active || !r.isVisible(f.pos - vec3(8.0f, 2.0f, 8.0f), f.pos + vec3(8.0f, 9.0f, 8.0f))) continue;
        const mat4 M = hips(f);
        if (f.open > 0.0f) {
            r.draw(m_canopy[i], canopy(f));
            // the steering lines run from the hands to the tail of the wing
            for (int side = 0; side < 2 && f.landed < 0.0f; ++side) {
                const vec3 from = handAt(side, f.pull[side]) + vec3(0.0f, 0.03f, 0.0f), way = wing(side ? 0.62f : -0.62f, 0.985f, false) - from;
                const vec3 up = normalize(way), right = normalize(cross(up, vec3(0, 0, 1)));
                r.draw(m_line, M * frameMatrix(from, right, up, cross(up, right)) * scale(1.0f, length(way), 1.0f));
            }
        }
        if (i == PLAYER) {
            hands.drawFlying(r, M, f.bones, !headless);
            if (!headless) r.draw(m_pack, M);
        } else {
            crowd.drawFigure(r, f.model, M, f.bones);
            r.draw(m_pack, M);
        }
    }
}
