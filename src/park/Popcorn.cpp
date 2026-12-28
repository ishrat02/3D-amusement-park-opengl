#include "park/Popcorn.h"
#include <cmath>
#include "gfx/Renderer.h"
#include "park/Soda.h"

namespace {
const float BOTTOM = 0.036f, TOP = 0.052f;                   // half widths of the box

float halfWidth(float y) { return lerpf(BOTTOM, TOP, y / Popcorn::BOX_HEIGHT); }
}

namespace Popcorn {

void kernel(MeshBuilder& b, const mat4& M, const vec3& center, float size, Random& rng, int detail) {
    // the petals: one in the middle of the crown, the others around it, plus a small foot
    struct Lobe { vec3 c; float r; } lobe[8];
    const int count = 5 + (int)(rng.next01() * 3.99f);
    const vec3 axis = normalize(vec3(rng.range(-1.0f, 1.0f), rng.range(-0.3f, 1.0f), rng.range(-1.0f, 1.0f)) + vec3(0.001f, 0.01f, 0.0f));
    const vec3 e1 = normalize(cross(axis, std::fabs(axis.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0))), e2 = cross(axis, e1);
    for (int i = 0; i < count; ++i) {
        const float a = TWO_PI * (i + rng.range(-0.25f, 0.25f)) / maxi(count - 1, 1), up = rng.range(-0.15f, 0.55f);
        vec3 dir = i == 0 ? axis : normalize((e1 * std::cos(a) + e2 * std::sin(a)) + axis * up);
        lobe[i].r = rng.range(0.17f, 0.27f);
        lobe[i].c = dir * rng.range(0.22f, 0.33f);
    }
    auto radius = [&](const vec3& d) {
        float sum = 0.0f;                                    // smooth maximum
        for (int i = 0; i < count; ++i) {
            const float along = dot(d, lobe[i].c), root = along * along - dot(lobe[i].c, lobe[i].c) + lobe[i].r * lobe[i].r;
            if (root > 0.0f && along > 0.0f) sum += std::pow(along + std::sqrt(root), 10.0f);
        }
        return std::pow(sum + std::pow(0.19f, 10.0f), 0.1f);
    };
    const vec3 cream = rgb(255, 248, 226), butter = rgb(250, 214, 128), amber = rgb(214, 146, 58), husk = rgb(140, 78, 30);
    const int U = detail == 0 ? 16 : (detail == 1 ? 10 : 6), V = detail == 0 ? 11 : (detail == 1 ? 7 : 4);
    auto direction = [&](float u, float v) {
        const float a = TWO_PI * u, t = PI * v;
        return e1 * (std::sin(t) * std::cos(a)) + axis * std::cos(t) + e2 * (std::sin(t) * std::sin(a));
    };
    const unsigned int base = (unsigned int)b.vertices.size();
    const mat3 N = normalMatrix(M);
    const float tint = rng.next01();
    for (int j = 0; j <= V; ++j)
        for (int i = 0; i <= U; ++i) {
            const float u = (float)i / U, v = clampf((float)j / V, 0.002f, 0.998f), h = 0.02f;
            const vec3 d = direction(u, v);
            const float r = radius(d);
            const vec3 du = direction(u + h, v), dv = direction(u, minf(v + h, 0.999f)), p = d * r;
            vec3 n = cross(dv * radius(dv) - p, du * radius(du) - p);
            n = length(n) > 1e-9f ? normalize(n) : d;
            if (dot(n, d) < 0.0f) n = n * -1.0f;
            const float open = smoothstep(0.24f, 0.46f, r);
            vec3 color = mix(mix(amber, butter, smoothstep(0.0f, 0.45f, open)), mix(cream, butter, 0.28f * tint), smoothstep(0.35f, 0.95f, open));
            color = mix(color, husk, smoothstep(-0.80f, -0.97f, dot(d, axis)));      // rest of the shell at the foot
            Material m(color, 0.52f, 0.72f, 0.06f, 14.0f);
            b.addVertex(transformPoint(M, center + p * size), normalize(N * n), m);
        }
    for (int j = 0; j < V; ++j)
        for (int i = 0; i < U; ++i) {
            const unsigned int a = base + j * (U + 1) + i, c = a + U + 1;
            if (j > 0) b.addTriangle(a, a + 1, c + 1);
            if (j + 1 < V) b.addTriangle(a, c + 1, c);
        }
}

void box(MeshBuilder& b, const mat4& M) {
    const Material red(rgb(206, 26, 36), 0.40f, 0.82f, 0.10f, 18.0f), white(rgb(250, 246, 236), 0.42f, 0.80f, 0.10f, 18.0f), inside(rgb(226, 214, 190), 0.38f, 0.75f, 0.02f, 8.0f);
    const mat3 N = normalMatrix(M);
    const int STRIPES = 5, PARTS = 4;
    for (int side = 0; side < 4; ++side) {
        const mat4 S = rotateY(side * PI * 0.5f);
        const vec3 outward = normalize(vec3(0.0f, -(TOP - BOTTOM), BOX_HEIGHT));
        for (int layer = 0; layer < 2; ++layer)              // outside, inside
            for (int s = 0; s < STRIPES; ++s) {
                const Material& m = layer ? inside : (s % 2 ? white : red);
                unsigned int previous = 0;
                for (int k = 0; k <= PARTS; ++k) {
                    const float part = (float)k / PARTS, u = 2.0f * (s + part) / STRIPES - 1.0f;
                    const float top = BOX_HEIGHT + 0.009f * std::sin(PI * part), gap = layer ? 0.0012f : 0.0f;      // wavy rim
                    const vec3 low(u * (BOTTOM - gap), 0.0f, BOTTOM - gap), high(u * (halfWidth(top) - gap), top, halfWidth(top) - gap);
                    const vec3 n = normalize(N * transformVector(S, layer ? outward * -1.0f : outward));
                    const unsigned int a = b.addVertex(transformPoint(M, transformPoint(S, low)), n, m);
                    b.addVertex(transformPoint(M, transformPoint(S, high)), n, m);
                    if (k > 0) { b.addTriangle(previous, a, a + 1); b.addTriangle(previous, a + 1, previous + 1); }
                    previous = a;
                }
            }
    }
    b.addBox(M * translate(0.0f, 0.001f, 0.0f) * scale(2.0f * BOTTOM, 0.002f, 2.0f * BOTTOM), white);
}

void filling(MeshBuilder& b, const mat4& M, int detail) {
    Random rng(91);
    const float step = detail == 2 ? 0.0225f : 0.0165f, size = detail == 2 ? 0.036f : 0.0275f, half = TOP - 0.010f;
    // butter-coloured ground, so that no gap between the kernels shows the bottom of the box
    b.addBox(M * translate(0.0f, BOX_HEIGHT - 0.014f, 0.0f) * scale(2.0f * TOP - 0.006f, 0.004f, 2.0f * TOP - 0.006f), Material(rgb(226, 176, 92), 0.45f, 0.75f, 0.0f, 8.0f));
    const int n = (int)std::ceil(half / step);
    for (int layer = 0; layer < 2; ++layer)
        for (int i = -n; i <= n; ++i)
            for (int k = -n; k <= n; ++k) {
                const float reach = layer ? 0.62f * half : half;
                vec3 p((i + 0.5f * layer) * step + rng.range(-0.004f, 0.004f), 0.0f, (k + 0.5f * layer) * step + rng.range(-0.004f, 0.004f));
                const float turn = rng.range(0.9f, 1.15f), high = rng.range(-0.003f, 0.004f);
                if (std::fabs(p.x) > reach || std::fabs(p.z) > reach) continue;
                const float out = (p.x * p.x + p.z * p.z) / (2.0f * TOP * TOP);
                p.y = BOX_HEIGHT - 0.004f + 0.022f * (1.0f - out) + high + layer * 0.013f;
                kernel(b, M, p, size * turn, rng, detail);
            }
}

} // namespace Popcorn

void PopcornModel::build() {
    MeshBuilder b;
    Popcorn::box(b, mat4());
    m_box.upload(b);
    for (int i = 0; i < LEVELS; ++i) {
        MeshBuilder f;
        Popcorn::filling(f, mat4(), i);
        m_filling[i].upload(f);
    }
    for (int i = 0; i < 2; ++i) {
        MeshBuilder c;
        Soda::cup(c, mat4(), i);
        m_cup[i].upload(c);
    }
    Random rng(17);
    for (int i = 0; i < SINGLES; ++i) {
        MeshBuilder k;
        Popcorn::kernel(k, mat4(), vec3(0.0f), 0.030f, rng, 0);
        m_single[i].upload(k);
    }
}

void PopcornModel::drawBox(Renderer& r, const mat4& M, float fill, float dist) const {
    r.draw(m_box, M);
    if (fill <= 0.0f || dist > 45.0f) return;
    // the heap sinks and becomes narrower, as the box does
    const float level = Popcorn::BOX_HEIGHT * (0.18f + 0.82f * minf(fill, 1.0f)), narrow = (halfWidth(level) - 0.001f) / TOP;
    r.draw(m_filling[r.isShadowPass() || dist > 12.0f ? 2 : (dist > 3.0f ? 1 : 0)], M * translate(0.0f, level - Popcorn::BOX_HEIGHT, 0.0f) * scale(narrow, 1.0f, narrow));
}

void PopcornModel::drawCup(Renderer& r, const mat4& M, float dist) const {
    if (dist < 45.0f) r.draw(m_cup[r.isShadowPass() || dist > 4.0f ? 1 : 0], M);
}

void PopcornModel::drawPiece(Renderer& r, const vec3& p, float size) const {
    r.draw(m_single[0], translate(p) * scale(size));
    r.draw(m_single[1], translate(p + vec3(0.010f, 0.007f, -0.006f) * size) * scale(0.9f * size));
}

void PopcornModel::drawPopping(Renderer& r, const mat4& kettle, float time) const {
    for (int i = 0; i < 18; ++i) {
        // every kernel has its own rhythm; between two jumps it is not visible
        const float period = 1.1f + 0.09f * i, t = time / period + 0.37f * i, jump = std::floor(t), s = (t - jump) * period;
        if (s > 0.46f) continue;
        Random rng((unsigned int)(jump * 131.0f) + 977u * i);
        for (int k = 0; k < 3; ++k) rng.next01();
        const float a = rng.range(0.0f, TWO_PI), out = rng.range(0.50f, 0.85f), up = rng.range(1.05f, 1.45f);
        const vec3 p(out * std::cos(a) * s, 0.04f + up * s - 4.9f * s * s, 0.55f * out * std::sin(a) * s);
        r.draw(m_single[i % SINGLES], kettle * translate(p) * rotateX(9.0f * s + i) * rotateZ(7.0f * s) * scale(1.8f * smoothstep(0.0f, 0.06f, s)));
    }
}
