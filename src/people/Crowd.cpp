#include "people/Crowd.h"
#include <windows.h>
#undef near
#undef far
#include <algorithm>
#include "core/Config.h"
#include "core/Parallel.h"
#include "gfx/Renderer.h"
#include "park/Soda.h"
#include "rides/Ride.h"

namespace {
const float PERSONAL_SPACE = 0.75f;     // people closer than this step aside (m)
const float BODY_RADIUS = 0.24f, ELBOW_RADIUS = 0.31f;
const float CLOSE_DISTANCE = 4.5f;       // full detail: face, fingers, laces
const float MIDDLE_DISTANCE = 13.0f, FAR_DISTANCE = 35.0f;
const float DRAW_DISTANCE = 120.0f;
const float SHADOW_DISTANCE = 40.0f;
const float SODA_SHARE = 0.35f;            // so many people take soda instead of popcorn

float wrapAngle(float a) { return wrapf(a + PI, TWO_PI) - PI; }
float side01In(float dist) { return 1.0f - smoothstep(1.3f, 1.9f, dist); }      // close enough for a chat
float yawOf(const vec3& d) { return std::atan2(-d.x, -d.z); }     // rotateY(yaw) * (0,0,-1) = d
}

// ------------------------------------------------------------------- setup --
std::vector<PersonStyle> Crowd::styles() {
    typedef PersonStyle P;
    const vec3 skin[5] = {rgb(222, 180, 156), rgb(204, 158, 128), rgb(172, 125, 96), rgb(130, 90, 68), rgb(92, 64, 50)};
    const vec3 black = rgb(30, 25, 23), brown = rgb(74, 48, 32), chestnut = rgb(104, 62, 38), blond = rgb(188, 150, 92), gray = rgb(158, 156, 152);
    const vec3 jeans = rgb(58, 76, 108), darkJeans = rgb(38, 46, 66), charcoal = rgb(52, 53, 58), khaki = rgb(150, 132, 102), olive = rgb(86, 90, 64);
    const vec3 tan = rgb(128, 88, 58), dark = rgb(40, 38, 40);
    const float TEE = 0.17f, HALF = 0.24f, LONG = 0.505f;
    const PersonStyle all[] = {
        // skin    hair      shirt               trousers/skirt      shoes  hair style   bottom      sleeve female build  cap    glasses backpack beard child  shirt cloth, bottom cloth
        {skin[0], brown,    rgb(150, 54, 50),   jeans,              rgb(186, 48, 44), P::Short,    P::Trousers, TEE,  false, 0.30f, false, false, false, false, false, P::Plain, P::Denim},
        {skin[1], black,    rgb(228, 224, 214), rgb(136, 58, 78),   tan,   P::Long,     P::Skirt,    TEE,  true,  0.15f, false, false, false, false, false, P::Stripes, P::Plain},
        {skin[2], black,    rgb(66, 108, 88),   khaki,              tan,   P::Short,    P::Trousers, LONG, false, 0.45f, false, false, false, true,  false, P::Checks, P::Plain},
        {skin[0], blond,    rgb(122, 156, 184), darkJeans,          rgb(60, 92, 146), P::Ponytail, P::Trousers, TEE,  true,  0.10f, false, false, true,  false, false, P::Plain, P::Denim},
        {skin[4], black,    rgb(206, 162, 74),  charcoal,           rgb(200, 84, 48), P::Curly,    P::Trousers, TEE,  false, 0.25f, false, false, false, false, false, P::Plain, P::Plain},
        {skin[1], black,    rgb(70, 74, 88),    olive,              rgb(74, 82, 92), P::Short,    P::Shorts,   HALF, false, 0.55f, true,  false, true,  false, false, P::Plain, P::Plain},
        {skin[3], black,    rgb(184, 104, 72),  darkJeans,          tan,   P::Bun,      P::Trousers, LONG, true,  0.35f, false, false, false, false, false, P::Knit, P::Denim},
        {skin[0], gray,     rgb(134, 146, 134), khaki,              tan,   P::Thin,     P::Trousers, LONG, false, 0.95f, false, true,  false, false, false, P::Knit, P::Plain},
        {skin[4], black,    rgb(116, 78, 128),  jeans,              rgb(150, 60, 110), P::Curly,    P::Trousers, TEE,  true,  0.30f, false, false, false, false, false, P::Stripes, P::Denim},
        {skin[2], black,    rgb(58, 88, 132),   charcoal,           dark,  P::Short,    P::Trousers, TEE,  false, 0.10f, false, true,  false, false, false, P::Plain, P::Plain},
        {skin[0], chestnut, rgb(202, 140, 144), rgb(78, 92, 88),    rgb(120, 70, 74), P::Long,     P::Skirt,    LONG, true,  0.25f, false, false, false, false, false, P::Knit, P::Plain},
        {skin[1], brown,    rgb(216, 214, 206), jeans,              dark,  P::Short,    P::Trousers, LONG, false, 0.20f, false, false, true,  true,  false, P::Checks, P::Denim},
        {skin[2], black,    rgb(48, 116, 118),  khaki,              rgb(226, 120, 104), P::Ponytail, P::Shorts,   TEE,  true,  0.20f, false, true,  false, false, false, P::Plain, P::Plain},
        // children
        {skin[0], blond,    rgb(196, 78, 62),   jeans,              rgb(52, 96, 170), P::Short,    P::Shorts,   HALF, false, 0.10f, false, false, false, false, true, P::Stripes, P::Denim},
        {skin[1], black,    rgb(224, 184, 82),  rgb(92, 74, 126),   rgb(214, 92, 128), P::Ponytail, P::Skirt,    TEE,  true,  0.10f, false, false, false, false, true, P::Plain, P::Plain},
        {skin[3], black,    rgb(84, 142, 186),  olive,              rgb(204, 74, 44), P::Curly,    P::Trousers, TEE,  false, 0.10f, false, false, false, false, true, P::Plain, P::Plain},
        {skin[2], brown,    rgb(110, 162, 104), darkJeans,          rgb(92, 150, 128), P::Long,     P::Trousers, LONG, true,  0.10f, false, false, false, false, true, P::Knit, P::Denim},
    };
    return std::vector<PersonStyle>(all, all + sizeof(all) / sizeof(all[0]));
}

void Crowd::buildModels() {
    typedef PersonStyle P;
    const std::vector<PersonStyle> styles = Crowd::styles();
    const int count = (int)styles.size();
    // Sculpting takes time, so the figures are computed on all processor cores.
    const int LEVELS = PersonModel::DETAIL_LEVELS;
    std::vector<PersonShape> shapes(2 * count * LEVELS);              // first all standing, then the sitting ones
    parallelFor(2 * count, [&](int i) {
        const bool seated = i >= count;
        PersonModel::sculpt(styles[i % count], &shapes[i * LEVELS], seated);
    });
    for (int i = 0; i < count; ++i) {
        m_models.push_back(std::unique_ptr<PersonModel>(new PersonModel()));
        m_models.back()->upload(&shapes[i * LEVELS], &shapes[(count + i) * LEVELS]);
        if (!styles[i].child) ++m_adults;
        Traits t = {styles[i].female, styles[i].hair == P::Thin, styles[i].bottom == P::Skirt};
        m_traits.push_back(t);
    }
}

// The same people in warm clothes. The colour of the shirt stays, because the face depends on it.
unsigned long __stdcall Crowd::sculptWarm(void* crowd) {
    typedef PersonStyle P;
    Crowd& c = *static_cast<Crowd*>(crowd);
    std::vector<PersonStyle> styles = Crowd::styles();
    const int count = (int)styles.size(), LEVELS = PersonModel::DETAIL_LEVELS;
    for (int i = 0; i < count; ++i) {
        P& s = styles[i];
        s.warm = true;
        s.sleeve = 0.505f;
        if (s.bottom == P::Shorts) s.bottom = P::Trousers;
        if (s.shirtCloth != P::Checks) s.shirtCloth = P::Knit;
        s.cap = s.cap || (s.hair != P::Bun && (s.child || i % 3 != 0));       // hats for most of them
    }
    parallelFor(2 * count, [&](int i) { PersonModel::sculpt(styles[i % count], &c.m_warmShapes[i * LEVELS], i >= count); }, true);
    return 0;
}

void Crowd::dressFor(float cold, bool wait) {
    m_cold = cold;
    const size_t count = m_models.size();
    if (count == 0 || m_warmModels.size() == count || (cold <= 0.0f && !m_tailor)) return;
    if (!m_tailor) {
        m_warmShapes.assign(2 * count * PersonModel::DETAIL_LEVELS, PersonShape());
        m_tailor = CreateThread(nullptr, 0, sculptWarm, this, 0, nullptr);
        if (!m_tailor) return;
    }
    if (WaitForSingleObject(m_tailor, wait ? INFINITE : 0) != WAIT_OBJECT_0) return;
    do {                                                              // one figure per frame, so the picture does not stop
        const size_t i = m_warmModels.size(), LEVELS = PersonModel::DETAIL_LEVELS;
        m_warmModels.push_back(std::unique_ptr<PersonModel>(new PersonModel()));
        m_warmModels.back()->upload(&m_warmShapes[i * LEVELS], &m_warmShapes[(count + i) * LEVELS]);
    } while (wait && m_warmModels.size() < count);
    if (m_warmModels.size() < count) return;
    std::vector<PersonShape>().swap(m_warmShapes);
    CloseHandle(m_tailor);
    m_tailor = nullptr;
}

Crowd::~Crowd() {
    if (!m_tailor) return;
    WaitForSingleObject(m_tailor, INFINITE);
    CloseHandle(m_tailor);
}

const PersonModel& Crowd::figure(int model) const {
    const bool warm = m_warmModels.size() == m_models.size() && m_cold > 0.25f + 0.6f * model / m_models.size();
    return *(warm ? m_warmModels : m_models)[model];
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
    Fixed f = {eye * translate(0.0f, -PersonModel::HIP_TO_EYE, 0.05f), eye.translation(), nextModel(), true, m_rng.range(0.0f, 10.0f), PosedBones(), Attention(), 0.0f, Snack(), -1};
    f.yaw = yawOf(transformVector(eye, vec3(0.0f, 0.0f, -1.0f)));
    if (m_fixed.size() % 2 == 1) f.bin = binNear(f.pos, 2.4f);        // eats here if the box can be thrown away without getting up
    if (f.bin >= 0) f.snack.fill = m_rng.range(0.4f, 1.0f);
    f.snack.arms.drink = m_rng.next01() < SODA_SHARE;
    m_fixed.push_back(f);
}

void Crowd::addStanding(const vec3& pos, float yaw) {
    if (m_models.empty()) buildModels();
    Fixed f = {translate(pos) * rotateY(yaw), pos, nextModel(), false, m_rng.range(0.0f, 10.0f), PosedBones(), Attention(), yaw, Snack(), -1};
    m_fixed.push_back(f);
    if (m_seller < 0) m_seller = (int)(m_walkers.size() + m_fixed.size()) - 1;
}

void Crowd::addRiders(Ride* ride, bool shins, bool raiseArms) {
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
            r.local = (c < 0 ? mat4() : companions[c]) * hipsInSeat(*ride);
            const RiderFit fit = ride->riderFit(seat);
            r.model = nextModel();
            while (fit.pose == RiderPose::Astride && m_traits[r.model].skirt) r.model = nextModel();
            if (r.mainSeat) ride->seatTaken(seat);
            r.shins = shins;
            r.raiseArms = raiseArms && m_rng.next01() < 0.5f;
            r.pose = -1;
            for (size_t i = 0; i < m_riderPoses.size(); ++i)
                if (m_riderPoses[i].ride == ride && m_riderPoses[i].kind == fit.pose) r.pose = (int)i;
            if (r.pose < 0) {
                r.pose = (int)m_riderPoses.size();
                m_riderPoses.push_back(poseFor(ride, fit, raiseArms));
            }
            m_riders.push_back(r);
        }
    }
}

// The same pose for all passengers of a ride: legs and hands fit to its seat
Crowd::RidingPose Crowd::poseFor(const Ride* ride, const RiderFit& fit, bool raiseArms) {
    RidingPose out;
    out.ride = ride;
    out.kind = fit.pose;
    out.cheers = raiseArms;
    out.pose = fit.pose == RiderPose::Astride ? astridePose() : (fit.pose == RiderPose::Steering ? steeringPose() : (fit.pose == RiderPose::Harness ? harnessPose() : sittingPose()));
    if (fit.legs)
        for (int side = 0; side < 2; ++side) { out.pose.hip[side] = fit.hip; out.pose.knee[side] = fit.knee; out.pose.ankle[side] = fit.ankle; }
    if (fit.barRadius > 0.0f) out.pose = holdBar(out.pose, fit.barRadius, transformPoint(inverse(hipsInSeat(*ride)), fit.hand), fit.palm);
    out.bones.set(out.pose);
    out.cheering = out.bones;
    return out;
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
        if (m_rng.next01() < 0.22f) w.snack.fill = m_rng.range(0.3f, 1.0f);           // has been at the shop already
        w.snack.arms.drink = m_rng.next01() < SODA_SHARE;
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
            c.snack.fill = w.snack.fill >= 0.0f && (child || m_rng.next01() < 0.5f) ? m_rng.range(0.3f, 1.0f) : -1.0f;
            c.snack.arms.drink = m_rng.next01() < SODA_SHARE;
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
    // the smell of popcorn: people without a box like to turn towards the shop
    if (w.snack.fill < 0.0f && m_shop >= 0)
        for (size_t i = 0; i < n.next.size(); ++i) {
            const int k = n.next[i];
            if (k == previous) continue;
            const std::vector<int>& further = m_nodes[k].next;
            if (k == m_shop || (std::find(further.begin(), further.end(), m_shop) != further.end() && m_rng.next01() < 0.45f)) pick = k;
        }
    w.from = here;
    w.to = pick;
    const Node& t = m_nodes[pick];
    float a = m_rng.range(0.0f, TWO_PI), d = t.spread * std::sqrt(m_rng.next01());
    w.target = t.pos + vec3(std::cos(a) * d, 0.0f, std::sin(a) * d);
}

void Crowd::update(float dt, const vec3& playerPos) {
    m_time += dt;
    m_viewer = playerPos;
    // the partner of the player stops, and so does everybody walking in the same group
    int group = -1;
    if (m_speech.person >= 0 && m_speech.person < (int)m_walkers.size())
        group = m_walkers[m_speech.person].leader >= 0 ? m_walkers[m_speech.person].leader : m_speech.person;
    const bool playerOnFoot = !m_ctx.playerIsRiding && playerPos.y < 4.0f;

    for (size_t i = 0; i < m_walkers.size(); ++i) {
        Walker& w = m_walkers[i];
        vec3 wish(0.0f);
        float idleYaw = w.yaw;
        const bool talks = group >= 0 && ((int)i == group || w.leader == group);
        lookForBin(w, dt);
        bool patient = false;                                         // the leader waits for somebody at a litter bin
        if (w.leader < 0) for (size_t k = i + 1; k < m_walkers.size() && m_walkers[k].leader == (int)i; ++k) patient = patient || m_walkers[k].bin >= 0;
        if (talks) {
            idleYaw = yawOf(m_ctx.playerEye - w.pos);
        } else if (w.bin >= 0) {
            wish = walkToBin(w, idleYaw, dt);
        } else if (patient && w.wait <= 0.0f) {
            idleYaw = w.yaw;
        } else if (w.leader >= 0) {
            // companion: keep the place beside the leader
            const Walker& l = m_walkers[w.leader];
            vec3 place = l.pos + transformVector(rotateY(l.yaw), vec3(w.side, 0.0f, 0.15f));
            vec3 d = place - w.pos; d.y = 0.0f;
            float dist = length(d);
            if (dist > 0.18f) wish = d * (minf(dist * 1.6f + length(l.vel) * 0.9f, l.speed * 1.45f) / dist);
            idleYaw = l.yaw;
        } else if (w.wait > 0.0f) {
            const float before = w.wait;
            w.wait -= dt;
            if (w.to == m_shop) {
                idleYaw = yawOf(vec3(0.0f, 0.0f, m_counter.z - w.pos.z));
                if (before >= 4.0f && w.wait < 4.0f) {           // the group takes boxes from the counter, one after the other
                    int turn = 0;
                    for (size_t k = i; k < m_walkers.size(); ++k) {
                        Walker& g = m_walkers[k];
                        if ((k != i && g.leader != (int)i) || g.snack.fill > 0.3f) continue;
                        if (k != i && g.model < m_adults && m_rng.next01() < 0.3f) continue;      // is not hungry
                        if (g.snack.fill < 0.0f) g.snack.arms.drink = m_rng.next01() < SODA_SHARE;
                        g.snack.order = -0.55f * turn++;
                    }
                }
            }
            if (w.wait <= 0.0f) chooseNext(w);
        } else {
            vec3 d = w.target - w.pos; d.y = 0.0f;
            float dist = length(d);
            if (dist < (w.to == m_shop ? 0.22f : 0.5f)) {
                if (w.to == m_shop) w.wait = m_rng.range(5.5f, 8.0f);
                else if (m_nodes[w.to].next.size() == 1) w.wait = m_rng.range(5.0f, 14.0f);   // end of the path: look around
                else chooseNext(w);
            } else {
                wish = d * (w.speed / dist);
            }
        }

        // separation: move away from close people and slightly to one side, so that two
        // people walking towards each other do not block each other
        vec3 push(0.0f);
        for (size_t k = 0; k <= m_walkers.size() && !talks; ++k) {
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
        if (m_solid) {
            const vec3 free = m_solid(w.pos, ELBOW_RADIUS * w.size);
            w.pos.x = free.x; w.pos.z = free.z;
        }
        if (m_shop >= 0 && std::fabs(w.pos.x - m_counter.x) < 4.0f && w.pos.z < m_counter.z) w.pos.z = minf(w.pos.z, m_counter.z - 0.72f);   // nobody is pushed into the counter
        if (m_ground) w.pos.y = expApproach(w.pos.y, m_ground(w.pos.x, w.pos.z), 14.0f, dt);

        // facing direction and walk cycle follow the real movement: no sliding feet
        float v = length(vec3(w.vel.x, 0.0f, w.vel.z));
        float goal = v > 0.25f ? yawOf(w.vel) : idleYaw;
        w.yaw += wrapAngle(goal - w.yaw) * (1.0f - std::exp(-5.0f * dt));
        w.amount = expApproach(w.amount, smoothstep01(clampf(v / 0.7f, 0.0f, 1.0f)), 8.0f, dt);
        w.phase = wrapf(w.phase + TWO_PI * v * dt / (PersonModel::STRIDE * w.size), TWO_PI);
    }
    for (size_t i = 0; i < m_flights.size();) {
        m_flights[i].t += dt / m_flights[i].duration;
        if (m_flights[i].t >= 1.0f) m_flights.erase(m_flights.begin() + i); else ++i;
    }
    updatePoses(dt);
}

// Adds blinking and eye movements to a pose. Somebody who comes close to the player looks
// at them - first the eyes, then the head follows - and may raise a hand to say hello.
void Crowd::bringToLife(Pose& p, Attention& a, const vec3& eye, float bodyYaw, float habit, bool canWave, bool listens, float dt) const {
    vec3 d = m_ctx.playerEye - eye;
    float dist = length(d), flat = std::sqrt(d.x * d.x + d.z * d.z);
    float yaw = wrapAngle(yawOf(d) - bodyYaw), pitch = std::atan2(d.y, maxf(flat, 0.3f));
    bool sees = !m_ctx.playerIsRiding && dist < (a.interest > 0.5f ? 6.0f : 4.8f) && std::fabs(yaw) < 1.65f;           // also somebody on the same bench
    // nobody stares: the glance goes away from time to time
    float glance = std::sin(0.55f * m_time + 5.0f * habit) > -0.45f ? 1.0f : 0.0f;
    a.interest = expApproach(a.interest, listens ? 1.0f : (sees ? glance : 0.0f), 4.0f, dt);

    // eyes jump from one point to the next and rest there
    float step = std::floor(0.8f * m_time + habit), seed = step * 12.9898f + habit * 78.233f;
    float jumpX = 0.26f * std::sin(seed * 3.1f), jumpY = 0.09f * std::sin(seed * 5.7f);
    float goalYaw = lerpf(p.headYaw + jumpX, clampf(yaw, -1.2f, 1.2f), a.interest);
    float goalPitch = lerpf(p.headPitch + jumpY, clampf(pitch, -0.5f, 0.5f), a.interest);
    a.yaw = expApproach(a.yaw, lerpf(p.headYaw, 0.75f * goalYaw, a.interest), 4.5f, dt);
    a.pitch = expApproach(a.pitch, lerpf(p.headPitch, 0.65f * goalPitch, a.interest), 4.5f, dt);
    a.eyeYaw = expApproach(a.eyeYaw, clampf(goalYaw - a.yaw, -0.50f, 0.50f), 22.0f, dt);
    a.eyePitch = expApproach(a.eyePitch, clampf(goalPitch - a.pitch, -0.30f, 0.30f), 22.0f, dt);
    p.headYaw = a.yaw;
    p.headPitch = a.pitch;
    p.eyeYaw = a.eyeYaw;
    p.eyePitch = a.eyePitch;
    p.brows += 0.0015f * a.interest;
    p.smile = maxf(p.smile, 0.20f + 0.35f * a.interest);

    // one blink every three to five seconds, lids follow the eyes when they look down
    float period = 3.0f + 2.0f * std::fabs(std::sin(habit * 4.7f)), t = wrapf(m_time + habit * 7.0f, period);
    p.blink = clampf((t < 0.20f ? std::sin(PI * t / 0.20f) : 0.0f) + 0.10f - 0.55f * minf(0.0f, a.eyePitch), 0.0f, 1.0f);

    a.pause -= dt;
    if (canWave && a.wave < 0.0f && a.pause <= 0.0f && a.interest > 0.8f && dist > 1.5f && dist < 4.2f) {
        a.wave = 0.0f;
        a.pause = 25.0f + 6.0f * std::sin(m_time);
    }
    if (a.wave >= 0.0f) {
        waveHand(p, a.wave);
        a.wave = a.wave > WAVE_TIME ? -1.0f : a.wave + dt;
    }
}

// ----------------------------------------------------------- conversations --
int Crowd::personInView(const vec3& eye, const vec3& view, float reach) const {
    int best = -1;
    float bestScore = 0.90f;                                          // cosine of the largest angle from the middle
    const int count = (int)(m_walkers.size() + m_fixed.size());
    for (int id = 0; id < count; ++id) {
        if (id == m_seller) continue;
        vec3 d = facePosition(id) - eye;
        float dist = length(d);
        if (dist > reach || dist < 0.1f) continue;
        // looking at the chest instead of the face counts as well
        float score = maxf(dot(d / dist, view), dot(normalize(d - vec3(0.0f, 0.35f, 0.0f)), view));
        if (score > bestScore) { bestScore = score; best = id; }
    }
    return best;
}

vec3 Crowd::facePosition(int id) const {
    if (id < (int)m_walkers.size()) return m_walkers[id].pos + vec3(0.0f, 1.58f * m_walkers[id].size, 0.0f);
    const Fixed& f = m_fixed[id - m_walkers.size()];
    return f.sitting ? f.pos : f.pos + vec3(0.0f, 1.58f, 0.0f);
}

Visitor Crowd::visitor(int id) const {
    Visitor v;
    v.id = id;
    const bool walks = id < (int)m_walkers.size();
    const int model = walks ? m_walkers[id].model : m_fixed[id - m_walkers.size()].model;
    v.female = m_traits[model].female;
    v.elder = m_traits[model].elder;
    v.child = model >= m_adults;
    v.seller = id == m_seller;
    v.sitting = !walks && m_fixed[id - m_walkers.size()].sitting;
    if (walks) {
        const int group = m_walkers[id].leader >= 0 ? m_walkers[id].leader : id;
        for (int i = 0; i < (int)m_walkers.size(); ++i) {
            if (i == id || (i != group && m_walkers[i].leader != group)) continue;
            ++v.company;
            if (m_walkers[i].model >= m_adults) ++v.childrenAlong;
        }
    }
    return v;
}

void Crowd::setSpeech(const Speech& s) {
    if (s.person >= 0 && s.person != m_partner) {
        m_partner = s.person;
        m_talk = m_gesture = m_point = 0.0f;
    }
    m_speech = s;
}

// Movements of the partner of the player: a quiet stance, gestures while speaking, showing the way.
void Crowd::converse(Pose& p, Attention& a, int id, const vec3& place, float bodyYaw, bool handFull, float dt) {
    const bool active = m_speech.person == id;
    m_talk = expApproach(m_talk, active ? 1.0f : 0.0f, 5.0f, dt);
    m_gesture = expApproach(m_gesture, active && m_speech.speaking ? 1.0f : 0.0f, 3.5f, dt);
    m_point = expApproach(m_point, active && m_speech.pointing ? 1.0f : 0.0f, 5.0f, dt);
    if (!active && m_talk < 0.01f) { m_partner = -1; return; }
    const bool sits = id >= (int)m_walkers.size() && m_fixed[id - m_walkers.size()].sitting;
    if (!sits) p = mix(p, idlePose(m_time, 1.5f), m_talk);            // a person with quiet hands
    talkingHands(p, m_time, m_gesture * (1.0f - m_point) * (sits ? 0.45f : 0.85f));
    if (active && m_speech.pointing) m_bearing = -wrapAngle(yawOf(m_speech.target - place) - bodyYaw);
    if (m_point > 0.01f) pointTo(p, m_bearing, m_point, handFull);
    if (looksAway()) p.headYaw = clampf(-m_bearing, -1.0f, 1.0f);     // first a look at the place, then back
    p.mouth = active ? m_speech.mouth : 0.0f;
    p.smile = m_talk * (0.35f + 0.65f * m_speech.mood);
    a.wave = -1.0f;
}

bool Crowd::looksAway() const { return m_speech.pointing && m_speech.since > 0.3f && m_speech.since < 2.0f; }

// People who walk together talk to each other: they take turns, with pauses.
void Crowd::chat(Pose& p, size_t i) const {
    const Walker& w = m_walkers[i];
    if (w.model >= m_adults && w.leader < 0) return;
    size_t other = m_walkers.size();
    if (w.leader >= 0) other = (size_t)w.leader;
    else if (i + 1 < m_walkers.size() && m_walkers[i + 1].leader == (int)i) other = i + 1;
    if (other == m_walkers.size() || (w.leader >= 0 && (int)i != w.leader + 1)) return;
    const size_t first = w.leader >= 0 ? other : i;
    float clock = m_time / 3.5f + 1.7f * (float)first, part = clock - std::floor(clock);
    int turn = (int)std::floor(clock) % 4;                            // 0, 1 = one of the two speaks, 2, 3 = silence
    float near = side01In(distance(w.pos, m_walkers[other].pos));
    float now = smoothstep(0.0f, 0.12f, part) * (1.0f - smoothstep(0.85f, 1.0f, part)) * near;
    if (turn > 1) return;
    const bool speaks = (turn == 0) == (i == first);
    vec3 d = m_walkers[other].pos - w.pos;
    float yaw = clampf(wrapAngle(yawOf(d) - w.yaw), -0.95f, 0.95f);
    p.headYaw = lerpf(p.headYaw, (speaks ? 0.75f : 0.9f) * yaw, now);
    if (speaks) {
        float t = m_time + w.gaze;
        p.mouth = now * maxf(0.0f, 0.38f * std::sin(17.0f * t) + 0.30f * std::sin(10.3f * t) + 0.12f);
        talkingHands(p, t, 0.40f * now);
    } else {
        p.headPitch += 0.05f * now * std::sin(5.0f * m_time);         // nods
        p.smile = 0.6f * now;
    }
}

// ---------------------------------------------------------------- popcorn --
void Crowd::snack(Pose& p, Snack& s, bool child, bool mayBite, float dt) {
    if (s.order < 3.0f) {                                             // reaches out, takes the box, pulls it back
        const float before = s.order;
        s.order += dt;
        if (before < 0.75f && s.order >= 0.75f) { s.fill = 1.0f; s.arms.hold = 1.0f; s.pause = 1.5f; }
        s.arms.order = smoothstep(0.0f, 0.70f, s.order) * (1.0f - smoothstep(0.85f, 1.6f, s.order));
    } else {
        s.arms.order = 0.0f;
    }
    s.released = false;
    s.arms.over = 0.0f;
    if (s.drop < 3.0f) {                                              // stretches the arm over the bin and lets go
        const float before = s.drop;
        s.drop += dt;
        s.arms.over = smoothstep(0.0f, 0.50f, s.drop) * (1.0f - smoothstep(0.80f, 1.40f, s.drop));
        if (before < 0.62f && s.drop >= 0.62f) { s.released = true; s.fill = -1.0f; s.arms.hold = 0.0f; }
    }
    s.arms.hold = clampf(s.arms.hold + (s.fill >= 0.0f ? 3.0f : -2.0f) * dt, 0.0f, 1.0f);
    if (s.fill > 0.0f && s.arms.bite < 0.0f && s.arms.hold >= 1.0f && s.arms.order <= 0.0f && mayBite) {
        s.pause -= dt;
        if (s.pause <= 0.0f) s.arms.bite = 0.0f;
    }
    if (s.arms.bite >= 0.0f) {
        const float before = s.arms.bite;
        s.arms.bite += dt;
        if (before < BITE_AT_MOUTH && s.arms.bite >= BITE_AT_MOUTH) {
            if (!s.arms.drink) s.chew = 2.8f;
            s.fill -= s.arms.drink ? 0.08f : 0.045f;
            if (s.fill < 0.03f) s.fill = 0.0f;
        }
        if (s.arms.bite > BITE_TIME) { s.arms.bite = -1.0f; s.pause = s.arms.drink ? m_rng.range(3.0f, 9.0f) : m_rng.range(0.8f, 5.0f); }
    }
    if (s.chew > 0.0f) {
        s.chew -= dt;
        if (s.arms.bite < 0.0f || s.arms.bite > BITE_AT_MOUTH + 0.2f) p.mouth = maxf(p.mouth, 0.13f * maxf(0.0f, std::sin(10.0f * s.chew)) * minf(1.0f, 2.0f * s.chew));
    }
    if (s.arms.hold > 0.0f || s.arms.order > 0.0f || s.arms.over > 0.0f) snackArms(p, s.arms, child ? Snacking::Child : Snacking::Adult);
}

int Crowd::binNear(const vec3& pos, float reach) const {
    int best = -1;
    for (size_t i = 0; i < m_bins.size(); ++i) {
        const float dist = horizontalDistance(pos, m_bins[i]);
        if (dist < reach) { reach = dist; best = (int)i; }
    }
    return best;
}

void Crowd::throwBox(const vec3& from, int bin, bool cup) {
    Flight f = {from, m_bins[bin] + vec3(0.0f, 0.74f, 0.0f), 0.0f, 0.30f + 0.25f * horizontalDistance(from, m_bins[bin]), cup};
    m_flights.push_back(f);
}

// Somebody with an empty box leaves the way as soon as a litter bin is close.
void Crowd::lookForBin(Walker& w, float dt) {
    w.binPause = maxf(w.binPause - dt, 0.0f);
    if (w.bin >= 0 || w.snack.fill != 0.0f || w.snack.arms.bite >= 0.0f || w.binPause > 0.0f) return;
    if (distance(w.pos, m_viewer) > 60.0f) { w.snack.fill = -1.0f; return; }             // nobody sees it
    w.bin = binNear(w.pos, 9.0f);
    w.binTime = 0.0f;
}

vec3 Crowd::walkToBin(Walker& w, float& idleYaw, float dt) {
    const float STAND = 0.68f;                                        // arm's length in front of the bin
    vec3 d = m_bins[w.bin] - w.pos; d.y = 0.0f;
    const float dist = length(d);
    idleYaw = yawOf(d);
    w.binTime += dt;
    if (w.snack.drop < 3.0f) {                                        // is throwing it away
        if (w.snack.drop > 1.2f) w.bin = -1;
        return vec3(0.0f);
    }
    if (w.snack.fill != 0.0f || w.binTime > 14.0f) {                  // cannot get there: try the next one
        w.bin = -1;
        w.binPause = 6.0f;
        return vec3(0.0f);
    }
    if (dist > STAND + 0.12f) return d * (minf(w.speed, 0.30f + 1.8f * (dist - STAND)) / dist);
    if (std::fabs(wrapAngle(idleYaw - w.yaw)) < 0.25f) w.snack.drop = 0.0f;
    return vec3(0.0f);
}

void Crowd::drawSnack(Renderer& r, const mat4& root, const PosedBones& bones, const Snack& s, float dist) const {
    if (s.fill < 0.0f) return;
    if (s.arms.drink) { m_popcorn.drawCup(r, root * bones.cup * translate(0.0f, -Soda::GRIP_HEIGHT, 0.0f), dist); return; }
    m_popcorn.drawBox(r, root * bones.box * translate(0.0f, -Popcorn::GRIP_HEIGHT, 0.0f), s.fill, dist);
    if (s.arms.bite > BITE_AT_BOX && s.arms.bite < BITE_AT_MOUTH + 0.04f && dist < 12.0f) m_popcorn.drawPiece(r, transformPoint(root, bones.tips), 0.8f);
}

// The hands hang beside a wide skirt, not inside it
static void keepOffSkirt(Pose& p) {
    for (int side = 0; side < 2; ++side) {
        p.armSpread[side] = maxf(p.armSpread[side], 0.27f);
        p.shoulder[side] *= 0.75f;
    }
}

void Crowd::updatePoses(float dt) {
    for (size_t i = 0; i < m_walkers.size(); ++i) {
        Walker& w = m_walkers[i];
        if (distance(w.pos, m_viewer) > DRAW_DISTANCE) continue;
        Pose p = walkPose(w.phase, w.amount);
        if (m_traits[w.model].skirt) keepOffSkirt(p);
        if (w.amount < 0.98f) {
            Pose idle = idlePose(m_time, w.gaze);
            if (m_traits[w.model].skirt) keepOffSkirt(idle);
            p = mix(idle, p, w.amount);
        }
        else p.headYaw += 0.40f * std::sin(0.45f * m_time + w.gaze) * std::sin(0.17f * m_time + 2.0f * w.gaze);
        if ((int)i == m_partner) converse(p, w.mind, (int)i, w.pos, w.yaw, w.snack.fill >= 0.0f, dt);
        else chat(p, i);
        // about every third person waves
        bringToLife(p, w.mind, w.pos + vec3(0.0f, 1.55f * w.size, 0.0f), w.yaw, w.gaze, i % 3 == 0 && (int)i != m_partner && w.snack.arms.bite < 0.0f, (int)i == m_speech.person && !looksAway(), dt);
        snack(p, w.snack, w.model >= m_adults, w.mind.wave < 0.0f && !((int)i == m_partner && m_gesture + m_point > 0.05f), dt);
        w.bones.set(p, w.model >= m_adults);
        if (w.snack.released && w.bin >= 0) throwBox(transformPoint(walkerMatrix(w), w.bones.box.translation() + vec3(0.0f, w.bones.hipHeight, 0.0f)), w.bin, w.snack.arms.drink);
    }
    for (size_t i = 0; i < m_fixed.size(); ++i) {
        Fixed& f = m_fixed[i];
        if (distance(f.pos, m_viewer) > DRAW_DISTANCE) continue;
        Pose p = f.sitting ? sittingPose() : idlePose(m_time, f.gaze);
        if (!f.sitting && m_traits[f.model].skirt) keepOffSkirt(p);
        if (f.sitting) {
            p.headYaw = 0.6f * std::sin(0.31f * m_time + f.gaze) * std::sin(0.13f * m_time + 2.0f * f.gaze);
            p.lean = 0.02f * std::sin(1.4f * m_time + f.gaze);
        }
        const int id = (int)(m_walkers.size() + i);
        if (id == m_partner) converse(p, f.mind, id, f.pos, f.yaw, f.snack.fill >= 0.0f, dt);
        bringToLife(p, f.mind, f.pos + vec3(0.0f, f.sitting ? 0.0f : 1.55f, 0.0f), f.yaw, f.gaze, i % 2 == 0 && id != m_partner && f.snack.arms.bite < 0.0f, id == m_speech.person && !looksAway(), dt);
        if (f.bin >= 0 && f.snack.fill < 0.0f && f.snack.drop > 3.0f && distance(f.pos, m_viewer) > 20.0f) f.snack.fill = 1.0f;       // had time to fetch a new one
        if (f.bin >= 0 && f.snack.fill == 0.0f && f.snack.arms.bite < 0.0f && f.snack.drop > 3.0f && f.snack.chew <= 0.0f && id != m_partner) f.snack.drop = 0.0f;
        f.snack.arms.sideways = f.sitting;
        snack(p, f.snack, false, f.mind.wave < 0.0f && !(id == m_partner && m_gesture + m_point > 0.05f), dt);
        f.bones.set(p, f.model >= m_adults);
        if (f.snack.released) throwBox(transformPoint(f.root, f.bones.box.translation()), f.bin, f.snack.arms.drink);
    }
    for (size_t i = 0; i < m_riderPoses.size(); ++i) {
        RidingPose& r = m_riderPoses[i];
        if (!r.cheers || r.ride->state() != RideState::Running) continue;
        Pose p = armsUpPose(m_time);                                  // the legs stay where they are
        for (int side = 0; side < 2; ++side) { p.hip[side] = r.pose.hip[side]; p.knee[side] = r.pose.knee[side]; p.ankle[side] = r.pose.ankle[side]; }
        p.legSpread = r.pose.legSpread;
        r.cheering.set(p);
    }
}

Crowd::Eyes Crowd::walkerEyes(int i) const {
    const Walker& w = m_walkers[i];
    const mat4 hips = walkerMatrix(w) * translate(0.0f, w.bones.hipHeight, 0.0f);
    Eyes e = {hips * w.bones.head, transformPoint(hips, vec3(0.0f, 0.42f, 0.0f)), w.yaw, false, w.snack.fill > 0.0f ? (w.snack.arms.drink ? "with a soda" : "with popcorn") : ""};
    return e;
}

Crowd::Eyes Crowd::riderEyes(int i) const {
    const Rider& p = m_riders[i];
    const mat4 hips = p.ride->seatMatrix(p.seat) * p.local;
    const PosedBones& bones = p.raiseArms && p.ride->state() == RideState::Running ? m_riderPoses[p.pose].cheering : m_riderPoses[p.pose].bones;
    Eyes e = {hips * bones.head, transformPoint(hips, vec3(0.0f, 0.42f, 0.0f)), yawOf(transformVector(hips, vec3(0.0f, 0.0f, -1.0f))), true, p.ride->name()};
    return e;
}

void Crowd::drawFigure(Renderer& r, int model, const mat4& hips, const PosedBones& bones) const {
    figure(model).draw(r, hips * translate(0.0f, -bones.hipHeight, 0.0f), bones, detailFor(r, distance(hips.translation(), r.cameraPosition())));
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
        figure(w.model).draw(r, walkerMatrix(w), w.bones, detailFor(r, dist));
        drawSnack(r, walkerMatrix(w) * translate(0.0f, w.bones.hipHeight, 0.0f), w.bones, w.snack, dist);
    }
    for (size_t i = 0; i < m_flights.size(); ++i) {
        const Flight& f = m_flights[i];
        const float t = f.t, high = 0.12f + 0.30f * horizontalDistance(f.from, f.to);
        const vec3 p = mix(f.from, f.to, t) + vec3(0.0f, 4.0f * high * t * (1.0f - t), 0.0f);
        const mat4 M = translate(p) * rotateX(2.6f * t) * rotateZ(1.2f * t);
        if (f.cup) m_popcorn.drawCup(r, M * translate(0.0f, -Soda::GRIP_HEIGHT, 0.0f), distance(p, m_viewer));
        else       m_popcorn.drawBox(r, M * translate(0.0f, -Popcorn::GRIP_HEIGHT, 0.0f), 0.0f, distance(p, m_viewer));
    }
    for (size_t i = 0; i < m_fixed.size(); ++i) {
        const Fixed& f = m_fixed[i];
        float dist = distance(f.pos, m_viewer);
        if (dist > range || !r.isVisible(f.pos - all, f.pos + top)) continue;
        if (f.sitting) figure(f.model).drawSitting(r, f.root, f.bones, true, detailFor(r, dist));
        else           figure(f.model).draw(r, f.root, f.bones, detailFor(r, dist));
        drawSnack(r, f.sitting ? f.root : f.root * translate(0.0f, f.bones.hipHeight, 0.0f), f.bones, f.snack, dist);
    }
    for (size_t i = 0; i < m_riders.size(); ++i) {
        const Rider& p = m_riders[i];
        if (p.mainSeat && m_ctx.playerRide == p.ride && m_ctx.playerSeat == p.seat) continue;   // the player sits here
        mat4 M = p.ride->seatMatrix(p.seat) * p.local;
        vec3 c = M.translation();
        float dist = distance(c, m_viewer);
        if (dist > DRAW_DISTANCE || !r.isVisible(c - all, c + all)) continue;
        bool cheering = p.raiseArms && p.ride->state() == RideState::Running;
        figure(p.model).drawSitting(r, M, cheering ? m_riderPoses[p.pose].cheering : m_riderPoses[p.pose].bones, p.shins, detailFor(r, dist));
    }
}
