#include "people/Crowd.h"
#include "core/Config.h"
#include "core/Parallel.h"
#include "gfx/Renderer.h"
#include "rides/Ride.h"

namespace {
const float PERSONAL_SPACE = 0.75f;     // people closer than this step aside (m)
const float BODY_RADIUS = 0.24f;
const float CLOSE_DISTANCE = 4.5f;       // full detail: face, fingers, laces
const float MIDDLE_DISTANCE = 13.0f, FAR_DISTANCE = 35.0f;
const float DRAW_DISTANCE = 120.0f;
const float SHADOW_DISTANCE = 40.0f;

float wrapAngle(float a) { return wrapf(a + PI, TWO_PI) - PI; }
float yawOf(const vec3& d) { return std::atan2(-d.x, -d.z); }     // rotateY(yaw) * (0,0,-1) = d
}

// ------------------------------------------------------------------- setup --
void Crowd::buildModels() {
    typedef PersonStyle P;
    const vec3 skin[5] = {rgb(222, 180, 156), rgb(204, 158, 128), rgb(172, 125, 96), rgb(130, 90, 68), rgb(92, 64, 50)};
    const vec3 black = rgb(30, 25, 23), brown = rgb(74, 48, 32), chestnut = rgb(104, 62, 38), blond = rgb(188, 150, 92), gray = rgb(158, 156, 152);
    const vec3 jeans = rgb(58, 76, 108), darkJeans = rgb(38, 46, 66), charcoal = rgb(52, 53, 58), khaki = rgb(150, 132, 102), olive = rgb(86, 90, 64);
    const vec3 white = rgb(222, 221, 216), tan = rgb(128, 88, 58), dark = rgb(40, 38, 40);
    const float TEE = 0.17f, HALF = 0.24f, LONG = 0.505f;
    const PersonStyle styles[] = {
        // skin    hair      shirt               trousers/skirt      shoes  hair style   bottom      sleeve female build  cap    glasses backpack beard child  shirt cloth, bottom cloth
        {skin[0], brown,    rgb(150, 54, 50),   jeans,              white, P::Short,    P::Trousers, TEE,  false, 0.30f, false, false, false, false, false, P::Plain, P::Denim},
        {skin[1], black,    rgb(228, 224, 214), rgb(136, 58, 78),   tan,   P::Long,     P::Skirt,    TEE,  true,  0.15f, false, false, false, false, false, P::Stripes, P::Plain},
        {skin[2], black,    rgb(66, 108, 88),   khaki,              tan,   P::Short,    P::Trousers, LONG, false, 0.45f, false, false, false, true,  false, P::Checks, P::Plain},
        {skin[0], blond,    rgb(122, 156, 184), darkJeans,          white, P::Ponytail, P::Trousers, TEE,  true,  0.10f, false, false, true,  false, false, P::Plain, P::Denim},
        {skin[4], black,    rgb(206, 162, 74),  charcoal,           white, P::Curly,    P::Trousers, TEE,  false, 0.25f, false, false, false, false, false, P::Plain, P::Plain},
        {skin[1], black,    rgb(70, 74, 88),    olive,              white, P::Short,    P::Shorts,   HALF, false, 0.55f, true,  false, true,  false, false, P::Plain, P::Plain},
        {skin[3], black,    rgb(184, 104, 72),  darkJeans,          tan,   P::Bun,      P::Trousers, LONG, true,  0.35f, false, false, false, false, false, P::Knit, P::Denim},
        {skin[0], gray,     rgb(134, 146, 134), khaki,              tan,   P::Thin,     P::Trousers, LONG, false, 0.95f, false, true,  false, false, false, P::Knit, P::Plain},
        {skin[4], black,    rgb(116, 78, 128),  jeans,              white, P::Curly,    P::Trousers, TEE,  true,  0.30f, false, false, false, false, false, P::Stripes, P::Denim},
        {skin[2], black,    rgb(58, 88, 132),   charcoal,           dark,  P::Short,    P::Trousers, TEE,  false, 0.10f, false, true,  false, false, false, P::Plain, P::Plain},
        {skin[0], chestnut, rgb(202, 140, 144), rgb(78, 92, 88),    white, P::Long,     P::Skirt,    LONG, true,  0.25f, false, false, false, false, false, P::Knit, P::Plain},
        {skin[1], brown,    rgb(216, 214, 206), jeans,              dark,  P::Short,    P::Trousers, LONG, false, 0.20f, false, false, true,  true,  false, P::Checks, P::Denim},
        {skin[2], black,    rgb(48, 116, 118),  khaki,              white, P::Ponytail, P::Shorts,   TEE,  true,  0.20f, false, true,  false, false, false, P::Plain, P::Plain},
        // children
        {skin[0], blond,    rgb(196, 78, 62),   jeans,              white, P::Short,    P::Shorts,   HALF, false, 0.10f, false, false, false, false, true, P::Stripes, P::Denim},
        {skin[1], black,    rgb(224, 184, 82),  rgb(92, 74, 126),   white, P::Ponytail, P::Skirt,    TEE,  true,  0.10f, false, false, false, false, true, P::Plain, P::Plain},
        {skin[3], black,    rgb(84, 142, 186),  olive,              white, P::Curly,    P::Trousers, TEE,  false, 0.10f, false, false, false, false, true, P::Plain, P::Plain},
        {skin[2], brown,    rgb(110, 162, 104), darkJeans,          white, P::Long,     P::Trousers, LONG, true,  0.10f, false, false, false, false, true, P::Knit, P::Denim},
    };
    const int count = (int)(sizeof(styles) / sizeof(styles[0]));
    // Sculpting takes time, so the figures are computed on all processor cores.
    std::vector<PersonShape> shapes(count * PersonModel::DETAIL_LEVELS);
    parallelFor(count, [&](int i) { PersonModel::sculpt(styles[i], &shapes[i * PersonModel::DETAIL_LEVELS]); });
    for (int i = 0; i < count; ++i) {
        m_models.push_back(std::unique_ptr<PersonModel>(new PersonModel()));
        m_models.back()->upload(&shapes[i * PersonModel::DETAIL_LEVELS]);
        if (!styles[i].child) ++m_adults;
    }
}

// Deals the models out in turn (step 5 has no common factor with the number of adults),
// so neighbours never look the same. Children come after the adults in the list.
int Crowd::nextModel(bool child) {
    if (child) {
        m_lastChild = (m_lastChild + 1) % ((int)m_models.size() - m_adults);
        return m_adults + m_lastChild;
    }
    m_lastModel = (m_lastModel + 5) % m_adults;
    return m_lastModel;
}

int Crowd::detailFor(const Renderer& r, float dist) {
    if (r.isShadowPass()) return dist < MIDDLE_DISTANCE ? 2 : 3;     // shadows are soft, a coarse mesh is enough
    return dist < CLOSE_DISTANCE ? 0 : (dist < MIDDLE_DISTANCE ? 1 : (dist < FAR_DISTANCE ? 2 : 3));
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
    Fixed f = {eye * translate(0.0f, -PersonModel::HIP_TO_EYE, 0.05f), eye.translation(), nextModel(), true, m_rng.range(0.0f, 10.0f), PosedBones()};
    m_fixed.push_back(f);
}

void Crowd::addStanding(const vec3& pos, float yaw) {
    if (m_models.empty()) buildModels();
    Fixed f = {translate(pos) * rotateY(yaw), pos, nextModel(), false, m_rng.range(0.0f, 10.0f), PosedBones()};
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
            bool child = m_rng.next01() < 0.35f;
            c.size = child ? m_rng.range(0.60f, 0.76f) : m_rng.range(0.92f, 1.04f);
            c.model = nextModel(child);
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
    updatePoses();
}

void Crowd::updatePoses() {
    for (size_t i = 0; i < m_walkers.size(); ++i) {
        Walker& w = m_walkers[i];
        if (distance(w.pos, m_viewer) > DRAW_DISTANCE) continue;
        Pose p = walkPose(w.phase, w.amount);
        if (w.amount < 0.98f) p = mix(idlePose(m_time, w.gaze), p, w.amount);
        else p.headYaw = 0.45f * std::sin(0.45f * m_time + w.gaze) * std::sin(0.17f * m_time + 2.0f * w.gaze);
        w.bones.set(p);
    }
    for (size_t i = 0; i < m_fixed.size(); ++i) {
        Fixed& f = m_fixed[i];
        if (distance(f.pos, m_viewer) > DRAW_DISTANCE) continue;
        Pose p = f.sitting ? sittingPose() : idlePose(m_time, f.gaze);
        if (f.sitting) p.headYaw = 0.6f * std::sin(0.31f * m_time + f.gaze) * std::sin(0.13f * m_time + 2.0f * f.gaze);
        f.bones.set(p);
    }
    if (m_riderBones[0].hipHeight == 0.0f) {         // these never change
        m_riderBones[0].set(sittingPose());
        m_riderBones[1].set(armsUpPose());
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
        m_models[w.model]->draw(r, walkerMatrix(w), w.bones, detailFor(r, dist));
    }
    for (size_t i = 0; i < m_fixed.size(); ++i) {
        const Fixed& f = m_fixed[i];
        float dist = distance(f.pos, m_viewer);
        if (dist > range || !r.isVisible(f.pos - all, f.pos + top)) continue;
        if (f.sitting) m_models[f.model]->drawSitting(r, f.root, f.bones, true, detailFor(r, dist));
        else           m_models[f.model]->draw(r, f.root, f.bones, detailFor(r, dist));
    }
    for (size_t i = 0; i < m_riders.size(); ++i) {
        const Rider& p = m_riders[i];
        if (p.mainSeat && m_ctx.playerRide == p.ride && m_ctx.playerSeat == p.seat) continue;   // the player sits here
        mat4 M = p.ride->seatMatrix(p.seat) * p.local;
        vec3 c = M.translation();
        float dist = distance(c, m_viewer);
        if (dist > DRAW_DISTANCE || !r.isVisible(c - all, c + all)) continue;
        bool cheering = p.raiseArms && p.ride->state() == RideState::Running;
        m_models[p.model]->drawSitting(r, M, m_riderBones[cheering ? 1 : 0], p.shins, detailFor(r, dist));
    }
}
