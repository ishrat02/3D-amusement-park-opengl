#include "scene/PlantShapes.h"
#include <algorithm>

namespace {

const vec3 UP(0.0f, 1.0f, 0.0f);

vec3 anyDirection(Random& rng) {
    float y = rng.range(-1.0f, 1.0f), a = rng.range(0.0f, TWO_PI), r = std::sqrt(maxf(1.0f - y * y, 0.0f));
    return vec3(r * std::cos(a), y, r * std::sin(a));
}

// Unit vector at a right angle to d, as close to 'wanted' as possible
vec3 perpendicular(const vec3& d, const vec3& wanted) {
    vec3 p = wanted - d * dot(d, wanted);
    if (dot(p, p) < 1e-5f) p = cross(d, std::fabs(d.x) < 0.8f ? vec3(1, 0, 0) : vec3(0, 0, 1));
    return normalize(p);
}

template <class T> void shuffle(std::vector<T>& v, Random& rng) {
    for (size_t i = v.size(); i > 1; --i) std::swap(v[i - 1], v[(rng.nextUInt() >> 8) % i]);
}

// Tapered, smooth tube through a list of points. grainAcross: marks run around the stem (birch).
void stem(MeshBuilder& b, const std::vector<vec3>& p, const std::vector<float>& radius, const Material& bark, int sides, bool grainAcross) {
    if (p.size() < 2) return;
    vec3 side = perpendicular(normalize(p[1] - p[0]), vec3(1, 0, 0));
    unsigned int base = (unsigned int)b.vertices.size();
    float along = 0.0f;
    for (size_t i = 0; i < p.size(); ++i) {
        vec3 dir = normalize(p[mini((int)i + 1, (int)p.size() - 1)] - p[i > 0 ? i - 1 : 0]);
        side = perpendicular(dir, side);
        vec3 other = cross(dir, side);
        if (i > 0) along += distance(p[i], p[i - 1]);
        for (int j = 0; j <= sides; ++j) {
            float a = TWO_PI * j / sides;
            vec3 n = side * std::cos(a) + other * std::sin(a);
            float u = std::cos(a) * radius[i] + p[0].x, v = std::sin(a) * radius[i] + p[0].z;
            b.addVertex(p[i] + n * radius[i], n, bark, grainAcross ? vec3(u, along + p[0].y, v) : vec3(along + p[0].y, u, v));
        }
    }
    for (size_t i = 0; i + 1 < p.size(); ++i)
        for (int j = 0; j < sides; ++j) {
            unsigned int v = base + (unsigned int)i * (sides + 1) + j, w = v + sides + 1;
            b.addTriangle(v, v + 1, w + 1);
            b.addTriangle(v, w + 1, w);
        }
}

// ------------------------------------------------------------------ leaves ---
struct LeafSpot {
    vec3 pos, dir, up, light;
    float size;
    vec3 color;
};

// Uses the first 'count' leaves; fewer leaves are drawn larger, so that they cover the same area.
// kind: added to the random number of the leaf, see season.glsl
void addLeaves(MeshBuilder& b, const std::vector<LeafSpot>& spots, int count, float width, bool detailed, float kind = 0.0f) {
    count = mini(count, (int)spots.size());
    float grow = std::pow((float)spots.size() / maxi(count, 1), 0.47f);
    for (int i = 0; i < count; ++i) {
        const LeafSpot& s = spots[i];
        float size = s.size * grow;
        // larger leaves stand for a group around the same place
        vec3 base = s.pos - s.dir * (0.5f * (size - s.size));
        PlantShapes::leaf(b, base, s.dir, s.up, size, size * width, s.light, s.color, kind + (float)(i % 61) / 61.0f, detailed);
    }
}

// Outline of a crown: ellipsoid with a few soft bulges
struct Crown {
    vec3 center, radius;
    vec3 bulge[7];
    float strength[7];

    Crown(const vec3& c, const vec3& r, float bulges, Random& rng) : center(c), radius(r) {
        for (int i = 0; i < 7; ++i) {
            bulge[i] = anyDirection(rng);
            strength[i] = rng.range(-0.7f, 1.0f) * bulges;
        }
    }
    // 0 = centre, 1 = surface
    float depth(const vec3& p) const {
        vec3 q = p - center;
        q = vec3(q.x / radius.x, q.y / radius.y, q.z / radius.z);
        float r = length(q);
        if (r < 1e-4f) return 0.0f;
        float size = 1.0f;
        for (int i = 0; i < 7; ++i) {
            float c = maxf(dot(q, bulge[i]) / r, 0.0f);
            size += strength[i] * c * c * c * c;
        }
        return r / size;
    }
    vec3 outward(const vec3& p) const {
        vec3 q = p - center;
        return normalize(vec3(q.x / (radius.x * radius.x), q.y / (radius.y * radius.y), q.z / (radius.z * radius.z)) + vec3(0, 1e-4f, 0));
    }
    // Less daylight reaches the inside and the underside.
    float daylight(const vec3& p) const {
        float up = clampf((p.y - center.y) / radius.y, -1.0f, 1.0f);
        return lerpf(0.34f, 1.0f, smoothstep(0.30f, 0.98f, depth(p))) * (0.86f + 0.14f * up);
    }
};

vec3 leafTone(const vec3& base, float daylight, Random& rng) {
    vec3 c = base * daylight * rng.range(0.86f, 1.12f);
    float yellow = rng.range(-0.06f, 0.10f) * daylight;       // young leaves are more yellow
    return vec3(c.x * (1.0f + 1.6f * yellow), c.y * (1.0f + 0.4f * yellow), c.z * (1.0f - yellow));
}

// ---------------------------------------------------------------- skeleton ---
struct Node {
    vec3 pos;
    int parent;
    std::vector<int> children;
    float radius;
    float tip;            // longest way to the end of a twig (m)
};

std::vector<Node> growSkeleton(const TreeStyle& s, const Crown& crown, Random& rng) {
    const float STEP = 0.17f, REACH = 1.3f, KILL = 0.33f;
    std::vector<vec3> light;
    int wanted = (int)(190.0f * crown.radius.x * crown.radius.y);
    for (int guard = 0; (int)light.size() < wanted && guard < 60000; ++guard) {
        vec3 p = crown.center + vec3(rng.range(-1.3f, 1.3f) * crown.radius.x, rng.range(-1.3f, 1.3f) * crown.radius.y,
                                     rng.range(-1.3f, 1.3f) * crown.radius.z);
        float d = crown.depth(p);
        if (d > 0.93f || p.y < s.crownBase || rng.next01() > 0.25f + 0.75f * d) continue;
        light.push_back(p);
    }

    std::vector<Node> nodes;
    // trunk: slightly bent, up into the lower part of the crown
    float lean = rng.range(0.0f, TWO_PI), bend = rng.range(0.05f, 0.16f);
    float trunkTop = s.birch ? s.height * 0.80f : s.crownBase + 0.35f;
    int trunkSteps = (int)std::ceil(trunkTop / STEP);
    for (int i = 0; i <= trunkSteps; ++i) {
        float t = (float)i / trunkSteps, w = bend * std::sin(t * 4.0f);
        Node n;
        n.pos = vec3(std::cos(lean) * w, i * STEP, std::sin(lean) * w);
        n.parent = i - 1;
        nodes.push_back(n);
    }

    std::vector<int> nearest(light.size(), -1);
    std::vector<float> nearestDistance(light.size(), 1e9f);
    size_t checked = (size_t)(s.birch ? s.crownBase / STEP : s.crownBase * 0.80f / STEP);   // no branches lower down
    for (int round = 0; round < 90 && !light.empty(); ++round) {
        for (size_t i = 0; i < light.size(); ++i)
            for (size_t n = checked; n < nodes.size(); ++n) {
                float d = distance(light[i], nodes[n].pos);
                if (d < nearestDistance[i]) { nearestDistance[i] = d; nearest[i] = (int)n; }
            }
        checked = nodes.size();

        std::vector<vec3> pull(nodes.size(), vec3(0.0f));
        for (size_t i = 0; i < light.size(); ++i)
            if (nearestDistance[i] < REACH) pull[nearest[i]] = pull[nearest[i]] + normalize(light[i] - nodes[nearest[i]].pos);
        size_t before = nodes.size();
        for (size_t n = 0; n < before; ++n) {
            if (dot(pull[n], pull[n]) < 1e-6f || nodes[n].children.size() > 3) continue;
            vec3 old = nodes[n].parent >= 0 ? normalize(nodes[n].pos - nodes[nodes[n].parent].pos) : UP;
            vec3 dir = normalize(normalize(pull[n]) + old * 0.55f + anyDirection(rng) * 0.22f + UP * 0.05f);
            Node next;
            next.pos = nodes[n].pos + dir * STEP;
            next.parent = (int)n;
            nodes[n].children.push_back((int)nodes.size());
            nodes.push_back(next);
        }
        if (nodes.size() == before) break;

        for (size_t i = 0; i < light.size();) {
            bool reached = nearestDistance[i] < KILL;
            for (size_t n = before; n < nodes.size() && !reached; ++n) reached = distance(light[i], nodes[n].pos) < KILL;
            if (!reached) { ++i; continue; }
            light[i] = light.back(); light.pop_back();
            nearest[i] = nearest.back(); nearest.pop_back();
            nearestDistance[i] = nearestDistance.back(); nearestDistance.pop_back();
        }
    }

    for (size_t i = 0; i < nodes.size(); ++i) nodes[i].children.clear();
    for (size_t i = 1; i < nodes.size(); ++i) nodes[nodes[i].parent].children.push_back((int)i);

    // straighten the zigzag of the growth steps
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 1; i < nodes.size(); ++i) {
            if (nodes[i].children.empty()) continue;
            vec3 sum(0.0f);
            for (size_t c = 0; c < nodes[i].children.size(); ++c) sum = sum + nodes[nodes[i].children[c]].pos;
            nodes[i].pos = mix(nodes[i].pos, (nodes[nodes[i].parent].pos + sum / (float)nodes[i].children.size()) * 0.5f, 0.5f);
        }

    // pipe model: the cross section of a branch carries those of all its twigs
    const float POWER = 2.35f, TWIG = 0.0075f;
    std::vector<float> area(nodes.size(), 0.0f);
    for (size_t k = nodes.size(); k-- > 0;) {
        Node& n = nodes[k];
        if (n.children.empty()) { area[k] = std::pow(TWIG, POWER); n.tip = 0.0f; }
        n.radius = std::pow(area[k], 1.0f / POWER) + 0.0006f * minf(n.tip / STEP, 12.0f);
        if (n.parent >= 0) {
            area[n.parent] += area[k];
            Node& p = nodes[n.parent];
            if (p.children[0] == (int)k || p.tip < n.tip + STEP) p.tip = n.tip + STEP;
        }
    }
    float widest = 0.027f * s.height * (s.birch ? 0.62f : 1.0f) / maxf(nodes[0].radius, 0.01f);
    for (size_t i = 0; i < nodes.size(); ++i) {
        Node& n = nodes[i];
        n.radius *= lerpf(1.0f, widest, smoothstep(0.01f, 0.06f, n.radius));
        if (n.pos.y < s.crownBase) n.radius *= 1.0f + 0.75f * std::exp(-n.pos.y / 0.16f);      // roots
    }
    return nodes;
}

// Branches thinner than 'thinnest' are left out; they are hidden by leaves at a distance.
void addBranches(MeshBuilder& b, const std::vector<Node>& nodes, const Material& bark, float thinnest, int maxSides, int skip, bool birch) {
    std::vector<std::pair<int, int> > starts(1, std::make_pair(-1, 0));
    while (!starts.empty()) {
        int from = starts.back().first, at = starts.back().second;
        starts.pop_back();
        std::vector<vec3> points;
        std::vector<float> radii;
        float first = nodes[at].radius;
        if (from >= 0) { points.push_back(nodes[from].pos); radii.push_back(first); }
        for (int count = 0; at >= 0; ++count) {
            int next = -1;
            for (size_t c = 0; c < nodes[at].children.size(); ++c)
                if (next < 0 || nodes[nodes[at].children[c]].radius > nodes[next].radius) next = nodes[at].children[c];
            for (size_t c = 0; c < nodes[at].children.size(); ++c)
                if (nodes[at].children[c] != next && nodes[nodes[at].children[c]].radius > thinnest)
                    starts.push_back(std::make_pair(at, nodes[at].children[c]));
            bool last = next < 0 || nodes[next].radius < thinnest;
            if (last || count % skip == 0 || nodes[at].pos.y < 0.2f) {
                points.push_back(nodes[at].pos);
                radii.push_back(last ? nodes[at].radius * 0.5f : nodes[at].radius);
            }
            at = last ? -1 : next;
        }
        int sides = clampf(first / 0.008f, 3.0f, (float)maxSides) + 0.5f;
        stem(b, points, radii, bark, sides, birch);
    }
}

// Birch: short black lines around the white trunk
void addBirchMarks(MeshBuilder& b, const std::vector<Node>& nodes, Random& rng) {
    Material black = Materials::branch(rgb(38, 34, 32));
    for (int at = 1; !nodes[at].children.empty() && nodes[at].children[0] == at + 1; ++at) {
        const Node& n = nodes[at];
        vec3 axis = normalize(nodes[at + 1].pos - n.pos), e1 = perpendicular(axis, vec3(1, 0, 0)), e2 = cross(axis, e1);
        for (int k = 0; k < 3; ++k) {
            float t = rng.next01(), a0 = rng.range(0.0f, TWO_PI), width = rng.range(0.5f, 1.7f), h = rng.range(0.006f, 0.016f);
            vec3 c = mix(n.pos, nodes[at + 1].pos, t);
            float r = lerpf(n.radius, nodes[at + 1].radius, t) + 0.002f;
            const int PARTS = 5;
            unsigned int base = (unsigned int)b.vertices.size();
            for (int i = 0; i <= PARTS; ++i) {
                float u = (float)i / PARTS, a = a0 + width * u, half = h * std::sin(PI * u);
                vec3 d = e1 * std::cos(a) + e2 * std::sin(a);
                b.addVertex(c + d * r - axis * half, d, black);
                b.addVertex(c + d * r + axis * half, d, black);
            }
            for (unsigned int i = 0; i < PARTS; ++i) {
                b.addTriangle(base + 2 * i, base + 2 * i + 2, base + 2 * i + 3);
                b.addTriangle(base + 2 * i, base + 2 * i + 3, base + 2 * i + 1);
            }
        }
    }
}

}  // namespace

namespace PlantShapes {

void leaf(MeshBuilder& b, const vec3& base, const vec3& dir, const vec3& up, float length, float width,
          const vec3& light, const vec3& color, float random, bool detailed) {
    Material m = Materials::leaf(color);
    vec3 side = cross(dir, up) * (0.5f * width), lift = up * (0.16f * width);
    vec3 left = normalize(light + side * (0.30f / width)), right = normalize(light - side * (0.30f / width));
    vec3 tip = base + dir * length - up * (0.12f * length);
    unsigned int a = b.addVertex(base, light, m, vec3(0.0f, 0.0f, random));
    unsigned int c = b.addVertex(tip, light, m, vec3(0.0f, 1.0f, random));
    if (detailed) {
        vec3 low = base + dir * (0.28f * length) + lift, high = base + dir * (0.64f * length) + lift * 0.6f;
        unsigned int l1 = b.addVertex(low - side * 0.92f, left, m, vec3(-1.0f, 0.28f, random));
        unsigned int l2 = b.addVertex(high - side * 0.80f, left, m, vec3(-1.0f, 0.64f, random));
        unsigned int r1 = b.addVertex(low + side * 0.92f, right, m, vec3(1.0f, 0.28f, random));
        unsigned int r2 = b.addVertex(high + side * 0.80f, right, m, vec3(1.0f, 0.64f, random));
        b.addTriangle(a, l2, l1);
        b.addTriangle(a, c, l2);
        b.addTriangle(a, r1, r2);
        b.addTriangle(a, r2, c);
    } else {
        vec3 middle = base + dir * (0.45f * length) + lift;
        unsigned int l = b.addVertex(middle - side, left, m, vec3(-1.0f, 0.45f, random));
        unsigned int r = b.addVertex(middle + side, right, m, vec3(1.0f, 0.45f, random));
        b.addTriangle(a, c, l);
        b.addTriangle(a, r, c);
    }
}

// ---------------------------------------------------------- broadleaf trees ---
void growTree(const TreeStyle& s, PlantModel& out) {
    Random rng(s.seed);
    float half = 0.5f * (s.height - s.crownBase);
    Crown crown(vec3(0.0f, s.crownBase + half, 0.0f), vec3(s.crownRadius, half, s.crownRadius), s.birch ? 0.18f : 0.30f, rng);
    std::vector<Node> nodes = growSkeleton(s, crown, rng);

    // leaves sit alternately along the last half metre of every twig
    std::vector<LeafSpot> spots;
    for (size_t i = 1; i < nodes.size(); ++i) {
        const Node& n = nodes[i];
        if (n.tip > 0.62f || n.pos.y < s.crownBase - 0.1f) continue;
        vec3 from = nodes[n.parent].pos, along = normalize(n.pos - from);
        int shoots = n.children.empty() ? 11 : 5;
        for (int k = 0; k < shoots; ++k) {
            // a short side shoot with leaves on both sides
            vec3 start = mix(from, n.pos, rng.next01());
            vec3 out3 = crown.outward(start);
            vec3 dir = normalize(along * 0.7f + anyDirection(rng) * 0.9f + out3 * 0.45f + UP * (s.birch ? -0.45f : 0.1f));
            float len = rng.range(0.16f, 0.36f);
            int leaves = 5;
            for (int j = 0; j < leaves; ++j) {
                LeafSpot l;
                l.pos = start + dir * (len * (j + 0.6f) / leaves) - UP * (0.05f * len * j * j / (leaves * leaves));
                vec3 side = perpendicular(dir, anyDirection(rng));
                side = perpendicular(dir, cross(dir, UP) * ((j & 1) ? 1.0f : -1.0f) + side * 0.5f);
                l.dir = normalize(dir * (j == leaves - 1 ? 1.6f : 0.55f) + side + UP * rng.range(-0.55f, 0.15f));
                l.up = perpendicular(l.dir, UP * 1.1f + out3 * 0.7f + anyDirection(rng) * 0.6f);
                l.light = normalize(l.up * 0.62f + crown.outward(l.pos) * 0.75f);
                l.size = s.leafSize * rng.range(0.75f, 1.2f);
                l.color = leafTone(s.leafColor, crown.daylight(l.pos), rng);
                spots.push_back(l);
            }
        }
    }
    shuffle(spots, rng);

    Material bark = Materials::branch(s.barkColor);
    float w = s.birch ? 0.70f : 0.62f;
    int n = (int)spots.size();
    addBranches(out.lod[0], nodes, bark, 0.0f, 12, 1, s.birch);
    addLeaves(out.lod[0], spots, n, w, true);
    addBranches(out.lod[1], nodes, bark, 0.011f, 8, 2, s.birch);
    addLeaves(out.lod[1], spots, n / 3, w, false);
    addBranches(out.lod[2], nodes, bark, 0.024f, 5, 4, s.birch);
    addLeaves(out.lod[2], spots, n / 8, w, false);
    addBranches(out.shadow, nodes, bark, 0.024f, 4, 4, s.birch);
    if (s.birch) {
        addBirchMarks(out.lod[0], nodes, rng);
        addBirchMarks(out.lod[1], nodes, rng);
    }
    addLeaves(out.shadow, spots, n / 34, w, false);
}

// ---------------------------------------------------------------- conifers ---
void growConifer(const ConiferStyle& s, PlantModel& out) {
    Random rng(s.seed);
    struct Shoot { vec3 a, b, up, light; vec3 color; float width; };
    struct Branch { vec3 a, b, up, light; vec3 color; float width; };
    std::vector<Shoot> shoots;
    std::vector<Branch> branches;
    Material bark = Materials::branch(rgb(84, 64, 48));

    std::vector<vec3> trunk;
    std::vector<float> trunkRadius;
    for (int i = 0; i <= 10; ++i) {
        float t = i / 10.0f, y = s.height * t * 0.985f;
        trunk.push_back(vec3(0.0f, y, 0.0f));
        trunkRadius.push_back(0.021f * s.height * (1.0f - 0.93f * t) + 0.05f * std::exp(-y / 0.12f));
    }

    MeshBuilder wood;                                           // branches of the near version
    float y = 0.50f;
    float turn = 0.0f;
    while (y < s.height * 0.965f) {
        float t = y / s.height;
        float reach = s.radius * std::pow(1.0f - t, 0.82f) * (t < 0.14f ? 0.82f : 1.0f) + 0.05f;
        int count = (int)(8.5f - 4.0f * t);
        turn += 1.1f;
        for (int k = 0; k < count; ++k) {
            float a = turn + TWO_PI * (k + rng.range(-0.25f, 0.25f)) / count;
            float len = reach * rng.range(0.80f, 1.12f);
            vec3 outDir(std::cos(a), 0.0f, std::sin(a));
            float start = lerpf(-0.30f, 0.75f, t * t) + rng.range(-0.08f, 0.08f);     // old branches hang down
            vec3 root(0.0f, y + rng.range(-0.10f, 0.10f), 0.0f);
            const int PARTS = 6;
            std::vector<vec3> p;
            std::vector<float> r;
            for (int i = 0; i <= PARTS; ++i) {
                float u = (float)i / PARTS;
                p.push_back(root + outDir * (len * u) + UP * (len * (start * u + 0.22f * u * u)));   // tips rise again
                r.push_back(lerpf(0.010f + 0.008f * len, 0.003f, u));
            }
            stem(wood, p, r, bark, 3, false);

            vec3 whole = normalize(p[PARTS] - p[0]);
            Branch br = {p[0] + (p[PARTS] - p[0]) * 0.12f, p[PARTS] + whole * 0.05f, perpendicular(whole, UP), vec3(0.0f), vec3(0.0f), len * 0.62f};
            br.light = normalize(outDir * 0.75f + br.up * 0.8f);
            br.color = s.needleColor * 0.72f;
            branches.push_back(br);

            // side shoots, longest near the middle, all in the plane of the branch
            int pairs = maxi(2, (int)(len / 0.105f));
            for (int i = 0; i <= pairs * 2; ++i) {
                bool tip = i == pairs * 2;
                float u = tip ? 0.80f : 0.16f + 0.80f * (i / 2 + 0.5f * (i & 1)) / pairs;
                int seg = mini((int)(u * PARTS), PARTS - 1);
                vec3 at = mix(p[seg], p[seg + 1], u * PARTS - seg), dir = normalize(p[seg + 1] - p[seg]);
                vec3 up = perpendicular(dir, UP), side = cross(dir, up) * ((i & 1) ? 1.0f : -1.0f);
                float shootLen = tip ? 0.24f * len + 0.06f : minf(0.46f * len * (1.0f - u) + 0.07f, 0.42f) * rng.range(0.8f, 1.15f);
                vec3 d = tip ? dir : normalize(dir * 0.75f + side + UP * rng.range(-0.38f, 0.02f));
                Shoot sh;
                sh.a = at;
                sh.b = at + d * shootLen;
                sh.up = perpendicular(d, up + anyDirection(rng) * 0.25f);
                sh.light = normalize(outDir * 0.70f + sh.up * 0.75f);
                float daylight = lerpf(0.50f, 1.0f, smoothstep(0.10f, 0.75f, u)) * lerpf(0.86f, 1.05f, t);
                sh.color = s.needleColor * daylight * rng.range(0.86f, 1.14f);
                sh.width = 0.115f;
                shoots.push_back(sh);
            }
        }
        y += lerpf(0.29f, 0.15f, t);
    }
    // the leading shoot at the top
    Shoot top = {vec3(0, s.height * 0.93f, 0), vec3(0, s.height * 1.02f, 0), vec3(1, 0, 0), vec3(0, 1, 0), s.needleColor, 0.10f};
    shoots.push_back(top);
    shuffle(shoots, rng);

    const vec3 NO_RIB(1.0f, 0.5f, 0.5f);
    for (int lod = 0; lod < PLANT_LODS; ++lod) {
        MeshBuilder& b = out.lod[lod];
        stem(b, trunk, trunkRadius, bark, lod == 0 ? 10 : (lod == 1 ? 7 : 4), false);
        // dark inside, seen between the branches
        Material dark = Materials::foliage(s.needleColor * 0.50f);
        b.addCone(translate(0.0f, s.height * 0.54f, 0.0f) * scale(s.radius * 0.30f, s.height * 0.86f, s.radius * 0.30f), dark, lod == 2 ? 6 : 9);
        if (lod == 0) b.append(wood, mat4());
    }

    for (size_t i = 0; i < shoots.size(); ++i) {
        const Shoot& sh = shoots[i];
        vec3 axis = sh.b - sh.a;
        float len = length(axis);
        vec3 dir = axis / len, side = cross(dir, sh.up);
        // near: every needle is one thin triangle; middle: fewer and wider ones
        for (int lod = 0; lod < 2; ++lod) {
            MeshBuilder& b = out.lod[lod];
            int needles = lod == 0 ? maxi(4, (int)(len / 0.020f)) : maxi(3, (int)(len / 0.052f));
            float halfWidth = lod == 0 ? 0.0115f : 0.031f;
            Material dull = Materials::leaf(sh.color * 0.85f), bright = Materials::leaf(sh.color * (lod == 0 ? 1.40f : 1.25f));
            for (int k = 0; k < needles * 2; ++k) {
                float u = (k * 0.5f + 0.4f) / needles;
                float s1 = (k & 1) ? 1.0f : -1.0f;
                vec3 root = sh.a + axis * u;
                vec3 d = normalize(side * s1 + dir * lerpf(0.55f, 1.6f, u) + sh.up * rng.range(0.0f, 0.75f));
                float needle = rng.range(0.060f, 0.085f) * (1.15f - 0.35f * u) * (lod == 0 ? 1.0f : 1.45f);
                vec3 n = normalize(sh.light + side * (0.35f * s1));
                unsigned int v = b.addVertex(root - dir * halfWidth, n, dull, NO_RIB);
                b.addVertex(root + dir * halfWidth, n, dull, NO_RIB);
                b.addVertex(root + d * needle, n, bright, NO_RIB);
                b.addTriangle(v, v + 1, v + 2);
            }
        }
        // far: some shoots, each one folded strip
        if (i % 4 == 0)
            leaf(out.lod[2], sh.a - dir * 0.08f, dir, sh.up, (len + 0.08f) * 1.35f, sh.width * 2.5f, sh.light, sh.color * 0.94f, 0.5f, false);
    }
    for (size_t i = 0; i < branches.size(); ++i) {
        const Branch& br = branches[i];
        float len = distance(br.a, br.b);
        leaf(out.shadow, br.a, (br.b - br.a) / len, br.up, len, br.width, br.light, br.color, 0.5f, false);
    }
    stem(out.shadow, trunk, trunkRadius, bark, 4, false);
}

// ------------------------------------------------------------------ bushes ---
void growBush(const BushStyle& s, PlantModel& out) {
    Random rng(s.seed);
    Crown crown(vec3(0.0f, s.height * 0.46f, 0.0f), vec3(s.radius, s.height * 0.54f, s.radius), 0.26f, rng);

    auto surfacePoint = [&](float depth) {
        for (;;) {
            vec3 d = anyDirection(rng);
            vec3 q = vec3(d.x * crown.radius.x, d.y * crown.radius.y, d.z * crown.radius.z);
            vec3 p = crown.center + q * (depth / crown.depth(crown.center + q));
            if (p.y > 0.03f) return p;
        }
    };

    std::vector<LeafSpot> spots;
    int shoots = (int)(640.0f * s.radius * (s.radius + s.height) * (0.07f * 0.07f) / (s.leafSize * s.leafSize)) + 60;
    for (int i = 0; i < shoots; ++i) {
        vec3 tip = surfacePoint(rng.range(0.78f, 1.06f));
        vec3 out3 = crown.outward(tip);
        vec3 dir = normalize(out3 + UP * 0.55f + anyDirection(rng) * 0.45f);
        float len = rng.range(0.10f, 0.18f);
        const int LEAVES = 6;
        for (int j = 0; j < LEAVES; ++j) {
            LeafSpot l;
            l.pos = tip - dir * (len * (LEAVES - 1 - j) / LEAVES);
            float a = 2.4f * j + i;                              // leaves wind around the shoot
            vec3 e1 = perpendicular(dir, UP), e2 = cross(dir, e1);
            vec3 side = e1 * std::cos(a) + e2 * std::sin(a);
            l.dir = normalize(dir * (0.45f + 0.25f * j / LEAVES) + side);
            l.up = perpendicular(l.dir, dir + UP * 0.5f);
            l.light = normalize(l.up * 0.6f + out3 * 0.75f);
            l.size = s.leafSize * rng.range(0.75f, 1.2f);
            float day = crown.daylight(l.pos) * smoothstep(-0.25f, 0.30f, l.pos.y / s.height);
            l.color = leafTone(s.leafColor, day * lerpf(0.82f, 1.10f, (float)j / LEAVES), rng);
            spots.push_back(l);
        }
    }
    shuffle(spots, rng);

    const int divisions[PLANT_LODS + 1] = {14, 10, 7, 7};
    int n = (int)spots.size();
    const int counts[PLANT_LODS + 1] = {n, n * 2 / 5, n / 9, n / 20};
    for (int lod = 0; lod <= PLANT_LODS; ++lod) {
        MeshBuilder& b = lod < PLANT_LODS ? out.lod[lod] : out.shadow;
        // dark inside: a smaller copy of the outline
        MeshBuilder core;
        core.addSphere(mat4(), Materials::leaf(s.leafColor * 0.34f), divisions[lod], divisions[lod] * 2 / 3);
        for (size_t i = 0; i < core.vertices.size(); ++i) {
            float rough = 0.60f + 0.08f * std::sin(core.vertices[i].normal.x * 9.0f + lod) * std::sin(core.vertices[i].normal.z * 8.0f + core.vertices[i].normal.y * 7.0f);
            vec3 d = core.vertices[i].normal, q = vec3(d.x * crown.radius.x, d.y * crown.radius.y, d.z * crown.radius.z);
            vec3 p = crown.center + q * (rough / crown.depth(crown.center + q));
            core.vertices[i].position = vec3(p.x, maxf(p.y, 0.0f), p.z);
            core.vertices[i].surface = vec4(1.0f, 0.5f, 2.5f, core.vertices[i].surface.w);
        }
        b.append(core, mat4());
        addLeaves(b, spots, counts[lod], 0.58f, lod == 0, 2.0f);
    }

    // blossoms: five petals around a yellow middle
    for (int i = 0; i < s.blossoms; ++i) {
        vec3 p = surfacePoint(1.05f);
        vec3 axis = normalize(crown.outward(p) + UP * 0.4f + anyDirection(rng) * 0.3f);
        if (p.y < s.height * 0.25f) continue;
        vec3 e1 = perpendicular(axis, UP), e2 = cross(axis, e1);
        float size = rng.range(0.045f, 0.065f);
        vec3 color = s.blossomColor * rng.range(0.88f, 1.0f);
        for (int k = 0; k < 5; ++k) {
            float a = TWO_PI * k / 5.0f;
            vec3 d = normalize(e1 * std::cos(a) + e2 * std::sin(a) + axis * 0.35f);
            for (int lod = 0; lod < 2; ++lod)
                leaf(out.lod[lod], p, d, perpendicular(d, axis), size, size * 0.85f, axis, color, 4.5f, lod == 0);
        }
        if (i % 2 == 0) leaf(out.lod[2], p - e1 * size, e1, axis, size * 2.2f, size * 2.0f, axis, color, 4.5f, false);
        MeshBuilder heart;
        heart.addSphere(translate(p + axis * 0.008f) * scale(0.018f), Materials::leaf(rgb(235, 190, 60)), 5, 4);
        for (size_t v = 0; v < heart.vertices.size(); ++v) heart.vertices[v].surface = vec4(1.0f, 0.5f, 4.5f, heart.vertices[v].surface.w);
        out.lod[0].append(heart, mat4());
    }
}

}
