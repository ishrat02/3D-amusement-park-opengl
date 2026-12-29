#include "rides/RideShapes.h"
#include "scene/Collision.h"

using namespace Materials;

namespace RideShapes {

void lathe(MeshBuilder& b, const mat4& M, const std::vector<vec2>& profile, const Material* mats, int matCount, int segments) {
    const int n = (int)profile.size() - 1;
    std::vector<vec2> normal(n);                              // of every straight piece of the profile
    for (int i = 0; i < n; ++i) {
        vec2 d = profile[i + 1] - profile[i];
        float len = maxf(length(d), 1e-6f);
        normal[i] = vec2(d.y / len, -d.x / len);              // right-hand side = outside
    }
    const mat3 N = normalMatrix(M);
    const float SHARP = std::cos(radians(40.0f));
    const bool striped = matCount > 1;
    float widest = 0.0f;
    for (size_t i = 0; i < profile.size(); ++i) widest = maxf(widest, profile[i].x);
    const int needed = MeshBuilder::segmentsFor(widest * length(transformVector(M, vec3(1, 0, 0))), segments);
    const int fine = striped ? (needed + segments - 1) / segments : 1;       // every stripe is divided evenly
    segments = striped ? segments * fine : needed;
    for (int i = 0; i < n; ++i) {
        // the normal is shared with the neighbour unless there is an edge between them
        vec2 n0 = normal[i], n1 = normal[i];
        if (i > 0 && dot(normal[i], normal[i - 1]) > SHARP) n0 = n0 + normal[i - 1];
        if (i + 1 < n && dot(normal[i], normal[i + 1]) > SHARP) n1 = n1 + normal[i + 1];
        for (int s = 0; s < segments; s += striped ? fine : segments) {
            const Material& m = mats[(s / fine) % matCount];
            const int from = s, to = striped ? s + fine : segments;
            unsigned int first = (unsigned int)b.vertices.size();
            for (int k = from; k <= to; ++k) {
                float a = TWO_PI * k / segments, c = std::cos(a), q = std::sin(a);
                for (int e = 0; e < 2; ++e) {
                    const vec2 &p = profile[i + e], &m2 = e ? n1 : n0;
                    b.addVertex(transformPoint(M, vec3(p.x * c, p.y, p.x * q)), N * vec3(m2.x * c, m2.y, m2.x * q), m);
                }
            }
            for (int k = 0; k < to - from; ++k) {
                unsigned int v = first + 2 * k;
                b.addTriangle(v, v + 1, v + 3);
                b.addTriangle(v, v + 3, v + 2);
            }
        }
    }
}

void lathe(MeshBuilder& b, const mat4& M, const std::vector<vec2>& profile, const Material& mat, int segments) {
    lathe(b, M, profile, &mat, 1, segments);
}

void pipe(MeshBuilder& b, const mat4& M, const std::vector<vec3>& points, float radius, float bend, const Material& mat) {
    // corners are replaced by a quadratic Bezier curve
    std::vector<vec3> line(1, points.front());
    for (size_t i = 1; i + 1 < points.size(); ++i) {
        const vec3 in = points[i] - points[i - 1], out = points[i + 1] - points[i];
        const float cut = minf(bend, 0.48f * minf(length(in), length(out)));
        const vec3 from = points[i] - normalize(in) * cut, to = points[i] + normalize(out) * cut;
        for (int k = 0; k <= 7; ++k) {
            const float t = k / 7.0f;
            line.push_back(mix(mix(from, points[i], t), mix(points[i], to, t), t));
        }
    }
    line.push_back(points.back());
    const int SIDES = maxi(16, MeshBuilder::segmentsFor(radius, 16));
    vec3 across;
    unsigned int last = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const vec3 way = normalize(line[mini((int)i + 1, (int)line.size() - 1)] - line[maxi((int)i - 1, 0)]);
        if (i == 0) across = std::fabs(way.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
        across = normalize(across - way * dot(across, way));                // carried along, so the pipe does not twist
        const vec3 up = cross(way, across);
        const unsigned int ring = (unsigned int)b.vertices.size();
        for (int k = 0; k <= SIDES; ++k) {
            const float a = TWO_PI * k / SIDES;
            const vec3 n = across * std::cos(a) + up * std::sin(a);
            b.addVertex(transformPoint(M, line[i] + n * radius), normalize(transformVector(M, n)), mat);
        }
        if (i > 0) for (int k = 0; k < SIDES; ++k) {
            b.addTriangle(last + k, last + k + 1, ring + k + 1);
            b.addTriangle(last + k, ring + k + 1, ring + k);
        }
        last = ring;
    }
    b.addSphere(M * translate(points.front()) * scale(2.0f * radius), mat, 16, 12);
    b.addSphere(M * translate(points.back()) * scale(2.0f * radius), mat, 16, 12);
}

void roundFence(MeshBuilder& b, CollisionWorld& col, const vec3& c, float radius, float gateAngle, const vec3& color) {
    const Material steelMat = metal(rgb(205, 205, 210)), rail = painted(color), knob = metal(gold());
    const float half = 0.95f / radius;                        // half the opening
    const int posts = (int)(TWO_PI * radius / 1.15f);
    vec3 last;
    for (int i = 0; i <= posts; ++i) {
        float a = gateAngle + half + (TWO_PI - 2.0f * half) * i / posts;
        vec3 p = c + vec3(std::cos(a) * radius, 0.0f, std::sin(a) * radius);
        b.addTube(p, p + vec3(0, 1.02f, 0), 0.035f, steelMat, 8, false);
        b.addSphere(translate(p + vec3(0, 1.06f, 0)) * scale(0.11f), knob, 8, 6);
        if (i > 0) {
            b.addTube(last + vec3(0, 0.98f, 0), p + vec3(0, 0.98f, 0), 0.030f, rail, 6, false);
            b.addTube(last + vec3(0, 0.22f, 0), p + vec3(0, 0.22f, 0), 0.022f, rail, 6, false);
            for (int k = 1; k < 5; ++k) {
                vec3 q = mix(last, p, k / 5.0f);
                b.addTube(q + vec3(0, 0.22f, 0), q + vec3(0, 0.98f, 0), 0.011f, steelMat, 5, false);
            }
            col.addWall(last, p, 0.1f, 1.2f);
        }
        last = p;
    }
}

void fascia(MeshBuilder& b, float R, float y, float h, int panels, const vec3& colorA, const vec3& colorB, const vec3& bulbs) {
    const Material a = painted(colorA), c = painted(colorB), trim = metal(gold());
    const int STEPS = 8;
    for (int i = 0; i < panels; ++i) {
        const Material& m = i % 2 ? c : a;
        for (int k = 0; k < STEPS; ++k) {
            // the lower edge is an arch, lowest in the middle of the panel
            auto at = [&](int j, bool top) {
                float t = (float)j / STEPS, w = TWO_PI * (i + t) / panels;
                float edge = top ? y + h : y - 0.22f * h * std::sin(PI * t);
                return vec3(std::cos(w) * R, edge, std::sin(w) * R);
            };
            vec3 n0 = at(k, true) * vec3(1, 0, 1), n1 = at(k + 1, true) * vec3(1, 0, 1);
            unsigned int v = b.addVertex(at(k, false), n0, m);
            b.addVertex(at(k, true), n0, m);
            b.addVertex(at(k + 1, true), n1, m);
            b.addVertex(at(k + 1, false), n1, m);
            b.addTriangle(v, v + 1, v + 2);
            b.addTriangle(v, v + 2, v + 3);
            b.addTube(at(k, false), at(k + 1, false), 0.022f, trim, 5, false);
        }
        // an oval medallion in the middle of every panel, a bulb at every border
        float mid = TWO_PI * (i + 0.5f) / panels, edge = TWO_PI * i / panels;
        mat4 M = rotateY(-mid) * translate(R + 0.01f, y + 0.50f * h, 0.0f) * rotateZ(-PI * 0.5f);
        b.addSphere(M * scale(0.36f * h, 0.05f, 0.50f * h), trim, 14, 6);
        b.addSphere(M * scale(0.28f * h, 0.075f, 0.40f * h), i % 2 ? a : c, 14, 6);
        b.addSphere(translate(std::cos(edge) * (R + 0.04f), y + 0.02f, std::sin(edge) * (R + 0.04f)) * scale(0.11f), emissive(bulbs, 2.4f), 8, 6);
        b.addSphere(translate(std::cos(mid) * (R + 0.04f), y + h + 0.02f, std::sin(mid) * (R + 0.04f)) * scale(0.11f), emissive(bulbs, 2.4f), 8, 6);
    }
    b.addTorus(translate(0, y + h, 0), trim, R, 0.045f, panels * 4, 6);
}

}
