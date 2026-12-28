#include "park/Fireworks.h"
#include "gfx/Renderer.h"

namespace {
const float SPEED_OF_SOUND = 343.0f;
enum Kind { Peony, Ring, Willow, Double, Crackle };

// One spark = a strip of two triangles. The vertex shader needs its start velocity
// (surface coordinates), the corner and a random number (normal), and its life (shininess).
void spark(MeshBuilder& b, const vec3& velocity, float life, float random, const vec3& color) {
    Material m = Materials::emissive(color, 1.0f);
    m.surface = SurfaceType::Spark;
    m.shininess = life * 100.0f;
    unsigned int v = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned int n = b.addVertex(vec3(0.0f), vec3(i & 1 ? 1.0f : -1.0f, i & 2 ? 1.0f : -1.0f, random), m, velocity);
        if (i == 0) v = n;
    }
    b.addTriangle(v, v + 1, v + 3);
    b.addTriangle(v, v + 3, v + 2);
}

// Evenly spread directions (golden angle), slightly disturbed
vec3 direction(int i, int count, Random& rng) {
    float y = 1.0f - 2.0f * (i + 0.5f) / count, r = std::sqrt(1.0f - y * y), a = 2.39996f * i;
    vec3 d(r * std::cos(a), y, r * std::sin(a));
    return normalize(d + vec3(rng.range(-0.08f, 0.08f), rng.range(-0.08f, 0.08f), rng.range(-0.08f, 0.08f)));
}
}

float Fireworks::duration(int kind) { return kind == Willow ? 4.4f : (kind == Crackle ? 3.0f : 2.7f); }

Fireworks::Fireworks() : m_rng(4711) {
    Random rng(5);
    const vec3 white(1.0f);
    for (int kind = 0; kind < KINDS; ++kind) {
        MeshBuilder b;
        const float life = duration(kind);
        if (kind == Ring) {
            for (int i = 0; i < 130; ++i) {
                float a = TWO_PI * i / 130.0f;
                spark(b, vec3(std::cos(a), std::sin(a) * 0.45f, std::sin(a) * 0.89f) * rng.range(53.0f, 56.0f), life, rng.next01(), white);
            }
            for (int i = 0; i < 70; ++i) spark(b, direction(i, 70, rng) * rng.range(16.0f, 26.0f), life * 0.8f, rng.next01(), rgb(255, 235, 190));
        } else {
            int count = kind == Willow ? 240 : (kind == Crackle ? 460 : 380);
            for (int i = 0; i < count; ++i) {
                float speed = rng.range(46.0f, 54.0f);
                if (kind == Willow) speed = rng.range(24.0f, 40.0f);
                if (kind == Crackle) speed = rng.range(14.0f, 58.0f);
                if (kind == Double && i % 3 == 0) speed = rng.range(23.0f, 27.0f);      // inner ball
                vec3 color = kind == Double && i % 3 == 0 ? rgb(255, 250, 235) : white * rng.range(0.85f, 1.0f);
                spark(b, direction(i, count, rng) * speed, life, rng.next01(), color);
            }
        }
        m_sparks[kind].upload(b);
    }
    // glowing trail of a rising shell
    MeshBuilder b;
    for (int i = 0; i < 22; ++i)
        spark(b, vec3(rng.range(-1.5f, 1.5f), rng.range(-46.0f, -4.0f), rng.range(-1.5f, 1.5f)), 1.0f, rng.next01(), rgb(255, 200, 120));
    m_trail.upload(b);
}

Fireworks::Shell Fireworks::makeShell(float when, bool finale) {
    const vec3 colors[8] = {rgb(255, 60, 50), rgb(70, 230, 90), rgb(80, 130, 255), rgb(255, 190, 60),
                            rgb(210, 80, 255), rgb(60, 220, 235), rgb(255, 110, 190), rgb(255, 245, 225)};
    Shell s;
    s.from = vec3(m_rng.range(-62.0f, 50.0f), 0.0f, m_rng.range(-104.0f, -92.0f));
    s.to = s.from + vec3(m_rng.range(-8.0f, 8.0f), m_rng.range(56.0f, 84.0f) + (finale ? 6.0f : 0.0f), m_rng.range(-5.0f, 5.0f));
    s.kind = (int)(m_rng.next01() * KINDS) % KINDS;
    s.color = s.kind == Willow ? rgb(255, 185, 80) : colors[(m_rng.nextUInt() >> 9) % 8];
    s.rise = m_rng.range(1.5f, 1.9f);
    s.time = -when;
    s.burst = false;
    return s;
}

void Fireworks::start() {
    stop();
    m_running = true;
    m_rng.state = m_rng.state * 31u + 77u;
    float t = 0.3f;
    for (; t < 33.0f; t += m_rng.range(0.7f, 1.7f)) {
        m_shells.push_back(makeShell(t, false));
        if (m_rng.next01() < 0.3f) m_shells.push_back(makeShell(t + 0.15f, false));       // two at once
    }
    for (; t < 42.0f; t += m_rng.range(0.18f, 0.45f)) m_shells.push_back(makeShell(t, true));    // finale
}

void Fireworks::update(float dt, const vec3& listener) {
    m_heard.clear();
    for (size_t i = 0; i < m_bangs.size();) {
        m_bangs[i].delay -= dt;
        if (m_bangs[i].delay > 0.0f) { ++i; continue; }
        m_heard.push_back(m_bangs[i].pos);
        m_bangs[i] = m_bangs.back();
        m_bangs.pop_back();
    }
    for (size_t i = 0; i < m_shells.size();) {
        Shell& s = m_shells[i];
        s.time += dt;
        if (!s.burst && s.time >= s.rise) {
            s.burst = true;
            Bang b = {s.to, distance(s.to, listener) / SPEED_OF_SOUND};
            m_bangs.push_back(b);
        }
        if (s.time > s.rise + duration(s.kind)) { m_shells.erase(m_shells.begin() + i); continue; }
        ++i;
    }
    if (m_shells.empty() && m_bangs.empty()) m_running = false;
}

vec3 Fireworks::flash() const {
    vec3 sum(0.0f);
    for (size_t i = 0; i < m_shells.size(); ++i) {
        const Shell& s = m_shells[i];
        if (!s.burst) continue;
        float age = s.time - s.rise;
        sum = sum + s.color * (0.55f * minf(age * 25.0f, 1.0f) * std::exp(-age / 0.45f));
    }
    return minv(sum, vec3(0.9f));
}

void Fireworks::draw(Renderer& r) const {
    if (m_shells.empty()) return;
    r.beginGlow();
    for (size_t i = 0; i < m_shells.size(); ++i) {
        const Shell& s = m_shells[i];
        if (s.time < 0.0f) continue;
        if (s.burst) {
            const vec3 reach(40.0f, 48.0f, 40.0f);
            if (r.isVisible(s.to - reach, s.to + reach)) r.drawSparks(m_sparks[s.kind], s.to, s.time - s.rise, s.color);
        } else {
            float u = 1.0f - s.time / s.rise;                          // slows down on the way up
            vec3 p = s.to + (s.from - s.to) * (u * u);
            if (r.isVisible(p - vec3(3.0f, 12.0f, 3.0f), p + vec3(3.0f))) r.drawSparks(m_trail, p, 0.16f + 0.10f * std::sin(s.time * 47.0f), vec3(1.0f));
        }
    }
    r.endGlow();
}
