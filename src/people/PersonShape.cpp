// =============================================================================
//  PersonShape.cpp  -  Body, clothes, face and hair of a visitor
// -----------------------------------------------------------------------------
//  All parts are smooth solids (see Sculpt.h). The clothes are the body made a little
//  thicker and cut off at the hem, so they always fit. Coordinates: metres, origin
//  between the hip joints, arms and legs a little apart; forward = -Z.
//
//  "Arm space" and "leg space": the limb hangs straight down from its joint at the
//  origin, +x = away from the body. Left and right are mirrored copies.
// =============================================================================
#include "people/Person.h"
#include "people/Sculpt.h"

using namespace skeleton;
using namespace sculpting;

namespace {

float noise3(const vec3& p) {      // cheap smooth pseudo noise in [-1, 1]
    return std::sin(p.x + 1.3f * std::sin(p.y * 0.8f + 1.0f)) * std::sin(p.y + 1.1f * std::sin(p.z * 0.9f + 2.0f)) *
           std::sin(p.z + 1.2f * std::sin(p.x * 0.7f + 4.0f));
}

// The pattern number travels in the emissive channel, which clothes do not need (surface.glsl).
Material cloth(const vec3& c, float pattern = 0.0f) {
    Material m = Materials::withSurface(Materials::fabric(c), SurfaceType::Cloth);
    m.emissive = pattern;
    return m;
}

float sqr(float x) { return x * x; }
float side01(float lo, float hi, float x) { return smoothstep(lo, hi, x); }

BoneWeights weights(int a, float wa, int b = 0, float wb = 0.0f, int c = 0, float wc = 0.0f, int d = 0, float wd = 0.0f) {
    BoneWeights w;
    w.bone[0] = (float)a; w.bone[1] = (float)b; w.bone[2] = (float)c; w.bone[3] = (float)d;
    w.weight[0] = wa; w.weight[1] = wb; w.weight[2] = wc; w.weight[3] = wd;
    return w;
}

// Turns a point into the space of the arm or leg that hangs at 'angle' from (jointX, jointY).
vec3 limbSpace(const vec3& p, float jointX, float jointY, float angle) {
    float dx = std::fabs(p.x) - jointX, dy = p.y - jointY, c = std::cos(angle), s = std::sin(angle);
    return vec3(dx * c + dy * s, dy * c - dx * s, p.z);
}
vec3 armSpace(const vec3& p) { return limbSpace(p, SHOULDER_X, SHOULDER_Y, REST_ARM); }
vec3 legSpace(const vec3& p) { return limbSpace(p, HIP_X, 0.0f, REST_LEG); }

class Sculptor {
public:
    Sculptor(PersonShape& out, const PersonStyle& style, int detail) : o(out), st(style), lod(detail) {
        fem = style.female ? 1.0f : 0.0f;
        fat = style.build;
        kid = style.child ? 1.0f : 0.0f;
        thick = (1.0f - 0.10f * fem) * (0.94f + 0.16f * fat);      // thickness of the limbs
        skin = Material(style.skin, 0.40f, 0.72f, 0.07f, 12.0f, 0.0f, SurfaceType::Skin);
        // emissive channel of hair: 0 = scalp, up to 1 = tips; negative = closed surface seen from afar
        hair = Material(style.hairColor, 0.42f, 0.80f, 0.02f, 10.0f, lod == 0 ? 0.0f : -0.55f, SurfaceType::Hair);
        shirt = cloth(style.shirt, (float)style.shirtCloth);
        bottom = cloth(style.bottomColor, (float)style.bottomCloth);
        shoe = Material(style.shoes, 0.36f, 0.85f, 0.18f, 14.0f);
        sole = Material(rgb(214, 210, 202), 0.36f, 0.85f, 0.10f, 10.0f);
        restMatrices(rest);
    }

    void buildAll() {
        shirtPart();
        if (st.bottom == PersonStyle::Skirt) skirtPart();
        else trousersPart();
        if (lod < 3) neckPart();
        armSkinPart();
        headPart();
        if (st.backpack) backpackPart();
        if (st.bottom != PersonStyle::Trousers) legSkinPart();
        shoePart();
        sortShinsLast();
    }

private:
    PersonShape& o;
    const PersonStyle& st;
    int lod;
    float fem, fat, kid, thick;
    Material skin, hair, shirt, bottom, shoe, sole;
    mat4 rest[BONE_COUNT];
    std::vector<unsigned int> strandTriangles;

    float pick(float near, float middle, float far) const { return lod == 0 ? near : (lod == 1 ? middle : (lod == 2 ? far : far * 1.45f)); }

    // ---- mesh output ----
    template <class Distance, class Paint, class Weigh>
    void part(const Axis& X, const Axis& Y, const Axis& Z, const Distance& d, const Paint& paint, const Weigh& weigh) {
        sculpt(X, Y, Z, d,
               [&](const vec3& p, const vec3& n) {
                   o.weights.push_back(weigh(p));
                   return o.mesh.addVertex(p, n, paint(p), p);
               },
               [&](unsigned int a, unsigned int b, unsigned int c) { o.mesh.addTriangle(a, b, c); });
    }

    // A part modelled once in the space of a limb and placed left and right.
    template <class Distance, class Paint, class Weigh>
    void pairOfParts(const Axis& X, const Axis& Y, const Axis& Z, const Distance& d, const Paint& paint, const Weigh& weigh,
                     int bone, const vec3& origin) {
        MeshBuilder one;
        sculpt(X, Y, Z, d, [&](const vec3& p, const vec3& n) { return one.addVertex(p, n, paint(p), p); },
               [&](unsigned int a, unsigned int b, unsigned int c) { one.addTriangle(a, b, c); });
        for (int side = 0; side < 2; ++side) {
            float s = side == 0 ? -1.0f : 1.0f;
            mat4 M = rest[bone + side] * translate(origin);
            unsigned int base = (unsigned int)o.mesh.vertices.size();
            for (size_t i = 0; i < one.vertices.size(); ++i) {
                Vertex v = one.vertices[i];
                BoneWeights w = weigh(v.position);
                for (int k = 0; k < 4; ++k) if (w.weight[k] > 0.0f && w.bone[k] >= UPPER_ARM_L && w.bone[k] <= FOOT_R) w.bone[k] += (float)side;
                v.position = transformPoint(M, vec3(s * v.position.x, v.position.y, v.position.z));
                v.normal = transformVector(M, vec3(s * v.normal.x, v.normal.y, v.normal.z));
                o.mesh.vertices.push_back(v);
                o.weights.push_back(w);
            }
            for (size_t i = 0; i < one.indices.size(); i += 3)
                o.mesh.addTriangle(base + one.indices[i], base + one.indices[i + (side ? 1 : 2)], base + one.indices[i + (side ? 2 : 1)]);
        }
    }

    // Vertices of simple shapes (eyes, glasses) that follow one bone
    void attach(const MeshBuilder& b, const mat4& M, int bone) {
        o.mesh.append(b, M);
        o.weights.resize(o.mesh.vertices.size(), weights(bone, 1.0f));
    }

    // Moves the vertices next to a cut (hem of a sleeve, shirt or trouser leg) exactly onto it:
    // the grid alone would leave a ragged edge. toEdge returns the way to the cut line.
    template <class ToEdge>
    void straightenHem(size_t first, float reach, const ToEdge& toEdge) {
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {
            Vertex& v = o.mesh.vertices[i];
            vec3 way = toEdge(v.position);
            float dist = length(way);
            if (dist > reach || dist < 1e-6f) continue;
            v.position += way;
            vec3 axis = way / dist, flat = v.normal - axis * dot(axis, v.normal);
            if (length(flat) > 0.15f) v.normal = normalize(flat);
        }
    }
    static vec3 toSleeve(const vec3& p, float sleeve) {              // along the arm
        vec3 a = armSpace(p);
        float s = p.x < 0.0f ? -1.0f : 1.0f;
        if (std::sqrt(a.x * a.x + a.z * a.z) > 0.12f) return vec3(9.0f);
        return vec3(-s * std::sin(REST_ARM), std::cos(REST_ARM), 0.0f) * (-sleeve - a.y);
    }
    static vec3 toTrouserHem(const vec3& p, float length) {          // along the leg
        vec3 l = legSpace(p);
        float s = p.x < 0.0f ? -1.0f : 1.0f;
        return vec3(-s * std::sin(REST_LEG), std::cos(REST_LEG), 0.0f) * (-length - l.y);
    }

    // Surface through the points f(u, v), 0 <= u, v <= 1
    template <class Point, class Weigh>
    void sheet(int nu, int nv, const Point& f, const Material& mat, const Weigh& weigh) {
        unsigned int base = (unsigned int)o.mesh.vertices.size();
        const float h = 0.004f;
        for (int i = 0; i <= nu; ++i)
            for (int k = 0; k <= nv; ++k) {
                float u = (float)i / nu, v = (float)k / nv;
                vec3 p = f(u, v), du = f(minf(1.0f, u + h), v) - f(maxf(0.0f, u - h), v), dv = f(u, minf(1.0f, v + h)) - f(u, maxf(0.0f, v - h));
                vec3 n = cross(du, dv);
                o.mesh.addVertex(p, length(n) > 1e-12f ? n : vec3(0, 1, 0), mat, p);
                o.weights.push_back(weigh(p));
            }
        for (int i = 0; i < nu; ++i)
            for (int k = 0; k < nv; ++k) {
                unsigned int a = base + i * (nv + 1) + k, b = a + nv + 1;
                o.mesh.addTriangle(a, b, b + 1);
                o.mesh.addTriangle(a, b + 1, a + 1);
            }
    }

    void sortShinsLast() {
        std::vector<unsigned int> upper, lower;
        for (size_t i = 0; i < o.mesh.indices.size(); i += 3) {
            float low = 0.0f;
            for (int k = 0; k < 3; ++k) {
                const BoneWeights& w = o.weights[o.mesh.indices[i + k]];
                for (int j = 0; j < 4; ++j) if (w.bone[j] >= SHIN_L && w.bone[j] <= FOOT_R) low += w.weight[j];
            }
            std::vector<unsigned int>& list = low > 2.0f ? lower : upper;
            for (int k = 0; k < 3; ++k) list.push_back(o.mesh.indices[i + k]);
        }
        o.indicesWithoutShins = (unsigned int)upper.size();
        upper.insert(upper.end(), lower.begin(), lower.end());
        o.strandIndex = (unsigned int)upper.size();
        upper.insert(upper.end(), strandTriangles.begin(), strandTriangles.end());
        o.mesh.indices.swap(upper);
    }

    // ---- shape of the body ----
    float torso(const vec3& p) const {
        vec3 q(std::fabs(p.x), p.y, p.z);                          // left and right are equal
        float d = ellipsoid(p, vec3(0, 0.02f, 0.010f), vec3(0.158f + 0.010f * fem + 0.020f * fat, 0.120f, 0.105f + 0.015f * fat));
        d = smoothUnion(d, sphere(q, vec3(0.070f, -0.040f, 0.045f), 0.080f + 0.006f * fem), 0.05f);
        d = smoothUnion(d, ellipsoid(p, vec3(0, 0.17f, -0.022f * fat), vec3(0.134f - 0.016f * fem + 0.030f * fat, 0.150f, 0.090f + 0.040f * fat)), 0.07f);
        d = smoothUnion(d, ellipsoid(p, vec3(0, 0.335f, 0.008f), vec3(0.138f - 0.014f * fem + 0.016f * fat, 0.170f, 0.094f + 0.014f * fat)), 0.06f);
        float shoulder = SHOULDER_X - 0.014f * fem - 0.022f * kid;
        d = smoothUnion(d, limb(q, vec3(0.0f, 0.455f, 0.012f), vec3(shoulder - 0.03f, 0.448f, 0.004f), 0.066f, 0.042f), 0.05f);
        d = smoothUnion(d, limb(q, vec3(0.0f, 0.560f, 0.022f), vec3(shoulder - 0.02f, 0.472f, 0.010f), 0.036f, 0.032f), 0.045f);
        if (st.female && !st.child) d = smoothUnion(d, sphere(q, vec3(0.060f, 0.330f, -0.062f), 0.043f), 0.055f);
        else if (!st.child) d = smoothUnion(d, ellipsoid(q, vec3(0.060f, 0.385f, -0.058f), vec3(0.080f, 0.060f, 0.032f)), 0.06f);
        return d;
    }

    float armBody(const vec3& a) const {                            // a in arm space
        float d = sphere(a, vec3(-0.010f - 0.010f * fem, -0.014f, 0.0f), 0.045f * thick);                                    // deltoid
        d = smoothUnion(d, limb(a, vec3(0), vec3(0, -UPPER_ARM, 0), 0.039f * thick, 0.033f * thick), 0.03f);
        d = smoothUnion(d, ellipsoid(a, vec3(0, -0.13f, -0.012f), vec3(0.034f, 0.080f, 0.036f) * thick), 0.02f);
        d = smoothUnion(d, limb(a, vec3(0, -UPPER_ARM, 0), vec3(0, -UPPER_ARM - FOREARM, 0), 0.036f * thick, 0.0225f), 0.02f);
        return smoothUnion(d, ellipsoid(a, vec3(0.002f, -UPPER_ARM - 0.065f, 0), vec3(0.037f, 0.085f, 0.037f) * thick), 0.025f);
    }

    float legBody(const vec3& l) const {                            // l in leg space
        float d = limb(l, vec3(0, 0.0f, 0), vec3(0, -THIGH, -0.004f), 0.083f * thick + 0.006f * fem, 0.052f * thick);
        d = smoothUnion(d, limb(l, vec3(0, -THIGH, -0.004f), vec3(0, -THIGH - SHIN, 0.008f), 0.050f * thick, 0.034f), 0.03f);
        return smoothUnion(d, ellipsoid(l, vec3(0.002f, -THIGH - 0.11f, 0.022f), vec3(0.047f, 0.110f, 0.046f) * thick), 0.03f);   // calf
    }

    // ---- which bones move a point of the clothes or the neck ----
    BoneWeights bodyWeights(const vec3& p) const {
        vec3 a = armSpace(p);
        float along = -a.y, radial = std::sqrt(a.x * a.x + a.z * a.z);
        float lower = smoothstep(0.09f, 0.17f, along);           // below the armpit the sleeve is far from the body
        float arm = smoothstep(-0.045f, 0.075f, along) * (1.0f - smoothstep(0.052f + 0.026f * lower, 0.088f + 0.030f * lower, radial));
        int side = p.x < 0.0f ? 0 : 1;
        if (arm > 0.001f) {
            float fore = smoothstep(-0.045f, 0.045f, along - UPPER_ARM) * arm;
            return weights(CHEST, 1.0f - arm, UPPER_ARM_L + side, arm - fore, FOREARM_L + side, fore);
        }
        float chest = smoothstep(0.02f, 0.22f, p.y);
        float head = smoothstep(0.545f, 0.620f, p.y);
        if (head > 0.0f) return weights(CHEST, 1.0f - head, HEAD, head);
        // the hem follows the thighs a little when somebody sits
        float leg = 0.6f * (1.0f - smoothstep(-0.09f, 0.02f, p.y));
        return weights(PELVIS, 1.0f - chest - leg, CHEST, chest, SKIRT, leg);
    }

    BoneWeights legWeights(const vec3& p) const {
        int side = p.x < 0.0f ? 0 : 1;
        vec3 l = legSpace(p);
        float leg = (1.0f - smoothstep(-0.115f, 0.075f, p.y)) * smoothstep(-0.005f, 0.045f, std::fabs(p.x) + maxf(0.0f, -0.10f - p.y));
        float shin = smoothstep(-0.055f, 0.055f, -l.y - THIGH) * leg;
        return weights(PELVIS, 1.0f - leg, THIGH_L + side, leg - shin, SHIN_L + side, shin);
    }

    // ---- clothes ----
    float shirtBody(const vec3& p) const {
        const float loose = 0.012f + 0.004f * kid;
        float body = torso(p) - loose;
        // below the chest the cloth hangs down and does not follow the waist
        float drop = st.bottom == PersonStyle::Skirt ? 0.0f : saturate((0.25f - p.y) / 0.30f);   // tucked into a skirt
        float w = 0.146f + 0.030f * fat - 0.012f * fem + (0.034f + 0.010f * fem) * drop, depth = 0.102f + 0.030f * fat + 0.024f * drop;
        float tube = (std::sqrt((p.x * p.x) / (w * w) + (p.z * p.z) / (depth * depth)) - 1.0f) * depth;
        body = smoothUnion(body, tube + 0.45f * maxf(0.0f, p.y - 0.17f), 0.06f);
        vec3 a = armSpace(p);
        float arm = armBody(a) - loose - 0.011f * smoothstep(0.02f, 0.20f, -a.y) * (st.sleeve < 0.3f ? 1.0f : 0.35f);
        arm = smoothBoth(arm, -a.y - st.sleeve, 0.010f);
        return smoothUnion(body, arm, 0.035f);
    }

    void shirtPart() {
        const float sleeve = st.sleeve, hem = st.bottom == PersonStyle::Skirt ? 0.03f : -0.055f;
        auto d = [&](const vec3& p) {
            float all = shirtBody(p);
            if (std::fabs(all) > 0.05f) return all;
            vec3 a = armSpace(p);
            // folds: at the armpits, across the belly and above the hem
            float folds = noise3(vec3(p.x * 17.0f + 2.0f, p.y * 24.0f + p.x * 11.0f, p.z * 19.0f)) * (0.4f + 0.7f * side01(0.30f, 0.02f, p.y))
                        + 0.9f * noise3(vec3(p.x * 38.0f + 3.0f, p.y * 11.0f, p.z * 38.0f)) * side01(0.20f, -0.05f, p.y);
            if (sleeve > 0.3f) folds += 0.8f * std::sin(a.y * 95.0f + 9.0f * a.x + 2.0f * std::sin(40.0f * a.z)) * side01(0.12f, 0.03f, std::fabs(-a.y - UPPER_ARM));
            all += 0.0026f * folds;
            all = smoothBoth(all, hem - p.y + 0.006f * std::sin(9.0f * p.x + 1.0f), 0.012f);
            // neckline, see collar()
            return p.y > 0.42f ? smoothBoth(all, COLLAR - 0.010f - neckDistance(p), 0.006f) : all;
        };
        float xz = pick(0.0165f, 0.030f, 0.048f), y = pick(0.020f, 0.040f, 0.075f);
        float reach = SHOULDER_X + (sleeve + 0.10f) * std::sin(REST_ARM) + 0.05f, low = minf(-0.09f, SHOULDER_Y - (sleeve + 0.06f) * std::cos(REST_ARM) - 0.06f);
        size_t first = o.mesh.vertices.size();
        part(Axis(-reach).to(reach, xz), Axis(low).to(0.40f, y).to(0.62f, pick(0.011f, 0.028f, 0.06f)), Axis(-0.24f).to(0.21f, xz), d,
             [&](const vec3&) { return shirt; }, [&](const vec3& p) { return bodyWeights(p); });
        straightenHem(first, 0.75f * xz, [&](const vec3& p) { return toSleeve(p, sleeve); });
        straightenHem(first, 0.75f * y, [&](const vec3& p) {
            return std::fabs(p.x) < 0.24f ? vec3(0.0f, hem + 0.006f * std::sin(9.0f * p.x + 1.0f) - p.y, 0.0f) : vec3(9.0f);
        });
        for (size_t i = first; lod < 2 && i < o.mesh.vertices.size(); ++i) {      // smooth neckline under the collar
            vec3& p = o.mesh.vertices[i].position;
            float r = neckDistance(p);
            if (p.y < 0.42f || r > COLLAR + 0.005f || r < 0.02f) continue;
            p.x *= (COLLAR - 0.004f) / r;
            p.z = 0.010f + (p.z - 0.010f) * (COLLAR - 0.004f) / r;
            p.y = clothHeight(p.x, p.z);
        }
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {     // stripes run around the sleeves
            vec3 p = o.mesh.vertices[i].position;
            const BoneWeights& w = o.weights[i];
            float arm = w.weight[1] * (w.bone[1] >= UPPER_ARM_L && w.bone[1] <= FOREARM_R ? 1.0f : 0.0f) + w.weight[2] * (w.bone[2] >= FOREARM_L && w.bone[2] <= FOREARM_R ? 1.0f : 0.0f);
            o.mesh.vertices[i].surface.y = lerpf(p.y, SHOULDER_Y + armSpace(p).y, arm);
        }
        if (lod < 2) collar();
    }

    static constexpr float COLLAR = 0.066f;
    static float neckDistance(const vec3& p) { return std::sqrt(p.x * p.x + (p.z - 0.010f) * (p.z - 0.010f)); }

    // Upper side of the shirt at a point seen from above
    float clothHeight(float x, float z) const {
        float above = 0.62f;
        while (above > 0.40f && shirtBody(vec3(x, above, z)) > 0.0f) above -= 0.008f;
        float below = above;
        above += 0.008f;
        for (int step = 0; step < 8; ++step) {
            float middle = 0.5f * (above + below);
            (shirtBody(vec3(x, middle, z)) > 0.0f ? above : below) = middle;
        }
        return above;
    }

    // Knitted band around the neckline, lies on the shirt
    void collar() {
        const int N = (int)pick(36, 18, 12), M = 8;
        Material band = shirt;
        band.color = shirt.color * 0.90f;
        unsigned int base = (unsigned int)o.mesh.vertices.size();
        for (int i = 0; i <= N; ++i) {
            float a = TWO_PI * i / N;
            vec3 out(std::cos(a), 0.0f, std::sin(a));
            vec3 center = vec3(0.0f, 0.62f, 0.010f) + out * (COLLAR + 0.001f);
            center.y = clothHeight(center.x, center.z);
            float slope = (shirtBody(center + out * 0.004f) - shirtBody(center - out * 0.004f)) / maxf(0.002f, shirtBody(center + vec3(0, 0.004f, 0)) - shirtBody(center - vec3(0, 0.004f, 0)));
            vec3 along = normalize(out - vec3(0, clampf(slope, -1.5f, 1.5f), 0)), up = normalize(vec3(0, 1, 0) - along * along.y);
            for (int k = 0; k <= M; ++k) {
                float b = TWO_PI * k / M;
                vec3 n = along * (std::cos(b) / 0.0110f) + up * (std::sin(b) / 0.0034f);
                vec3 p = center + along * (0.0110f * std::cos(b)) + up * (0.0034f * std::sin(b));
                o.mesh.addVertex(p, n, band, p);
                o.weights.push_back(bodyWeights(vec3(0.0f, p.y, p.z)));
            }
        }
        for (int i = 0; i < N; ++i)
            for (int k = 0; k < M; ++k) {
                unsigned int v0 = base + i * (M + 1) + k, v1 = v0 + M + 1;
                o.mesh.addTriangle(v0, v0 + 1, v1 + 1);
                o.mesh.addTriangle(v0, v1 + 1, v1);
            }
    }

    void trousersPart() {
        const bool shorts = st.bottom == PersonStyle::Shorts;
        const float length = shorts ? 0.47f : THIGH + SHIN + 0.030f;
        auto d = [&](const vec3& p) {
            vec3 l = legSpace(p);
            float hips = p.y > -0.20f ? maxf(smoothUnion(torso(p) - 0.005f, ellipsoid(p, vec3(0, -0.035f, -0.004f), vec3(0.095f, 0.085f, 0.098f)), 0.03f), p.y - 0.085f) : 1.0f;
            // the lower legs are cut straighter than the leg itself
            float leg = legBody(l) - 0.009f;
            leg = smoothUnion(leg, limb(l, vec3(0, -0.10f, 0), vec3(0, -THIGH - SHIN - 0.02f, 0.006f), 0.074f * thick, shorts ? 0.085f : 0.056f), 0.02f);
            float down = -l.y;
            if (minf(leg, hips) > 0.06f) return minf(leg, hips);
            float folds = 0.8f * std::sin(l.y * 80.0f + 22.0f * l.x) * side01(0.11f, 0.0f, std::fabs(down - THIGH)) * (l.z > 0 ? 1.0f : 0.5f)
                        + 1.1f * std::sin(l.y * 105.0f + 16.0f * l.x + 14.0f * l.z) * side01(0.66f, 0.80f, down)
                        + 0.8f * noise3(vec3(l.x * 30.0f, l.y * 14.0f, l.z * 30.0f));
            leg += 0.0032f * folds;
            leg = smoothBoth(leg, down - length, 0.012f);
            float inner = std::fabs(p.x) - 0.004f;                   // seam between the legs
            leg = p.y < -0.13f ? maxf(leg, -inner) : leg;
            return smoothUnion(hips, leg, 0.045f);
        };
        float xz = pick(0.0155f, 0.028f, 0.044f), y = pick(0.026f, 0.050f, 0.095f);
        float reach = 0.24f;
        size_t first = o.mesh.vertices.size();
        part(Axis(-reach).to(reach, xz), Axis(-length - 0.03f).to(0.11f, y), Axis(-0.19f).to(0.19f, xz), d,
             [&](const vec3&) { return bottom; }, [&](const vec3& p) { return legWeights(p); });
        straightenHem(first, 0.75f * y, [&](const vec3& p) { return toTrouserHem(p, length); });
    }

    void skirtPart() {
        auto d = [&](const vec3& p) {
            float down = saturate((0.10f - p.y) / 0.56f), angle = std::atan2(p.z, p.x);
            float rx = 0.152f + 0.032f * fat + 0.113f * std::sqrt(down), rz = 0.116f + 0.040f * fat + 0.122f * std::sqrt(down);
            float ripple = 0.016f * down * std::sin(9.0f * angle + 1.5f * std::sin(2.0f * angle));
            float r = std::sqrt((p.x * p.x) / (rx * rx) + (p.z * p.z) / (rz * rz));
            return smoothBoth((r - 1.0f) * minf(rx, rz) - ripple, maxf(p.y - 0.10f, -0.46f - p.y), 0.010f);
        };
        float xz = pick(0.018f, 0.032f, 0.050f);
        unsigned int first = (unsigned int)o.mesh.indices.size();
        part(Axis(-0.31f).to(0.31f, xz), Axis(-0.50f).to(0.13f, pick(0.026f, 0.05f, 0.08f)), Axis(-0.29f).to(0.29f, xz), d,
             [&](const vec3&) { return bottom; },
             [&](const vec3& p) {
                 int side = p.x < 0.0f ? 0 : 1;
                 float cloth = 1.0f - smoothstep(-0.12f, 0.08f, p.y);
                 float leg = cloth * 0.72f * smoothstep(0.0f, 0.09f, std::fabs(p.x));
                 return weights(PELVIS, 1.0f - cloth, SKIRT, cloth - leg, THIGH_L + side, leg);
             });
        // open at the bottom
        std::vector<unsigned int> keep(o.mesh.indices.begin(), o.mesh.indices.begin() + first);
        for (size_t i = first; i < o.mesh.indices.size(); i += 3) {
            int flat = 0;
            for (int k = 0; k < 3; ++k) {
                const Vertex& v = o.mesh.vertices[o.mesh.indices[i + k]];
                if (v.position.y < -0.44f && v.normal.y < -0.93f) ++flat;
            }
            if (flat < 3) for (int k = 0; k < 3; ++k) keep.push_back(o.mesh.indices[i + k]);
        }
        o.mesh.indices.swap(keep);
    }

    void backpackPart() {
        Material bag = cloth(mix(st.bottomColor, rgb(150, 60, 40), 0.55f));
        auto d = [&](const vec3& p) {
            vec3 q(std::fabs(p.x), p.y, p.z);
            float pack = roundBox(p, vec3(0, 0.29f, 0.175f), vec3(0.125f, 0.175f, 0.065f), 0.05f);
            pack = smoothUnion(pack, roundBox(p, vec3(0, 0.21f, 0.235f), vec3(0.095f, 0.080f, 0.035f), 0.025f), 0.012f);
            pack += 0.003f * noise3(p * 30.0f);
            float back = torso(p) - 0.014f;
            // seams along the edges and across the front pocket
            pack += 0.0035f * std::exp(-sqr((q.x - 0.108f) / 0.006f)) + 0.0030f * std::exp(-sqr((p.y - 0.375f) / 0.005f));
            return maxf(pack, -back);
        };
        float s = pick(0.0145f, 0.026f, 0.045f);
        part(Axis(-0.19f).to(0.19f, s), Axis(0.08f).to(0.60f, s), Axis(-0.17f).to(0.30f, s), d,
             [&](const vec3&) { return bag; }, [&](const vec3&) { return weights(CHEST, 1.0f); });

        // Straps: a padded band on the shirt, from below the arm over the shoulder to the back.
        const float width = st.child ? 0.017f : 0.021f;
        Material strap = bag;
        strap.color = bag.color * 0.80f;
        for (int side = -1; side <= 1; side += 2)
            sheet((int)pick(30, 18, 10), 6, [&](float u, float v) {
                float angle = radians(lerpf(-62.0f, 215.0f, u)), across = (2.0f * v - 1.0f) * (float)side;
                float x = 0.094f + 0.018f * smoothstep(0.38f, 0.18f, 0.40f + 0.25f * std::sin(angle)) + across * width;
                auto at = [&](float r) { return vec3(side * x, 0.40f + r * std::sin(angle), 0.010f - r * std::cos(angle)); };
                float outside = 0.34f, inside;                       // from outside onto the cloth
                while (outside > 0.02f && shirtBody(at(outside)) > 0.0f) outside -= 0.012f;
                inside = outside; outside += 0.012f;
                for (int step = 0; step < 9; ++step) {
                    float middle = 0.5f * (inside + outside);
                    (shirtBody(at(middle)) > 0.0f ? outside : inside) = middle;
                }
                float edge = across * across * across * across;
                return at(outside + 0.011f - 0.014f * edge);
            }, strap, [&](const vec3&) { return weights(CHEST, 1.0f); });
    }

    // ---- skin ----
    void neckPart() {
        auto d = [&](const vec3& p) {
            float neck = limb(p, vec3(0, 0.47f, 0.020f), vec3(0, 0.65f, 0.008f), 0.053f - 0.007f * fem - 0.006f * kid + 0.006f * fat, 0.050f - 0.007f * fem - 0.006f * kid + 0.006f * fat);
            float all = smoothUnion(torso(p), neck, 0.035f);
            // tendons and collar bones
            vec3 q(std::fabs(p.x), p.y, p.z);
            all = smoothUnion(all, limb(q, vec3(0.012f, 0.512f, -0.050f), vec3(0.055f, 0.516f, -0.036f), 0.004f, 0.003f), 0.014f);
            // under the collar the skin stays below the cloth
            if (neckDistance(p) > COLLAR + 0.006f) all = maxf(all, shirtBody(p) + 0.006f);
            return maxf(all, maxf(std::sqrt(p.x * p.x + p.z * p.z) - 0.085f, maxf(0.46f - p.y, p.y - 0.655f)));
        };
        float s = pick(0.0105f, 0.021f, 0.035f);
        part(Axis(-0.10f).to(0.10f, s), Axis(0.44f).to(0.67f, s), Axis(-0.10f).to(0.12f, s), d,
             [&](const vec3&) { return skin; }, [&](const vec3& p) { return bodyWeights(vec3(0.0f, p.y, p.z)); });
    }

    void armSkinPart() {
        const float start = st.sleeve - 0.025f, wrist = UPPER_ARM + FOREARM;
        auto hand = [&](const vec3& a) {
            vec3 h(a.x, a.y + wrist, a.z);                           // origin = wrist, palm faces the body (-x)
            float d = roundBox(h, vec3(0.0f, -0.052f, 0.0f), vec3(0.0135f, 0.044f, 0.040f), 0.013f);
            d = smoothUnion(d, limb(h, vec3(0, 0.02f, 0), vec3(0, -0.02f, 0), 0.022f, 0.021f), 0.025f);
            static const float base[4] = {-0.0300f, -0.0105f, 0.0090f, 0.0275f}, length[4] = {0.068f, 0.076f, 0.071f, 0.055f};
            for (int i = 0; i < 4; ++i) {                            // relaxed fingers, slightly bent
                vec3 k(0.001f, -0.088f + 0.004f * std::fabs(i - 1.0f), base[i]);
                vec3 m = k + vec3(-0.010f - 0.002f * i, -0.52f * length[i], 0.0f), t = m + vec3(-0.021f - 0.002f * i, -0.40f * length[i], 0.0f);
                d = smoothUnion(d, minf(limb(h, k, m, 0.0092f, 0.0083f), limb(h, m, t, 0.0083f, 0.0070f)), 0.005f);
            }
            vec3 b(-0.004f, -0.022f, -0.030f), m(-0.016f, -0.055f, -0.055f), t(-0.022f, -0.086f, -0.060f);
            d = smoothUnion(d, limb(h, b, m, 0.0150f, 0.0105f), 0.014f);
            return smoothUnion(d, limb(h, m, t, 0.0105f, 0.0080f), 0.004f);
        };
        auto d = [&](const vec3& a) { return maxf(smoothUnion(armBody(a), hand(a), 0.012f), a.y + start); };
        Axis X(-0.075f), Y(-0.735f), Z(-0.095f);
        if (lod == 0) { X.to(-0.045f, 0.010f).to(0.02f, 0.0066f).to(0.065f, 0.0120f); Y.to(-0.60f, 0.0085f).to(-0.53f, 0.0120f).to(-start + 0.02f, 0.028f); Z.to(0.060f, 0.0060f); }
        else { float s = pick(0, 0.0170f, 0.027f); X.to(0.065f, s); Y.to(-0.50f, s).to(-start + 0.03f, pick(0, 0.045f, 0.09f)); Z.to(0.065f, s); }
        pairOfParts(X, Y, Z, d, [&](const vec3&) { return skin; },
                    [&](const vec3& a) {
                        float fore = smoothstep(-0.045f, 0.045f, -a.y - UPPER_ARM);
                        return weights(UPPER_ARM_L, 1.0f - fore, FOREARM_L, fore);
                    }, UPPER_ARM_L, vec3(0.0f));
    }

    void legSkinPart() {
        float top = st.bottom == PersonStyle::Skirt ? 0.26f : 0.42f;
        auto d = [&](const vec3& l) { return maxf(legBody(l), maxf(l.y + top, -THIGH - SHIN - 0.05f - l.y)); };
        float s = pick(0.013f, 0.024f, 0.036f);
        pairOfParts(Axis(-0.10f).to(0.10f, s), Axis(-0.88f).to(-top + 0.03f, pick(0.024f, 0.045f, 0.08f)), Axis(-0.09f).to(0.10f, s), d,
                    [&](const vec3&) { return skin; },
                    [&](const vec3& l) {
                        float shin = smoothstep(-0.045f, 0.045f, -l.y - THIGH), foot = smoothstep(-0.03f, 0.02f, -l.y - THIGH - SHIN);
                        return weights(THIGH_L, 1.0f - shin, SHIN_L, shin - foot, FOOT_L, foot);
                    }, THIGH_L, vec3(0.0f));
    }

    void shoePart() {
        auto footprint = [](const vec3& p) {                         // seen from above
            vec3 f(p.x, 0.0f, p.z);
            float d = limb(f, vec3(0.002f, 0, 0.030f), vec3(0.0f, 0, -0.040f), 0.033f, 0.034f);
            return smoothUnion(d, limb(f, vec3(0.004f, 0, -0.085f), vec3(-0.004f, 0, -0.140f), 0.042f, 0.034f), 0.03f);
        };
        auto d = [&](const vec3& p) {                                // origin = ankle
            float outline = footprint(p);
            // the upper gets lower towards the toes
            float roof = p.y + 0.082f - (0.112f - 0.066f * smoothstep(0.0f, -0.145f, p.z));
            float upper = smoothUnion(ellipsoid(p, vec3(0, -0.060f, 0.012f), vec3(0.036f, 0.100f, 0.052f)),
                                      ellipsoid(p, vec3(0, -0.062f, -0.075f), vec3(0.042f, 0.046f, 0.108f)), 0.03f);
            upper = maxf(maxf(upper, roof), -0.079f - p.y);
            float edge = maxf(outline - 0.003f, maxf(p.y + 0.052f - 0.006f * smoothstep(0.02f, 0.06f, p.z), -ANKLE - p.y));
            return smoothUnion(upper, edge, 0.004f);
        };
        float s = pick(0.0110f, 0.021f, 0.034f);
        Material lace = Material(rgb(236, 236, 232), 0.36f, 0.85f, 0.05f, 8.0f);
        pairOfParts(Axis(-0.06f).to(0.062f, s), Axis(-0.095f).to(-0.040f, pick(0.009f, 0.018f, 0.030f)).to(0.055f, s), Axis(-0.20f).to(0.085f, s), d,
                    [&](const vec3& p) {
                        if (p.y < -0.056f && footprint(p) > -0.004f) return sole;
                        bool laces = lod == 0 && std::fabs(p.x) < 0.017f && p.z < -0.045f && p.z > -0.105f && p.y > -0.040f && std::sin(p.z * 420.0f) > 0.1f;
                        return laces ? lace : shoe;
                    },
                    [&](const vec3&) { return weights(FOOT_L, 1.0f); }, FOOT_L, vec3(0.0f));
    }

    // ---- head: origin = top of the neck, eyes 0.12 m above it ----
    float eyeOpening(const vec3& q) const {                          // almond shape between the eyelids, q.x >= 0
        const float w = 0.0148f, h = st.female || st.child ? 0.0055f : 0.0045f, R = (w * w + h * h) / (2.0f * h);
        float x = q.x - EYE_X, y = q.y - EYE_Y + 0.0008f - 0.06f * x;
        float upper = std::sqrt(x * x + (y + R - h) * (y + R - h)) - R, lower = std::sqrt(x * x + (y - R + h) * (y - R + h)) - R;
        return maxf(upper, lower);
    }

    static constexpr float EYE_X = 0.0315f, EYE_Y = 0.118f, EYE_Z = -0.0720f, EYE_R = 0.0135f;

    float face(const vec3& p) const {
        vec3 q(std::fabs(p.x), p.y, p.z);
        float d = ellipsoid(p, vec3(0, 0.152f, 0.012f), vec3(0.0745f, 0.082f, 0.094f));                                       // skull
        float jaw = 0.0430f - 0.0045f * fem + 0.008f * fat + 0.004f * kid;
        d = smoothUnion(d, ellipsoid(p, vec3(0, 0.085f, -0.024f), vec3(jaw + 0.006f, 0.076f, 0.064f)), 0.040f);
        if (d > 0.06f) return smoothUnion(d, limb(p, vec3(0, -0.02f, 0.016f), vec3(0, 0.07f, 0.020f), 0.048f, 0.046f), 0.022f);
        d = smoothUnion(d, limb(q, vec3(0.0f, 0.026f, -0.064f), vec3(jaw - 0.004f, 0.054f, -0.006f), 0.0175f - 0.002f * fem, 0.0165f + 0.005f * fat), 0.035f);   // jaw line
        d = smoothUnion(d, sphere(p, vec3(0, 0.0235f, -0.070f), 0.0155f - 0.002f * fem), 0.024f);                               // chin
        d = smoothUnion(d, sphere(q, vec3(0.043f, 0.090f, -0.054f), 0.022f), 0.030f);                                           // cheek bones
        d = smoothUnion(d, limb(q, vec3(0.010f, 0.137f, -0.081f), vec3(0.047f, 0.138f, -0.062f), 0.0110f - 0.003f * fem - 0.003f * kid, 0.010f), 0.020f);   // brows
        d = smoothCut(d, sphere(q, vec3(EYE_X, EYE_Y - 0.001f, -0.100f), 0.0165f), 0.020f);                                     // eye sockets
        // nose
        float bridge = -0.0905f, tip = -0.1075f + 0.004f * kid + 0.002f * fem;
        d = smoothUnion(d, limb(p, vec3(0, 0.124f, bridge + 0.006f), vec3(0, 0.0885f, tip + 0.008f), 0.0062f, 0.0088f), 0.014f);
        d = smoothUnion(d, sphere(p, vec3(0, 0.0845f, tip + 0.0075f), 0.0092f - 0.001f * fem), 0.006f);
        d = smoothUnion(d, sphere(q, vec3(0.0105f, 0.0815f, -0.0900f), 0.0066f), 0.007f);
        d = smoothCut(d, sphere(q, vec3(0.0058f, 0.0735f, -0.0965f), 0.0030f), 0.004f);
        // mouth
        d = smoothUnion(d, ellipsoid(p, vec3(0, 0.054f, -0.066f), vec3(0.031f, 0.024f, 0.0175f)), 0.026f);
        float smile = 5.0f * p.x * p.x;                              // corners a little higher
        vec3 m(p.x, p.y - smile, p.z + 11.0f * p.x * p.x * -1.0f);
        d = smoothUnion(d, limb(vec3(q.x, m.y, m.z), vec3(0.004f, 0.0582f, -0.0838f), vec3(0.021f, 0.0558f, -0.0812f), 0.0036f, 0.0012f), 0.007f);
        d = smoothUnion(d, limb(vec3(q.x, m.y, m.z), vec3(0.0f, 0.0503f, -0.0824f), vec3(0.019f, 0.0535f, -0.0802f), 0.0044f, 0.0013f), 0.007f);
        // ears
        float ear = ellipsoid(q, vec3(0.0770f, 0.108f, 0.012f), vec3(0.0085f, 0.031f, 0.0185f));
        ear = smoothCut(ear, ellipsoid(q, vec3(0.0850f, 0.111f, 0.009f), vec3(0.0070f, 0.021f, 0.0105f)), 0.006f);
        d = smoothUnion(d, ear, 0.008f);
        // neck and the underside of the jaw
        return smoothUnion(d, limb(p, vec3(0, -0.02f, 0.016f), vec3(0, 0.07f, 0.020f), 0.048f - 0.006f * fem - 0.006f * kid + 0.006f * fat, 0.046f), 0.022f);
    }

    Material facePaint(const vec3& p) const {
        Material m = skin;
        vec3 q(std::fabs(p.x), p.y, p.z);
        bool front = p.z < -0.045f;
        const vec3 rose = st.skin * vec3(1.00f, 0.80f, 0.78f);
        if (front) {
            // cheeks and nose are a little redder
            m.color = mix(m.color, rose, 0.35f * side01(0.028f, 0.006f, length(q - vec3(0.044f, 0.080f, -0.070f))) + 0.22f * side01(0.018f, 0.004f, length(p - vec3(0, 0.084f, -0.105f))));
            // lips
            float y = p.y - 5.0f * p.x * p.x, mouth = std::sqrt((p.x * p.x) / (0.0235f * 0.0235f) + (y - 0.0545f) * (y - 0.0545f) / (0.0082f * 0.0082f));
            float lip = side01(1.12f, 0.88f, mouth);
            vec3 lipColor = st.female ? st.skin * vec3(0.90f, 0.71f, 0.72f) : st.skin * vec3(0.90f, 0.79f, 0.79f);
            m.color = mix(m.color, lipColor, lip);
            m.ks += 0.05f * lip;
            m.color = mix(m.color, st.skin * vec3(0.35f, 0.16f, 0.15f), 0.85f * side01(0.0022f, 0.0008f, std::fabs(y - 0.0547f)) * side01(0.0245f, 0.0215f, q.x));
            // nostrils
            m.color = mix(m.color, st.skin * 0.30f, side01(0.0050f, 0.0025f, length(q - vec3(0.0058f, 0.0745f, -0.0965f))));
            // eyebrows: an arc above the eye that gets thinner towards the temple
            float t = saturate((q.x - 0.0145f) / 0.0365f);
            float arc = 0.1370f + 0.0075f * std::sin(t * 2.4f) - 0.0035f * t;
            float half = (st.female ? 0.0024f : 0.0036f) * (1.0f - 0.55f * t);
            float brow = side01(half + 0.0014f, half - 0.0008f, std::fabs(p.y - arc)) * side01(0.0135f, 0.0165f, q.x) * side01(0.0535f, 0.0495f, q.x);
            m.color = mix(m.color, st.hairColor * 0.75f, 0.85f * brow);
            // eyelashes / rim of the lids
            float lid = eyeOpening(q);
            m.color = mix(m.color, rgb(38, 26, 22), side01(0.0021f, 0.0007f, lid) * (p.y > EYE_Y ? (st.female ? 1.0f : 0.75f) : 0.35f));
            if (lod > 0 && lid < 0.0f) {                             // from afar the eyes are only painted
                float iris = length(vec3(q.x - EYE_X, p.y - EYE_Y, 0.0f));
                m.color = iris < 0.0068f ? rgb(48, 34, 26) : rgb(225, 220, 214);
            }
        }
        if (st.beard && p.z < 0.004f) {
            float low = side01(0.074f, 0.060f, p.y + 0.35f * maxf(0.0f, 0.045f - q.x) - 0.30f * maxf(0.0f, q.x - 0.045f)) * side01(-0.012f, 0.004f, p.y);
            float y = p.y - 5.0f * p.x * p.x, mouth = std::sqrt((p.x * p.x) / (0.027f * 0.027f) + (y - 0.0545f) * (y - 0.0545f) / (0.0115f * 0.0115f));
            float moustache = side01(0.0735f, 0.069f, p.y) * side01(0.031f, 0.026f, q.x);
            float dense = maxf(low, moustache) * side01(0.95f, 1.15f, mouth);
            m.color = mix(m.color, st.hairColor, 0.72f * dense);
        }
        return m;
    }

    float hairShape(const vec3& p) const {
        vec3 q(std::fabs(p.x), p.y, p.z);
        float volume = st.hair == PersonStyle::Short ? 0.005f : (st.hair == PersonStyle::Curly ? 0.017f : (st.hair == PersonStyle::Thin ? 0.0015f : 0.006f));
        if (st.cap) volume = 0.002f;
        if (lod > 0) volume += 0.45f * strandLength();             // the strands are drawn only from close by
        float d = ellipsoid(p, vec3(0, 0.150f, 0.014f), vec3(0.0745f, 0.083f, 0.094f) + vec3(volume));
        // the hair line leaves the face, the ears and the neck free
        float faceHole = ellipsoid(p, vec3(0, 0.085f, -0.105f), vec3(0.066f + 0.004f * fem, 0.093f, 0.078f));
        float lowest = 0.052f + 0.55f * maxf(0.0f, 0.035f - p.z);
        if (st.hair == PersonStyle::Short) {
            float part = 0.0055f * noise3(vec3(p.x * 60.0f + 25.0f * p.z, p.y * 45.0f, p.z * 60.0f));
            d += part * smoothstep(0.13f, 0.20f, p.y);
            d = smoothUnion(d, ellipsoid(p, vec3(0.012f, 0.214f, -0.050f), vec3(0.050f, 0.024f, 0.042f)), 0.03f);              // tuft above the forehead
            d = maxf(d, lowest - p.y);
        } else if (st.hair == PersonStyle::Curly) {
            d += 0.010f * noise3(p * 95.0f) + 0.006f * noise3(p * 170.0f + vec3(2.0f));
            d = maxf(d, lowest - 0.005f - p.y);
        } else if (st.hair == PersonStyle::Thin) {
            d = maxf(d, lowest - p.y);
            faceHole = minf(faceHole, ellipsoid(p, vec3(0, 0.225f, -0.050f), vec3(0.052f, 0.060f, 0.080f)));                    // receding
        } else {
            float strands = 0.0016f * std::sin(std::atan2(p.z, p.x) * 46.0f + 6.0f * p.y);
            d += strands;
            d = maxf(d, lowest - 0.012f - p.y);
            if (st.hair == PersonStyle::Long) {
                // falls behind the ears down to the shoulder blades
                float wave = 0.006f * std::sin(p.y * 42.0f + 3.0f * p.x);
                float fall = roundBox(vec3(p.x, p.y, p.z + wave), vec3(0, 0.020f, 0.068f - 0.10f * minf(0.0f, p.y - 0.02f) * 0.6f),
                                      vec3(0.080f + 0.10f * maxf(0.0f, -p.y) * 0.4f, 0.165f, 0.030f), 0.028f);
                fall += 0.0025f * std::sin(p.x * 210.0f + 5.0f * std::sin(p.y * 20.0f));
                fall = smoothUnion(fall, limb(q, vec3(0.070f, 0.150f, 0.012f), vec3(0.079f, -0.040f, 0.040f), 0.018f, 0.014f), 0.02f);
                d = smoothUnion(d, fall, 0.030f);
            } else if (st.hair == PersonStyle::Ponytail) {
                float tail = limb(p, vec3(0, 0.165f, 0.118f), vec3(0, 0.085f, 0.158f), 0.018f, 0.027f);
                tail = smoothUnion(tail, limb(p, vec3(0, 0.085f, 0.158f), vec3(0, -0.075f, 0.130f), 0.027f, 0.007f), 0.02f);
                tail += 0.0025f * std::sin(p.x * 240.0f + 9.0f * p.y);
                d = smoothUnion(d, tail, 0.010f);
            } else {
                d = smoothUnion(d, sphere(p, vec3(0, 0.205f, 0.098f), 0.035f) + 0.0022f * std::sin(p.y * 230.0f + 160.0f * p.x), 0.008f);   // bun
            }
        }
        d = smoothCut(d, faceHole, 0.010f);
        return smoothCut(d, ellipsoid(q, vec3(0.086f, 0.103f, 0.004f), vec3(0.016f, 0.036f, 0.022f)), 0.008f);
    }

    float strandLength() const {
        if (st.cap) return 0.005f;
        switch (st.hair) {
            case PersonStyle::Short: return 0.013f;
            case PersonStyle::Curly: return 0.018f;
            case PersonStyle::Thin:  return 0.006f;
            default:                 return 0.007f;
        }
    }

    // Hair is drawn as a stack of thin shells above the scalp. The fragment shader keeps only
    // those points of a shell that belong to a strand (hairGap() in surface.glsl), so the hair
    // gets depth, a soft outline and a soft hair line. All shells share the pattern
    // coordinates of the scalp: x, z = across the strands, y = distance from the crown.
    void strands(size_t firstVertex, size_t firstIndex) {
        const vec3 middle(0.0f, 0.150f, 0.014f);
        const bool curly = st.hair == PersonStyle::Curly;
        const size_t endVertex = o.mesh.vertices.size(), endIndex = o.mesh.indices.size();
        std::vector<vec3> flow(endVertex - firstVertex);
        for (size_t i = firstVertex; i < endVertex; ++i) {
            Vertex& v = o.mesh.vertices[i];
            vec3 c = v.position - middle;
            float r = maxf(0.004f, std::sqrt(c.x * c.x + c.z * c.z));
            float along = c.y > 0.0f ? 0.09f * std::atan2(r, c.y) : 0.1414f - c.y;
            vec3 q(0.09f * c.x / r, along, 0.09f * c.z / r);
            if (curly) q = v.position * vec3(1.0f, 14.0f, 1.0f);     // curls have no direction
            v.surface.x = q.x; v.surface.y = q.y; v.surface.z = q.z;
            // the strands lie down in this direction: away from the crown, later straight down
            vec3 away = normalize(mix(vec3(c.x, 0.0f, c.z) / r + vec3(0, -0.25f, 0), vec3(0, -1, 0), smoothstep(0.06f, -0.03f, c.y)));
            away = away - v.normal * dot(away, v.normal);
            flow[i - firstVertex] = away * (curly ? 0.0f : 1.0f);
        }
        if (lod > 0) return;
        const int SHELLS = curly ? 11 : (st.hair == PersonStyle::Short ? 9 : 6);
        const float reach = strandLength();
        for (int s = 1; s <= SHELLS; ++s) {
            float h = (float)s / SHELLS;
            unsigned int shift = (unsigned int)(o.mesh.vertices.size() - firstVertex);
            for (size_t i = firstVertex; i < endVertex; ++i) {
                Vertex v = o.mesh.vertices[i];
                v.position += (v.normal * (h * (1.0f - 0.35f * h)) + flow[i - firstVertex] * (0.9f * h * h)) * reach;
                v.color.w = h;
                o.mesh.vertices.push_back(v);
                BoneWeights w = o.weights[i];
                o.weights.push_back(w);
            }
            for (size_t i = firstIndex; i < endIndex; ++i) {
                strandTriangles.push_back(o.mesh.indices[i] + shift);
            }
        }
    }

    void headPart() {
        // children have a larger head in relation to the body
        const mat4 place = translate(0.0f, NECK_Y, 0.0f) * scale(1.0f + 0.27f * kid);
        const size_t firstVertex = o.mesh.vertices.size();
        auto headWeights = [&](const vec3& p) {
            float chest = p.z > 0.0f ? smoothstep(0.02f, -0.12f, p.y) : 0.0f;       // long hair rests on the back
            return weights(HEAD, 1.0f - chest, CHEST, chest);
        };
        auto d = [&](const vec3& p) {
            float f = face(p);
            vec3 q(std::fabs(p.x), p.y, p.z);
            if (lod == 0 && p.z < -0.05f) {
                // eyelids lie on the eyeball and leave the almond-shaped opening free
                f = smoothUnion(f, sphere(q, vec3(EYE_X, EYE_Y, EYE_Z), EYE_R + 0.0016f), 0.006f);
                f = maxf(f, -maxf(eyeOpening(q), p.z + 0.066f));
            }
            return maxf(f, 0.004f - p.y - 0.5f * maxf(0.0f, -p.z));
        };
        if (lod == 0) {
            Axis X(-0.095f), Y(-0.015f), Z(-0.125f);
            X.to(-0.050f, 0.0080f).to(-0.014f, 0.0023f).to(0.014f, 0.0028f).to(0.050f, 0.0023f).to(0.095f, 0.0080f);
            Y.to(0.040f, 0.0085f).to(0.066f, 0.0023f).to(0.105f, 0.0048f).to(0.130f, 0.0018f).to(0.148f, 0.0026f).to(0.245f, 0.0120f);
            Z.to(-0.074f, 0.0026f).to(-0.050f, 0.0045f).to(0.0f, 0.0095f).to(0.115f, 0.0140f);
            part(X, Y, Z, d, [&](const vec3& p) { return facePaint(p); }, headWeights);
        } else {
            float s = pick(0, 0.0140f, 0.028f), fine = pick(0, 0.0088f, 0.024f);
            part(Axis(-0.10f).to(0.10f, fine), Axis(-0.015f).to(0.15f, fine).to(0.25f, s), Axis(-0.13f).to(-0.05f, s).to(0.12f, s * 1.3f), d,
                 [&](const vec3& p) { return facePaint(p); }, headWeights);
        }
        float s = pick(0.0088f, 0.0160f, 0.028f);
        bool longHair = st.hair == PersonStyle::Long || st.hair == PersonStyle::Ponytail;
        auto h = [&](const vec3& p) { return st.cap ? maxf(hairShape(p), p.y - 0.175f) : hairShape(p); };
        const size_t hairVertex = o.mesh.vertices.size(), hairIndex = o.mesh.indices.size();
        part(Axis(-0.13f).to(0.13f, s), Axis(longHair ? -0.17f : 0.02f).to(0.28f, s * (longHair ? 1.3f : 1.0f)), Axis(-0.14f).to(0.20f, s), h,
             [&](const vec3&) { return hair; }, headWeights);
        strands(hairVertex, hairIndex);
        if (st.cap) capPart(headWeights, s);
        if (lod == 0) eyes();
        if (st.glasses && lod < 2) glasses();

        for (size_t i = firstVertex; i < o.mesh.vertices.size(); ++i) o.mesh.vertices[i].position = transformPoint(place, o.mesh.vertices[i].position);
    }

    template <class Weigh>
    void capPart(const Weigh& weigh, float s) {
        Material fabric = cloth(mix(st.shirt, st.bottomColor, 0.65f));
        auto d = [&](const vec3& p) {
            float dome = ellipsoid(p, vec3(0, 0.158f, 0.010f), vec3(0.0850f, 0.088f, 0.1060f));
            dome = maxf(dome, 0.158f - 0.10f * p.z - p.y);
            float seam = 0.0010f * std::sin(6.0f * std::atan2(p.z - 0.01f, p.x));
            return smoothUnion(dome + seam, sphere(p, vec3(0, 0.2465f, 0.010f), 0.0055f), 0.003f);     // button on top
        };
        const size_t first = o.mesh.vertices.size();
        part(Axis(-0.10f).to(0.10f, s), Axis(0.11f).to(0.265f, s * 0.8f), Axis(-0.18f).to(0.13f, s), d,
             [&](const vec3&) { return fabric; }, weigh);
        straightenHem(first, 0.75f * s, [&](const vec3& p) { return vec3(0.0f, 0.158f - 0.10f * p.z - p.y, 0.0f); });
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {      // rounded at the rim as well
            Vertex& v = o.mesh.vertices[i];
            if (std::fabs(0.158f - 0.10f * v.position.z - v.position.y) < 0.001f && v.position.x * v.position.x + sqr(v.position.z - 0.01f) > 0.005f)
                v.normal = normalize(vec3(v.position.x, 0.0f, v.position.z - 0.010f));
        }
        // peak: a curved plate in front of the forehead, upper and lower side
        Material below = fabric;
        below.color = fabric.color * 0.75f;
        for (int k = 0; k < 2; ++k)
            sheet((int)pick(22, 12, 6), (int)pick(6, 3, 2), [&](float u, float v) {
                float a = radians(72.0f) * (2.0f * (k ? 1.0f - u : u) - 1.0f), out = 0.074f * std::pow(maxf(0.0f, std::cos(1.25f * a)), 0.7f) * v;
                vec3 p(0.0835f * std::sin(a), 0.0f, 0.010f - 0.1045f * std::cos(a));
                p += vec3(0.20f * std::sin(a), 0.0f, -1.0f) * out;
                p.y = 0.1720f - 0.26f * out - 2.6f * p.x * p.x - (k ? 0.0030f * (1.0f - v) + 0.0004f : 0.0f);
                return p;
            }, k ? below : fabric, weigh);
    }

    void eyes() {
        static const vec3 IRIS[4] = {rgb(74, 48, 30), rgb(52, 34, 24), rgb(84, 116, 142), rgb(92, 104, 66)};
        const vec3 iris = IRIS[st.skin.x > 0.85f ? (int)(st.hairColor.x * 97.0f) % 4 : (int)(st.hairColor.y * 97.0f) % 2];
        // rings around the line of sight; colours change at double rings, so the borders are sharp
        const float ring[] = {0.0f, 0.17f, 0.17f, 0.39f, 0.39f, 0.45f, 0.45f, 0.95f, 1.6f};
        const vec3 color[] = {vec3(0.02f), vec3(0.02f), iris * 1.25f, iris, iris * 0.45f, iris * 0.45f, rgb(216, 209, 203), rgb(206, 192, 185), rgb(190, 158, 150)};
        for (int side = -1; side <= 1; side += 2) {
            MeshBuilder b;
            const int N = 18;
            for (int i = 0; i < 9; ++i)
                for (int k = 0; k <= N; ++k) {
                    float a = TWO_PI * k / N;
                    vec3 n(std::sin(ring[i]) * std::cos(a), std::sin(ring[i]) * std::sin(a), -std::cos(ring[i]));
                    b.addVertex(vec3(side * EYE_X, EYE_Y, EYE_Z) + n * EYE_R, n, Material(color[i] * (1.0f - 0.40f * smoothstep(0.1f, 1.0f, std::sin(a) * ring[i] * 2.2f)), 0.38f, 0.72f, 0.8f, 160.0f));      // the lid throws a shadow
                }
            for (int i = 0; i + 1 < 9; ++i)
                for (int k = 0; k < N; ++k) {
                    unsigned int v0 = i * (N + 1) + k, v1 = v0 + N + 1;
                    b.addTriangle(v0, v0 + 1, v1 + 1);
                    b.addTriangle(v0, v1 + 1, v1);
                }
            attach(b, mat4(), HEAD);
        }
    }

    void glasses() {
        MeshBuilder b;
        Material frame = Materials::plastic(rgb(38, 34, 36));
        for (int side = -1; side <= 1; side += 2) {
            b.addTorus(translate(side * 0.0325f, 0.1155f, -0.0985f) * rotateY(side * -0.12f) * rotateX(PI * 0.5f) * scale(1.0f, 1.0f, 0.82f), frame, 0.0215f, 0.0017f, 20, 5);
            b.addTube(vec3(side * 0.053f, 0.121f, -0.0955f), vec3(side * 0.0800f, 0.121f, -0.062f), 0.0016f, frame, 5, false);
            b.addTube(vec3(side * 0.0800f, 0.121f, -0.062f), vec3(side * 0.0815f, 0.119f, 0.018f), 0.0016f, frame, 5, false);
        }
        b.addTube(vec3(-0.0115f, 0.119f, -0.1005f), vec3(0.0115f, 0.119f, -0.1005f), 0.0016f, frame, 5, false);
        attach(b, mat4(), HEAD);
    }
};
constexpr float Sculptor::COLLAR;
constexpr float Sculptor::EYE_X;
constexpr float Sculptor::EYE_Y;
constexpr float Sculptor::EYE_Z;
constexpr float Sculptor::EYE_R;

} // namespace

void buildPersonShape(PersonShape& out, const PersonStyle& style, int detail) {
    Sculptor(out, style, detail).buildAll();
}
