#include "people/Crowd.h"
#include "core/Config.h"
#include "gfx/Renderer.h"
#include "rides/Ride.h"

namespace {
const float PERSONAL_SPACE = 0.75f;     // people closer than this step aside (m)
const float BODY_RADIUS = 0.24f;
const float ARTICULATED_DISTANCE = 28.0f;
const float DRAW_DISTANCE = 120.0f;
const float SHADOW_DISTANCE = 40.0f;

float wrapAngle(float a) { return wrapf(a + PI, TWO_PI) - PI; }
float yawOf(const vec3& d) { return std::atan2(-d.x, -d.z); }     // rotateY(yaw) * (0,0,-1) = d
}

// ------------------------------------------------------------------- setup --
void Crowd::buildModels() {
    const vec3 skin[4] = {rgb(236, 188, 155), rgb(205, 150, 112), rgb(150, 100, 70), rgb(98, 64, 46)};
    const vec3 black = rgb(28, 24, 22), brown = rgb(78, 50, 32), blond = rgb(196, 156, 92), gray = rgb(150, 148, 145);
    const vec3 jeans = rgb(52, 72, 112), dark = rgb(45, 46, 54), khaki = rgb(158, 138, 104);
    const vec3 whiteShoe = rgb(215, 215, 212), brownShoe = rgb(72, 46, 32), blackShoe = rgb(30, 30, 32);
    const PersonStyle styles[] = {
        // skin    hair   shirt               trousers/skirt      shoes      hair style  skirt
        {skin[0], brown, rgb(188, 52, 48),   jeans,              whiteShoe, 0, false},
        {skin[1], black, rgb(236, 232, 222), rgb(172, 62, 92),   brownShoe, 1, true},
        {skin[2], black, rgb(62, 122, 88),   khaki,              brownShoe, 0, false},
        {skin[3], black, rgb(228, 176, 62),  dark,               whiteShoe, 2, false},
        {skin[0], blond, rgb(92, 148, 196),  dark,               blackShoe, 1, false},
        {skin[1], brown, rgb(72, 76, 92),    jeans,              whiteShoe, 2, false},
        {skin[2], black, rgb(206, 116, 72),  rgb(56, 74, 104),   brownShoe, 1, true},
        {skin[0], gray,  rgb(142, 152, 128), khaki,              brownShoe, 0, false},
        {skin[3], black, rgb(126, 74, 142),  jeans,              whiteShoe, 1, false},
        {skin[1], black, rgb(48, 98, 158),   khaki,              blackShoe, 0, false},
        {skin[0], brown, rgb(226, 138, 160), rgb(70, 92, 84),    whiteShoe, 1, true},
        {skin[2], brown, rgb(222, 222, 216), dark,               whiteShoe, 2, false},
    };
    for (size_t i = 0; i < sizeof(styles) / sizeof(styles[0]); ++i) {
        m_models.push_back(std::unique_ptr<PersonModel>(new PersonModel()));
        m_models.back()->build(styles[i]);
    }
}

int Crowd::addNode(float x, float z, float spread) {
    Node n;
    n.pos = vec3(x, 0.0f, z);
    n.spread = spread;
    m_nodes.push_back(n);
    return (int)m_nodes.size() - 1;
}

void Crowd::connect(int a, int b) {
    m_nodes[a].next.push_back(b);
    m_nodes[b].next.push_back(a);
}

void Crowd::addObstacle(const vec3& center, float radius) {
    Obstacle o = {center, radius};
    m_obstacles.push_back(o);
}

void Crowd::addSitting(const mat4& eye) {
    if (m_models.empty()) buildModels();
    Fixed f = {eye * translate(0.0f, -PersonModel::HIP_TO_EYE, 0.05f), eye.translation(), nextModel(), true, m_rng.range(0.0f, 10.0f)};
    m_fixed.push_back(f);
}

void Crowd::addStanding(const vec3& pos, float yaw) {
    if (m_models.empty()) buildModels();
    Fixed f = {translate(pos) * rotateY(yaw), pos, nextModel(), false, m_rng.range(0.0f, 10.0f)};
    m_fixed.push_back(f);
}

void Crowd::addRiders(const Ride* ride, float seatOffsetY, bool shins, bool raiseArms) {
    if (cfg.riderFill <= 0.0f) return;
    if (m_models.empty()) buildModels();
    for (int seat = 0; seat < ride->seatCount(); ++seat) {
        const std::vector<mat4> companions = ride->companionSeats(seat);
        for (int c = -1; c < (int)companions.size(); ++c) {
            if (m_rng.next01() > cfg.riderFill) continue;
            Rider r;
            r.ride = ride;
            r.seat = seat;
            r.mainSeat = c < 0;
            r.local = (c < 0 ? mat4() : companions[c]) * translate(0.0f, seatOffsetY - PersonModel::HIP_TO_EYE, 0.05f);
            r.model = nextModel();
            r.shins = shins;
            r.raiseArms = raiseArms && m_rng.next01() < 0.5f;
            m_riders.push_back(r);
        }
    }
}

void Crowd::populate(int count) {
    if (count <= 0 || m_nodes.empty()) return;
    if (m_models.empty()) buildModels();
    while ((int)m_walkers.size() < count) {
        // a group of one to three people starts somewhere on a random edge
        int leader = (int)m_walkers.size();
        Walker w;
        w.from = (int)(m_rng.nextUInt() >> 8) % (int)m_nodes.size();
        w.to = w.from;
        chooseNext(w);
        w.pos = mix(m_nodes[w.from].pos, w.target, m_rng.next01());
        w.yaw = yawOf(w.target - w.pos);
        w.speed = m_rng.range(0.95f, 1.45f);
        w.size = m_rng.range(0.94f, 1.05f);
        w.model = nextModel();
        w.phase = m_rng.range(0.0f, TWO_PI);
        w.gaze = m_rng.range(0.0f, 20.0f);
        m_walkers.push_back(w);
        int companions = m_rng.next01() < 0.45f ? 0 : (m_rng.next01() < 0.7f ? 1 : 2);
        for (int i = 0; i < companions && (int)m_walkers.size() < count; ++i) {
            Walker c = w;
            c.leader = leader;
            c.side = i == 0 ? 0.85f : -0.85f;
            c.size = m_rng.next01() < 0.35f ? m_rng.range(0.66f, 0.80f) : m_rng.range(0.92f, 1.04f);   // some are children
            c.model = nextModel();
            c.phase = m_rng.range(0.0f, TWO_PI);
            c.gaze = m_rng.range(0.0f, 20.0f);
            c.pos = w.pos + transformVector(rotateY(w.yaw), vec3(c.side, 0.0f, 0.0f));
            m_walkers.push_back(c);
        }
    }
}

// -------------------------------------------------------------- simulation --
// Continues to a random neighbour of the way point just reached; turns back only at a dead end.
void Crowd::chooseNext(Walker& w) {
    int here = w.to, previous = w.from;
    const Node& n = m_nodes[here];
    if (n.next.empty()) return;
    int pick = n.next[(m_rng.nextUInt() >> 8) % n.next.size()];
    for (int tries = 0; tries < 8 && pick == previous && n.next.size() > 1; ++tries)
        pick = n.next[(m_rng.nextUInt() >> 8) % n.next.size()];
    w.from = here;
    w.to = pick;
    const Node& t = m_nodes[pick];
    float a = m_rng.range(0.0f, TWO_PI), d = t.spread * std::sqrt(m_rng.next01());
    w.target = t.pos + vec3(std::cos(a) * d, 0.0f, std::sin(a) * d);
}

void Crowd::update(float dt, const vec3& playerPos) {
    m_time += dt;
    m_viewer = playerPos;
    const bool playerOnFoot = !m_ctx.playerIsRiding && playerPos.y < 4.0f;

    for (size_t i = 0; i < m_walkers.size(); ++i) {
        Walker& w = m_walkers[i];
        vec3 wish(0.0f);
        float idleYaw = w.yaw;
        if (w.leader >= 0) {
            // companion: keep the place beside the leader
            const Walker& l = m_walkers[w.leader];
            vec3 place = l.pos + transformVector(rotateY(l.yaw), vec3(w.side, 0.0f, 0.15f));
            vec3 d = place - w.pos; d.y = 0.0f;
            float dist = length(d);
            if (dist > 0.18f) wish = d * (minf(dist * 1.6f + length(l.vel) * 0.9f, l.speed * 1.45f) / dist);
            idleYaw = l.yaw;
        } else if (w.wait > 0.0f) {
            w.wait -= dt;
            if (w.wait <= 0.0f) chooseNext(w);
        } else {
            vec3 d = w.target - w.pos; d.y = 0.0f;
            float dist = length(d);
            if (dist < 0.5f) {
                if (m_nodes[w.to].next.size() == 1) w.wait = m_rng.range(5.0f, 14.0f);   // end of the path: look around
                else chooseNext(w);
            } else {
                wish = d * (w.speed / dist);
            }
        }

        // separation: move away from close people and slightly to one side, so that two
        // people walking towards each other do not block each other
        vec3 push(0.0f);
        for (size_t k = 0; k <= m_walkers.size(); ++k) {
            if (k == i || (k == m_walkers.size() && !playerOnFoot)) continue;
            bool isPlayer = k == m_walkers.size();
            vec3 d = w.pos - (isPlayer ? playerPos : m_walkers[k].pos); d.y = 0.0f;
            float range = isPlayer ? PERSONAL_SPACE + 0.35f : PERSONAL_SPACE;
            float dist = length(d);
            if (dist >= range || dist < 1e-4f) continue;
            vec3 away = d / dist;
            vec3 aside(away.z, 0.0f, -away.x);
            push += (away + aside * 0.5f) * ((range - dist) / range * 2.2f);
        }
        vec3 desired = wish + push;
        float limit = maxf(length(wish), 0.8f) * 1.3f, len = length(desired);
        if (len > limit) desired = desired * (limit / len);
        w.vel = w.vel + (desired - w.vel) * (1.0f - std::exp(-6.0f * dt));
        w.pos += w.vel * dt;
        for (size_t k = 0; k < m_obstacles.size(); ++k) {
            vec3 d = w.pos - m_obstacles[k].center; d.y = 0.0f;
            float dist = length(d), minDist = m_obstacles[k].radius + BODY_RADIUS;
            if (dist < minDist && dist > 1e-4f) w.pos += d * ((minDist - dist) / dist);   // slide around it
        }
        if (m_ground) w.pos.y = expApproach(w.pos.y, m_ground(w.pos.x, w.pos.z), 14.0f, dt);

        // facing direction and walk cycle follow the real movement: no sliding feet
        float v = length(vec3(w.vel.x, 0.0f, w.vel.z));
        float goal = v > 0.25f ? yawOf(w.vel) : idleYaw;
        w.yaw += wrapAngle(goal - w.yaw) * (1.0f - std::exp(-5.0f * dt));
        w.amount = expApproach(w.amount, smoothstep01(clampf(v / 0.7f, 0.0f, 1.0f)), 8.0f, dt);
        w.phase = wrapf(w.phase + TWO_PI * v * dt / (PersonModel::STRIDE * w.size), TWO_PI);
    }
}

vec3 Crowd::resolvePlayer(const vec3& p, float radius) const {
    vec3 out = p;
    for (size_t i = 0; i < m_walkers.size(); ++i) {
        vec3 d = out - m_walkers[i].pos; d.y = 0.0f;
        float dist = length(d), minDist = radius + BODY_RADIUS;
        if (dist < minDist && dist > 1e-4f) out += d * ((minDist - dist) / dist);
    }
    return out;
}

// ----------------------------------------------------------------- drawing --
mat4 Crowd::walkerMatrix(const Walker& w) const {
    return translate(w.pos) * rotateY(w.yaw) * scale(w.size);
}

void Crowd::draw(Renderer& r) const {
    const float range = r.isShadowPass() ? SHADOW_DISTANCE : DRAW_DISTANCE;
    const vec3 extent(0.9f, 0.0f, 0.9f), top(0.9f, 2.1f, 0.9f), all(1.3f);

    for (size_t i = 0; i < m_walkers.size(); ++i) {
        const Walker& w = m_walkers[i];
        float dist = distance(w.pos, m_viewer);
        if (dist > range || !r.isVisible(w.pos - extent, w.pos + top)) continue;
        const PersonModel& model = *m_models[w.model];
        if (dist < ARTICULATED_DISTANCE && !r.isShadowPass()) {
            Pose p = walkPose(w.phase, w.amount);
            p.headYaw = 0.55f * std::sin(0.45f * m_time + w.gaze) * std::sin(0.17f * m_time + 2.0f * w.gaze);
            model.drawArticulated(r, walkerMatrix(w), p);
        } else {
            model.drawWalkFrame(r, walkerMatrix(w), w.phase, w.amount);
        }
    }
    for (size_t i = 0; i < m_fixed.size(); ++i) {
        const Fixed& f = m_fixed[i];
        float dist = distance(f.pos, m_viewer);
        if (dist > range || !r.isVisible(f.pos - all, f.pos + top)) continue;
        if (f.sitting) {
            m_models[f.model]->drawSitting(r, f.root, false, true);
        } else {
            Pose p = walkPose(0.0f, 0.0f);
            p.headYaw = 0.5f * std::sin(0.5f * m_time + f.gaze);
            p.shoulder[0] = p.shoulder[1] = 0.25f + 0.08f * std::sin(0.9f * m_time + f.gaze);
            p.elbow[0] = p.elbow[1] = 1.0f;
            m_models[f.model]->drawArticulated(r, f.root, p);
        }
    }
    for (size_t i = 0; i < m_riders.size(); ++i) {
        const Rider& p = m_riders[i];
        if (p.mainSeat && m_ctx.playerRide == p.ride && m_ctx.playerSeat == p.seat) continue;   // the player sits here
        mat4 M = p.ride->seatMatrix(p.seat) * p.local;
        vec3 c = M.translation();
        float dist = distance(c, m_viewer);
        if (dist > DRAW_DISTANCE || !r.isVisible(c - all, c + all)) continue;
        bool cheering = p.raiseArms && p.ride->state() == RideState::Running;
        m_models[p.model]->drawSitting(r, M, cheering, p.shins);
    }
}
