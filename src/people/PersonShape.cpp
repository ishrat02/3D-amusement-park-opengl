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
    Sculptor(PersonShape& out, const PersonStyle& style, int detail, bool sits) : o(out), st(style), lod(detail), seated(sits) {
        fem = style.female ? 1.0f : 0.0f;
        fat = style.build;
        kid = style.child ? 1.0f : 0.0f;
        thick = (1.0f - 0.15f * fem) * (0.86f + 0.20f * fat);      // thickness of the limbs
        skin = Material(style.skin, 0.47f, 0.68f, 0.06f, 10.0f, 0.0f, SurfaceType::Skin);
        // emissive channel of hair: 0 = scalp, up to 1 = tips; negative = closed surface seen from afar
        hair = Material(style.hairColor, 0.42f, 0.80f, 0.02f, 10.0f, lod == 0 ? 0.0f : -0.55f, SurfaceType::Hair);
        shirt = cloth(style.shirt, (float)style.shirtCloth);
        bottom = cloth(style.bottomColor, (float)style.bottomCloth);
        shoe = Material(style.shoes, 0.36f, 0.85f, 0.18f, 14.0f);
        sole = Material(rgb(214, 210, 202), 0.36f, 0.85f, 0.10f, 10.0f);
        restMatrices(st.child ? CHILD_HEAD_SIZE : HEAD_SIZE, rest);
    }

    void buildAll() {
        shirtPart();
        if (st.bottom == PersonStyle::Skirt) {
            skirtFirst = o.mesh.vertices.size();
            if (seated) seatedSkirtPart(); else skirtPart();
            skirtEnd = o.mesh.vertices.size();
        }
        else trousersPart();
        if (lod < 3) neckPart();
        armSkinPart();
        headPart();
        if (st.warm) scarfPart();
        if (st.backpack && !seated) backpackPart();          // it would stick in the backrest
        if (st.bottom != PersonStyle::Trousers) legSkinPart();
        shoePart();
        sortShinsLast();
    }

private:
    PersonShape& o;
    const PersonStyle& st;
    int lod;
    bool seated;                                                     // the skirt is modelled for a sitting person
    size_t skirtFirst = 0, skirtEnd = 0;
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
    // outline = distance function of the part without the cut: vertices next to the outline are
    // put exactly on it, so the rim is one smooth curve.
    template <class ToEdge, class Outline>
    void straightenHem(size_t first, float reach, const ToEdge& toEdge, const Outline& outline) {
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {
            Vertex& v = o.mesh.vertices[i];
            vec3 way = toEdge(v.position);
            float dist = length(way);
            if (dist > reach || dist < 1e-6f) continue;
            v.position += way;
            vec3 axis = way / dist, flat = v.normal - axis * dot(axis, v.normal);
            if (length(flat) > 0.15f) v.normal = normalize(flat);
            for (int step = 0; step < 4; ++step) {
                float d = outline(v.position);
                if (std::fabs(d) > 0.80f * reach) break;
                const float h = 0.002f;
                vec3 g(outline(v.position + vec3(h, 0, 0)) - outline(v.position - vec3(h, 0, 0)), outline(v.position + vec3(0, h, 0)) - outline(v.position - vec3(0, h, 0)),
                       outline(v.position + vec3(0, 0, h)) - outline(v.position - vec3(0, 0, h)));
                g = g * (0.5f / h);
                g = g - axis * dot(axis, g);
                if (dot(g, g) < 0.05f) break;
                v.position -= g * (d / dot(g, g));
                v.normal = normalize(g);
            }
        }
    }
    // Replaces the flat end of a sleeve or trouser leg by a shallow dark opening with a clean rim.
    template <class ToEdge, class Outline>
    void openHem(size_t firstIndex, const ToEdge& toEdge, const Outline& outline, const vec3& center, const vec3& axis, const Material& mat, const BoneWeights& w) {
        std::vector<unsigned int> keep(o.mesh.indices.begin(), o.mesh.indices.begin() + firstIndex);
        for (size_t i = firstIndex; i < o.mesh.indices.size(); i += 3) {
            int flat = 0;
            for (int k = 0; k < 3; ++k) {
                const vec3& p = o.mesh.vertices[o.mesh.indices[i + k]].position;
                if (length(p - center) < 0.16f && length(toEdge(p)) < 1e-4f) ++flat;
            }
            if (flat < 3) for (int k = 0; k < 3; ++k) keep.push_back(o.mesh.indices[i + k]);
        }
        o.mesh.indices.swap(keep);
        Material dark = mat;
        dark.color = mat.color * 0.85f;
        const int N = (int)pick(28, 16, 8);
        const vec3 u = normalize(cross(axis, vec3(0, 0, 1))), v = cross(axis, u);
        const unsigned int base = (unsigned int)o.mesh.vertices.size();
        o.mesh.addVertex(center - axis * 0.012f, axis, dark, center);
        o.weights.push_back(w);
        for (int k = 0; k <= N; ++k) {
            const vec3 dir = u * std::cos(TWO_PI * k / N) + v * std::sin(TWO_PI * k / N);
            float inside = 0.0f, outside = 0.005f;
            while (outside < 0.13f && outline(center + dir * outside) < 0.0f) { inside = outside; outside += 0.005f; }
            for (int step = 0; step < 8; ++step) {
                float middle = 0.5f * (inside + outside);
                (outline(center + dir * middle) < 0.0f ? inside : outside) = middle;
            }
            vec3 p = center + dir * inside;
            o.mesh.addVertex(p, dir + axis * 0.4f, dark, p);        // lit like the cloth beside it
            o.weights.push_back(w);
            if (k > 0) o.mesh.addTriangle(base, base + k, base + k + 1);
        }
    }
    static vec3 toSleeve(const vec3& p, float sleeve) {              // along the arm
        vec3 a = armSpace(p);
        float s = p.x < 0.0f ? -1.0f : 1.0f;
        if (a.x < -0.080f || std::sqrt(a.x * a.x + a.z * a.z) > 0.12f) return vec3(9.0f);      // belongs to the chest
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
            bool hanging = seated;                                   // part of the skirt in front of the lower legs
            for (int k = 0; k < 3; ++k) {
                size_t v = o.mesh.indices[i + k];
                hanging = hanging && v >= skirtFirst && v < skirtEnd && o.mesh.vertices[v].position.y < -0.075f;
            }
            std::vector<unsigned int>& list = low > 2.0f || hanging ? lower : upper;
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
        float shoulder = SHOULDER_X - 0.016f * fem - 0.024f * kid;
        d = smoothUnion(d, limb(q, vec3(0.0f, 0.455f, 0.012f), vec3(shoulder - 0.034f, 0.440f, 0.004f), 0.064f, 0.040f), 0.05f);
        d = smoothUnion(d, limb(q, vec3(0.0f, 0.545f, 0.022f), vec3(shoulder - 0.02f, 0.458f, 0.010f), 0.030f, 0.030f), 0.045f);
        if (st.female && !st.child) d = smoothUnion(d, sphere(q, vec3(0.060f, 0.330f, -0.062f), 0.043f), 0.055f);
        else if (!st.child) d = smoothUnion(d, ellipsoid(q, vec3(0.050f, 0.390f, -0.046f), vec3(0.085f, 0.075f, 0.030f)), 0.07f);
        return d;
    }

    float armBody(const vec3& a) const {                            // a in arm space
        float d = sphere(a, vec3(-0.014f - 0.010f * fem, -0.018f, 0.0f), 0.040f * thick);                                    // deltoid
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
        float outer = 0.040f * lower * smoothstep(-0.045f, -0.005f, a.x);      // the side away from the body belongs to the sleeve anyway
        float arm = smoothstep(-0.045f, 0.075f, along) * (1.0f - smoothstep(0.052f + 0.030f * lower + outer, 0.088f + 0.030f * lower + outer, radial));
        int side = p.x < 0.0f ? 0 : 1;
        if (arm > 0.001f) {
            float fore = smoothstep(-0.045f, 0.045f, along - UPPER_ARM) * arm;
            return weights(CHEST, 1.0f - arm, UPPER_ARM_L + side, arm - fore, FOREARM_L + side, fore);
        }
        float chest = smoothstep(0.02f, 0.22f, p.y);
        float head = smoothstep(0.555f, 0.640f, p.y);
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
    float sleeveShape(const vec3& a) const {                         // in arm space, not cut off
        return armBody(a) - 0.014f - 0.004f * kid - 0.019f * smoothstep(0.02f, 0.20f, -a.y) * (st.sleeve < 0.3f ? 1.0f : 0.35f);
    }

    float shirtTrunk(const vec3& p) const {                         // without the sleeves
        const float loose = 0.014f + 0.004f * kid;
        float body = torso(p) - loose;
        // below the chest the cloth hangs down and does not follow the waist
        float drop = st.bottom == PersonStyle::Skirt ? 0.0f : saturate((0.25f - p.y) / 0.30f);   // tucked into a skirt
        float w = 0.146f + 0.030f * fat - 0.012f * fem + (0.034f + 0.010f * fem) * drop, depth = 0.102f + 0.030f * fat + 0.024f * drop;
        float tube = (std::sqrt((p.x * p.x) / (w * w) + (p.z * p.z) / (depth * depth)) - 1.0f) * depth;
        float rise = maxf(0.0f, p.y - 0.09f);                       // fades out upwards without a visible edge
        body = smoothUnion(body, tube + 0.60f * rise * rise / (rise + 0.10f), 0.06f);
        if (st.bottom == PersonStyle::Skirt) body += 0.020f * smoothstep(0.105f, 0.070f, p.y);      // stays inside the waistband
        if (onLap()) {                                              // the front lies on the thighs
            vec3 q(std::fabs(p.x), p.y, p.z);
            const float R = 0.083f * thick + 0.006f * fem + 0.024f;
            body = smoothUnion(body, limb(q, vec3(0.080f, 0.006f, 0.0f), vec3(0.090f, -0.012f, -0.30f), R, R - 0.004f), 0.050f);
            body = smoothUnion(body, limb(p, vec3(0, 0.0f, 0.0f), vec3(0, -0.012f, -0.30f), 0.078f, 0.066f), 0.060f);   // cloth between them
        }
        return body;
    }

    float shirtBody(const vec3& p) const {
        vec3 a = armSpace(p);
        float arm = smoothBoth(sleeveShape(a), -a.y - st.sleeve, 0.010f);
        return smoothUnion(shirtTrunk(p), arm, 0.035f);
    }

    // The shirt of a sitting person is modelled for bent hips: its hem touches the seat at the
    // back, rises along the sides and crosses the thighs in front of the belly.
    bool onLap() const { return seated && st.bottom != PersonStyle::Skirt; }
    vec3 toLapHem(const vec3& p) const {
        const float rise = maxf(0.0f, 0.070f - 0.035f * fat - p.z), slope = 0.74f;
        const float height = -0.055f + slope * rise * rise / (rise + 0.05f) + 0.005f * std::sin(23.0f * p.x + 1.0f);
        const vec3 up(0.0f, 1.0f, slope * rise * (rise + 0.10f) / ((rise + 0.05f) * (rise + 0.05f)));
        return up * ((height - p.y) / dot(up, up));
    }
    // How far a point of that hem turns with the thighs
    static float lapWeight(const vec3& p) { return smoothstep(-0.02f, -0.15f, p.z) * (1.0f - smoothstep(0.09f, 0.19f, p.y)); }
    BoneWeights lapWeights(const vec3& p) const {
        BoneWeights w = bodyWeights(p);
        if (w.bone[1] >= UPPER_ARM_L && w.bone[1] <= FOREARM_R) return w;      // sleeve
        if (p.y > 0.30f) return w;
        const float leg = lapWeight(p), chest = (1.0f - leg) * smoothstep(0.02f, 0.22f, p.y);
        return weights(PELVIS, 1.0f - chest - leg, CHEST, chest, SKIRT, leg);
    }
    // Turns the lap part back into the standing rest pose, so that the bones of a sitting person
    // bring it exactly to the modelled place (inverse of the blended dual quaternions).
    void unbendLap(size_t first) {
        const float half = 0.5f * SITTING_HIP;
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {
            const BoneWeights& w = o.weights[i];
            const float leg = w.bone[2] == (float)SKIRT ? w.weight[2] : 0.0f;
            if (leg <= 0.0f) continue;
            const mat4 back = rotateX(-2.0f * std::atan2(leg * std::sin(half), 1.0f - leg + leg * std::cos(half)));
            Vertex& v = o.mesh.vertices[i];
            v.position = transformPoint(back, v.position);
            v.normal = transformVector(back, v.normal);
        }
    }

    void shirtPart() {
        const bool lap = onLap();
        const float sleeve = st.sleeve, hem = st.bottom == PersonStyle::Skirt ? 0.03f : -0.055f;
        auto d = [&](const vec3& p) {
            float all = shirtBody(p);
            if (all > 0.05f) return all;
            vec3 a = armSpace(p);
            // folds: at the armpits, across the belly and above the hem
            float folds = noise3(vec3(p.x * 17.0f + 2.0f, p.y * 24.0f + p.x * 11.0f, p.z * 19.0f)) * (0.4f + 0.7f * side01(0.30f, 0.02f, p.y))
                        + 0.9f * noise3(vec3(p.x * 38.0f + 3.0f, p.y * 11.0f, p.z * 38.0f)) * side01(0.20f, -0.05f, p.y);
            if (sleeve > 0.3f) folds += 0.8f * std::sin(a.y * 95.0f + 9.0f * a.x + 2.0f * std::sin(40.0f * a.z)) * side01(0.12f, 0.03f, std::fabs(-a.y - UPPER_ARM));
            all += 0.0034f * folds;
            if (lap) {
                const vec3 way = toLapHem(p);
                all = smoothBoth(all, way.y > 0.0f ? length(way) : -length(way), 0.012f);
            } else all = smoothBoth(all, hem - p.y + 0.006f * std::sin(9.0f * p.x + 1.0f), 0.012f);
            // neckline, see collar()
            return p.y > 0.42f ? smoothBoth(all, COLLAR - 0.010f - neckDistance(p), 0.006f) : all;
        };
        float xz = pick(0.0165f, 0.030f, 0.048f), y = pick(0.020f, 0.040f, 0.075f);
        float reach = SHOULDER_X + (sleeve + 0.10f) * std::sin(REST_ARM) + 0.05f, low = minf(-0.09f, SHOULDER_Y - (sleeve + 0.06f) * std::cos(REST_ARM) - 0.06f);
        size_t first = o.mesh.vertices.size(), firstIndex = o.mesh.indices.size();
        part(Axis(-reach).to(reach, xz), Axis(low).to(0.40f, y).to(0.62f, pick(0.011f, 0.028f, 0.06f)), Axis(lap ? -0.32f : -0.24f).to(0.21f, xz), d,
             [&](const vec3&) { return shirt; }, [&](const vec3& p) { return lap ? lapWeights(p) : bodyWeights(p); });
        straightenHem(first, 1.10f * maxf(xz, y), [&](const vec3& p) { return toSleeve(p, sleeve); }, [&](const vec3& p) { return sleeveShape(armSpace(p)); });
        straightenHem(first, 0.75f * y, [&](const vec3& p) {
            if (lap) return std::fabs(p.x) < 0.24f && p.y < 0.20f ? toLapHem(p) : vec3(9.0f);
            return std::fabs(p.x) < 0.24f ? vec3(0.0f, hem + 0.006f * std::sin(9.0f * p.x + 1.0f) - p.y, 0.0f) : vec3(9.0f);
        }, [&](const vec3& p) { return shirtBody(p); });
        for (int side = 0; side < 2 && lod < 3; ++side) {
            const float s = side == 0 ? -1.0f : 1.0f;
            const vec3 along(s * std::sin(REST_ARM), -std::cos(REST_ARM), 0.0f);
            openHem(firstIndex, [&](const vec3& p) { return toSleeve(p, sleeve); }, [&](const vec3& p) { return sleeveShape(armSpace(p)); },
                    vec3(s * SHOULDER_X, SHOULDER_Y, 0.0f) + along * sleeve, along, shirt, sleeve > 0.3f ? weights(FOREARM_L + side, 1.0f) : weights(UPPER_ARM_L + side, 1.0f));
        }
        for (size_t i = first; lod < 2 && i < o.mesh.vertices.size(); ++i) {      // smooth neckline under the collar
            vec3& p = o.mesh.vertices[i].position;
            float r = neckDistance(p);
            if (p.y < 0.42f || r > COLLAR + 0.005f || r < 0.02f) continue;
            p.x *= (COLLAR - 0.004f) / r;
            p.z = 0.010f + (p.z - 0.010f) * (COLLAR - 0.004f) / r;
            p.y = clothHeight(p.x, p.z) - 0.005f;                    // hidden by the collar
        }
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {     // stripes run around the sleeves
            vec3 p = o.mesh.vertices[i].position;
            const BoneWeights& w = o.weights[i];
            float arm = w.weight[1] * (w.bone[1] >= UPPER_ARM_L && w.bone[1] <= FOREARM_R ? 1.0f : 0.0f) + w.weight[2] * (w.bone[2] >= FOREARM_L && w.bone[2] <= FOREARM_R ? 1.0f : 0.0f);
            const float ahead = lap ? maxf(0.0f, -0.12f - p.z) * smoothstep(0.26f, 0.12f, p.y) : 0.0f;       // and go on across the lap
            o.mesh.vertices[i].surface.y = lerpf(p.y - 0.9f * ahead, SHOULDER_Y + armSpace(p).y, arm);
        }
        if (lap) unbendLap(first);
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
        const int N = (int)pick(36, 24, 12), M = 8;
        const float wide = pick(0.0110f, 0.0135f, 0.0135f), high = pick(0.0034f, 0.0050f, 0.0050f);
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
                vec3 n = along * (std::cos(b) / wide) + up * (std::sin(b) / high);
                vec3 p = center + along * (wide * std::cos(b)) + up * (high * std::sin(b));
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
        const float length = shorts ? (seated ? 0.365f : 0.41f) : THIGH + SHIN + 0.030f;
        auto legShape = [&](const vec3& l) {                         // the lower legs are cut straighter than the leg itself
            return smoothUnion(legBody(l) - 0.009f, limb(l, vec3(0, -0.10f, 0), vec3(0, -THIGH - SHIN - 0.02f, 0.006f), 0.074f * thick, shorts ? 0.085f : 0.056f), 0.02f);
        };
        auto d = [&](const vec3& p) {
            vec3 l = legSpace(p);
            float hips = p.y > -0.20f ? maxf(smoothUnion(torso(p) - 0.005f, ellipsoid(p, vec3(0, -0.035f, -0.004f), vec3(0.095f, 0.085f, 0.098f)), 0.03f), p.y - 0.085f) : 1.0f;
            float leg = legShape(l);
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
        size_t first = o.mesh.vertices.size(), firstIndex = o.mesh.indices.size();
        part(Axis(-reach).to(reach, xz), Axis(-length - 0.03f).to(0.11f, y), Axis(-0.19f).to(0.19f, xz), d,
             [&](const vec3&) { return bottom; }, [&](const vec3& p) { return legWeights(p); });
        straightenHem(first, 0.75f * y, [&](const vec3& p) { return toTrouserHem(p, length); }, [&](const vec3& p) { return legShape(legSpace(p)); });
        for (int side = 0; side < 2 && lod < 3; ++side) {
            const float s = side == 0 ? -1.0f : 1.0f;
            const vec3 along(s * std::sin(REST_LEG), -std::cos(REST_LEG), 0.0f), end = vec3(s * HIP_X, 0.0f, 0.0f) + along * length;
            openHem(firstIndex, [&](const vec3& p) { return toTrouserHem(p, length); }, [&](const vec3& p) { return legShape(legSpace(p)); }, end, along, bottom, legWeights(end));
        }
    }

    // Skirt of a sitting person: it lies on the thighs, spreads a little on the seat and hangs down
    // in front of the knees. The hips do not move while somebody sits, so all of it follows the pelvis.
    void seatedSkirtPart() {
        const float HEM = -0.225f, SEAT = -0.066f;
        auto shape = [&](const vec3& p) {
            vec3 q(std::fabs(p.x), p.y, p.z);
            float rx = 0.152f + 0.032f * fat, rz = 0.116f + 0.040f * fat;
            float d = maxf((std::sqrt((p.x * p.x) / (rx * rx) + (p.z * p.z) / (rz * rz)) - 1.0f) * minf(rx, rz), -0.09f - p.y);        // hips
            d = smoothUnion(d, limb(q, vec3(0.078f, 0.014f, -0.02f), vec3(0.088f, -0.034f, -0.432f), 0.100f + 0.010f * fat, 0.074f), 0.060f);   // thighs
            d = smoothUnion(d, limb(p, vec3(0, 0.010f, -0.04f), vec3(0, -0.026f, -0.425f), 0.085f, 0.060f), 0.090f);                  // cloth between them
            float wave = std::sin(38.0f * p.z + 5.0f * p.x), pleat = std::sin(31.0f * p.x + 2.2f * std::sin(11.0f * p.x + 1.0f));
            d = smoothUnion(d, roundBox(p, vec3(0, -0.050f, -0.130f), vec3(0.192f + 0.010f * wave, 0.026f, 0.150f), 0.022f), 0.070f);   // on the seat
            // the hanging part gets wider towards the hem and falls in pleats
            float down = saturate((-0.03f - p.y) / 0.19f), front = p.z < -0.40f ? 1.0f : 0.35f;
            vec3 hang(p.x / (1.0f + 0.10f * down), p.y, p.z);
            float drape = roundBox(hang, vec3(0, -0.150f, -0.396f), vec3(0.170f, 0.140f, 0.116f + 0.010f * down), 0.055f) - 0.009f * down * front * pleat - 0.005f * down * wave * (1.0f - front);
            return smoothUnion(d, drape, 0.045f);
        };
        auto floorAt = [&](const vec3& p) { return lerpf(HEM, SEAT, smoothstep(-0.290f, -0.262f, p.z)); };      // the seat ends below the thighs
        auto d = [&](const vec3& p) {
            float all = shape(p) + 0.0022f * noise3(vec3(p.x * 34.0f, p.y * 20.0f, p.z * 16.0f));
            return smoothBoth(all, maxf(p.y - 0.10f, floorAt(p) - p.y), 0.008f);
        };
        const float s = pick(0.0145f, 0.026f, 0.044f);
        Material inside = bottom;
        inside.color = bottom.color * 0.30f;
        const size_t first = o.mesh.vertices.size();
        part(Axis(-0.26f).to(0.26f, s), Axis(-0.26f).to(0.13f, s), Axis(-0.57f).to(0.20f, s), d,
             [&](const vec3& p) { return p.y < HEM + 0.006f && shape(p) < -0.012f ? inside : bottom; }, [&](const vec3&) { return weights(PELVIS, 1.0f); });
        straightenHem(first, 0.9f * s, [&](const vec3& p) { return p.z < -0.292f ? vec3(0.0f, HEM - p.y, 0.0f) : vec3(9.0f); }, shape);
    }

    void skirtPart() {
        auto outline = [&](const vec3& p) {
            float down = saturate((0.10f - p.y) / 0.56f), angle = std::atan2(p.z, p.x);
            float rx = 0.152f + 0.032f * fat + 0.098f * std::sqrt(down), rz = 0.116f + 0.040f * fat + 0.122f * std::sqrt(down);
            float ripple = 0.016f * down * std::sin(9.0f * angle + 1.5f * std::sin(2.0f * angle));
            float r = std::sqrt((p.x * p.x) / (rx * rx) + (p.z * p.z) / (rz * rz));
            return (r - 1.0f) * minf(rx, rz) - ripple;
        };
        auto d = [&](const vec3& p) { return smoothBoth(outline(p), maxf(p.y - 0.10f, -0.46f - p.y), 0.010f); };
        float xz = pick(0.018f, 0.032f, 0.050f);
        unsigned int first = (unsigned int)o.mesh.indices.size();
        const size_t firstVertex = o.mesh.vertices.size();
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
        straightenHem(firstVertex, 0.027f, [](const vec3& p) { return vec3(0.0f, -0.46f - p.y, 0.0f); }, outline);
    }

    void backpackPart() {
        const Material bag = cloth(mix(st.bottomColor, rgb(150, 60, 40), 0.55f));
        Material dark = bag, webbing = cloth(rgb(48, 44, 46));
        dark.color = bag.color * 0.72f;
        auto d = [&](const vec3& p) {
            const vec3 q(std::fabs(p.x), p.y, p.z);
            const float belly = 0.010f * (1.0f - sqr(p.x / 0.128f));     // it is full, so the front bulges
            float pack = roundBox(p, vec3(0, 0.275f, 0.176f), vec3(0.126f, 0.170f, 0.060f + belly), 0.040f);
            pack = smoothUnion(pack, roundBox(p, vec3(0, 0.195f, 0.246f), vec3(0.094f, 0.074f, 0.022f + belly), 0.020f), 0.005f);      // front pocket
            pack = smoothUnion(pack, roundBox(q, vec3(0.128f, 0.170f, 0.176f), vec3(0.018f, 0.060f, 0.040f), 0.015f), 0.005f);        // side pockets
            pack = smoothUnion(pack, roundBox(p, vec3(0, 0.425f, 0.178f), vec3(0.133f, 0.048f, 0.070f + belly), 0.032f), 0.003f);     // lid
            return maxf(pack, 0.014f - torso(p));
        };
        const float s = pick(0.0085f, 0.020f, 0.045f);
        part(Axis(-0.17f).to(0.17f, s), Axis(0.08f).to(0.50f, s), Axis(0.05f).to(0.31f, s), d,
             [&](const vec3& p) { return p.y > 0.375f ? dark : bag; }, [&](const vec3&) { return weights(CHEST, 1.0f); });

        if (lod < 2) {                                               // straps of the lid, buckles, zip and handle
            const Material metal = Materials::metal(rgb(176, 178, 184));
            for (int side = -1; side <= 1; side += 2) {
                o.mesh.addBox(translate(side * 0.060f, 0.335f, 0.2570f) * scale(0.022f, 0.176f, 0.005f), webbing);
                o.mesh.addBox(translate(side * 0.060f, 0.318f, 0.2605f) * scale(0.030f, 0.020f, 0.009f), metal);
            }
            o.mesh.addTube(vec3(-0.075f, 0.238f, 0.2765f), vec3(0.075f, 0.238f, 0.2765f), 0.0032f, webbing, 6, true);
            o.mesh.addBox(translate(0.066f, 0.228f, 0.281f) * scale(0.007f, 0.020f, 0.003f), metal);
            vec3 last;
            for (int i = 0; i <= 8; ++i) {
                const float a = PI * i / 8;
                const vec3 p(0.036f * std::cos(a), 0.466f + 0.034f * std::sin(a), 0.128f);
                if (i > 0) o.mesh.addTube(last, p, 0.0055f, webbing, 6, true);
                last = p;
            }
        }
        while (o.weights.size() < o.mesh.vertices.size()) o.weights.push_back(weights(CHEST, 1.0f));

        // Shoulder straps: a padded band on the shirt, from the chest over the shoulder to the back.
        // From its lower end a narrow band runs below the arm to the bottom of the bag.
        const float width = st.child ? 0.017f : 0.021f, END = -36.0f;
        auto ontoCloth = [&](const vec3& from, const vec3& way, bool sleeves) {   // distance from the axis to the cloth
            auto shape = [&](float r) { const vec3 p = from + way * r; return sleeves ? shirtBody(p) : shirtTrunk(p); };
            float outside = 0.34f, inside;
            while (outside > 0.02f && shape(outside) > 0.0f) outside -= 0.012f;
            inside = outside; outside += 0.012f;
            for (int step = 0; step < 9; ++step) {
                const float middle = 0.5f * (inside + outside);
                (shape(middle) > 0.0f ? outside : inside) = middle;
            }
            return outside;
        };
        for (int side = -1; side <= 1; side += 2) {
            sheet((int)pick(36, 20, 10), 6, [&](float u, float v) {
                const float a = radians(lerpf(END, 215.0f, u)), across = (2.0f * v - 1.0f) * (float)side;
                const float down = smoothstep(20.0f, END, lerpf(END, 215.0f, u));                          // narrower and further outside
                const float x = 0.094f + (0.012f - 0.010f * fem) * down + across * width * (1.0f - 0.30f * down);
                const vec3 axis(side * x, 0.40f, 0.010f), way(0.0f, std::sin(a), -std::cos(a));
                const float edge = across * across * across * across, end = smoothstep(0.0f, 0.035f, u);   // both edges and the end are sewn down
                return axis + way * (ontoCloth(axis, way, true) + lerpf(-0.004f, 0.011f - 0.014f * edge, end));
            }, dark, [&](const vec3&) { return weights(CHEST, 1.0f); });
            const float from = 46.0f, to = 146.0f;
            sheet((int)pick(24, 14, 8), 4, [&](float u, float v) {
                const float a = radians(lerpf(from, to, u)), across = -(2.0f * v - 1.0f) * (float)side;
                const float y = lerpf(0.350f, 0.165f, smoothstep01(0.15f + 0.85f * u)) + 0.012f * across;
                const vec3 axis(0.0f, y, 0.010f), way(side * std::sin(a), 0.0f, -std::cos(a));
                return axis + way * (ontoCloth(axis, way, false) + 0.0055f - 0.007f * across * across * across * across);
            }, webbing, [&](const vec3&) { return weights(CHEST, 1.0f); });
        }
    }

    // ---- skin ----
    void neckPart() {
        auto d = [&](const vec3& p) {
            float neck = limb(p, vec3(0, 0.47f, 0.020f), vec3(0, 0.67f, 0.020f), 0.052f - 0.008f * fem - 0.007f * kid + 0.007f * fat, 0.049f - 0.008f * fem - 0.007f * kid + 0.007f * fat);
            float all = smoothUnion(torso(p), neck, 0.035f);
            // tendons and collar bones
            vec3 q(std::fabs(p.x), p.y, p.z);
            all = smoothUnion(all, limb(q, vec3(0.012f, 0.512f, -0.050f), vec3(0.055f, 0.516f, -0.036f), 0.004f, 0.003f), 0.014f);
            // under the collar the skin stays below the cloth
            if (neckDistance(p) > COLLAR + 0.013f) all = maxf(all, shirtBody(p) + 0.006f);
            return maxf(all, maxf(std::sqrt(p.x * p.x + p.z * p.z) - 0.085f, maxf(0.46f - p.y, p.y - 0.675f)));
        };
        float s = pick(0.0105f, 0.021f, 0.035f);
        part(Axis(-0.10f).to(0.10f, s), Axis(0.44f).to(0.69f, s), Axis(-0.10f).to(0.12f, s), d,
             [&](const vec3&) { return skin; }, [&](const vec3& p) { return bodyWeights(vec3(0.0f, p.y, p.z)); });
    }

    void armSkinPart() {
        const float start = st.sleeve - 0.025f, wrist = UPPER_ARM + FOREARM;
        auto hand = [&](const vec3& a) {
            vec3 h(a.x, a.y + wrist, a.z);                           // origin = wrist, palm faces the body (-x)
            float d = roundBox(h, vec3(0.0f, -0.052f, 0.0f), vec3(0.0135f, 0.044f, 0.040f), 0.013f);
            d = smoothUnion(d, limb(h, vec3(0, 0.02f, 0), vec3(0, -0.02f, 0), 0.022f, 0.021f), 0.025f);
            static const float base[4] = {-0.0275f, -0.0095f, 0.0085f, 0.0255f}, length[4] = {0.066f, 0.072f, 0.068f, 0.054f};
            if (lod > 0) {                                           // from some distance the fingers are one piece
                d = smoothUnion(d, limb(h, vec3(0.0f, -0.092f, -0.017f), vec3(-0.020f, -0.140f, -0.015f), 0.0165f, 0.0135f), 0.016f);
                d = smoothUnion(d, limb(h, vec3(0.0f, -0.092f, 0.016f), vec3(-0.020f, -0.134f, 0.014f), 0.0165f, 0.0135f), 0.016f);
                return smoothUnion(d, limb(h, vec3(-0.004f, -0.022f, -0.026f), vec3(-0.024f, -0.066f, -0.043f), 0.0155f, 0.0125f), 0.014f);
            }
            for (int i = 0; i < 4; ++i) {                            // relaxed fingers, slightly bent
                vec3 k(0.001f, -0.088f + 0.004f * std::fabs(i - 1.0f), base[i]);
                vec3 m = k + vec3(-0.017f - 0.003f * i, -0.46f * length[i], -0.05f * base[i]), t = m + vec3(-0.030f - 0.002f * i, -0.24f * length[i], -0.05f * base[i]);
                d = smoothUnion(d, minf(limb(h, k, m, 0.0102f, 0.0092f), limb(h, m, t, 0.0092f, 0.0080f)), 0.005f);
            }
            vec3 b(-0.005f, -0.022f, -0.026f), m(-0.020f, -0.054f, -0.043f), t(-0.030f, -0.082f, -0.041f);
            d = smoothUnion(d, limb(h, b, m, 0.0150f, 0.0105f), 0.014f);
            return smoothUnion(d, limb(h, m, t, 0.0105f, 0.0080f), 0.004f);
        };
        auto d = [&](const vec3& a) { return maxf(smoothUnion(armBody(a), hand(a), 0.012f), a.y + start); };
        Axis X(-0.075f), Y(-0.735f), Z(-0.095f);
        if (lod == 0) { X.to(-0.045f, 0.010f).to(0.02f, 0.0066f).to(0.065f, 0.0120f); Y.to(-0.60f, 0.0085f).to(-0.53f, 0.0120f).to(-start + 0.02f, 0.028f); Z.to(0.060f, 0.0060f); }
        else { float s = pick(0, 0.0130f, 0.025f); X.to(0.065f, s); Y.to(-0.50f, s).to(-start + 0.03f, pick(0, 0.045f, 0.09f)); Z.to(0.065f, s); }
        pairOfParts(X, Y, Z, d, [&](const vec3&) { return skin; },
                    [&](const vec3& a) {
                        const float fore = smoothstep(-0.045f, 0.045f, -a.y - UPPER_ARM), below = -a.y - wrist;
                        // everything below the knuckles belongs to the fingers; a point belongs to the thumb
                        // if it is closer to the thumb than to the index finger and the palm
                        const vec3 h(a.x, a.y + wrist, a.z);
                        const float toThumb = minf(limb(h, vec3(-0.005f, -0.022f, -0.026f), vec3(-0.020f, -0.054f, -0.043f), 0.0150f, 0.0105f),
                                                   limb(h, vec3(-0.020f, -0.054f, -0.043f), vec3(-0.030f, -0.082f, -0.041f), 0.0105f, 0.0080f));
                        const float toIndex = minf(limb(h, vec3(0.001f, -0.050f, -0.0275f), vec3(0.001f, -0.084f, -0.0275f), 0.0120f, 0.0102f),
                                                   minf(limb(h, vec3(0.001f, -0.084f, -0.0275f), vec3(-0.016f, -0.114f, -0.0260f), 0.0102f, 0.0092f),
                                                        limb(h, vec3(-0.016f, -0.114f, -0.0260f), vec3(-0.046f, -0.130f, -0.0250f), 0.0092f, 0.0080f)));
                        const float isThumb = smoothstep(-0.0050f, 0.0060f, toIndex - toThumb) * smoothstep(-0.018f, -0.030f, a.z);
                        const float bend = smoothstep(KNUCKLES - 0.014f, KNUCKLES + 0.012f, below) * (1.0f - isThumb);
                        const float thumb = smoothstep(0.020f, 0.046f, below) * isThumb;
                        return weights(UPPER_ARM_L, 1.0f - fore, FOREARM_L, maxf(0.0f, fore - bend - thumb), FINGERS_L, bend, THUMB_L, thumb);
                    }, UPPER_ARM_L, vec3(0.0f));
    }

    void legSkinPart() {
        float top = st.bottom == PersonStyle::Skirt ? 0.26f : 0.33f;
        auto d = [&](const vec3& l) { return maxf(legBody(l), maxf(l.y + top, -THIGH - SHIN - 0.05f - l.y)); };
        float s = pick(0.013f, 0.024f, 0.036f);
        pairOfParts(Axis(-0.10f).to(0.10f, s), Axis(-0.88f).to(-top + 0.03f, pick(0.024f, 0.045f, 0.08f)), Axis(-0.09f).to(0.10f, s), d,
                    [&](const vec3&) { return st.warm ? cloth(mix(st.bottomColor * 0.45f, rgb(44, 42, 48), 0.6f)) : skin; },
                    [&](const vec3& l) {
                        float shin = smoothstep(-0.045f, 0.045f, -l.y - THIGH), foot = smoothstep(-0.03f, 0.02f, -l.y - THIGH - SHIN);
                        return weights(THIGH_L, 1.0f - shin, SHIN_L, shin - foot, FOOT_L, foot);
                    }, THIGH_L, vec3(0.0f));
    }

    vec3 woolColor() const {
        static const vec3 WOOL[7] = {rgb(176, 44, 48), rgb(38, 62, 104), rgb(222, 206, 176), rgb(60, 104, 82), rgb(206, 142, 56), rgb(112, 60, 98), rgb(96, 104, 112)};
        return WOOL[(int)(3.4999f * (st.feature(21) + 1.0f))];
    }

    // Scarf: a thick ring around the neck; one end hangs down in front, on the shirt
    void scarfPart() {
        const float y0 = 0.545f;
        auto d = [&](const vec3& p) {
            const float a = std::atan2(p.x, -(p.z - 0.004f)), r = std::sqrt(p.x * p.x + sqr(p.z - 0.004f));
            const float level = y0 - 0.022f * std::cos(a) + 0.004f * std::sin(3.0f * a + 1.0f);              // lower in front
            const float fold = 0.0022f * std::sin(5.0f * a + 90.0f * (p.y - level));
            const float ring = std::sqrt(sqr(r - 0.072f - 0.006f * fat) * 1.25f + sqr(p.y - level) * 0.62f) - 0.0235f + fold;
            const float x = p.x - 0.040f - 0.010f * std::sin(9.0f * p.y);
            float end = maxf(std::fabs(shirtTrunk(p) - 0.011f) - 0.0085f, std::fabs(x) - 0.034f);
            end = maxf(end, maxf(p.y - y0 + 0.02f, 0.270f + 0.03f * kid - p.y));
            if (p.z > 0.0f) end = 1.0f;
            return smoothUnion(ring, end, 0.014f);
        };
        const float s = pick(0.0105f, 0.020f, 0.034f);
        Material wool = cloth(woolColor(), (float)PersonStyle::Knit);
        const vec3 other = mix(woolColor(), rgb(240, 234, 222), 0.75f);
        part(Axis(-0.125f).to(0.125f, s), Axis(0.24f).to(y0 + 0.06f, s), Axis(-0.23f).to(0.125f, s), d, [&](const vec3& p) {
            Material m = wool;
            if (p.y < y0 - 0.05f && p.z < -0.05f && (p.y < 0.300f + 0.03f * kid ? false : (int)std::floor(p.y / 0.030f) % 4 == 0)) m.color = other;
            return m;
        }, [&](const vec3& p) { const float up = 0.30f * smoothstep(y0 - 0.02f, y0 + 0.03f, p.y); return weights(CHEST, 1.0f - up, HEAD, up); });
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
                        if (lod < 2 && p.z < -0.132f && p.y < -0.034f) return sole;      // toe cap
                        return laces ? lace : shoe;
                    },
                    [&](const vec3&) { return weights(FOOT_L, 1.0f); }, FOOT_L, vec3(0.0f));
    }

    // ---- head: origin = top of the neck, eyes 0.12 m above it ----
    static constexpr float EYE_WIDTH = 0.0154f;                      // half width of the opening
    float eyeUp() const { return 0.0056f + 0.0008f * fem + 0.0012f * kid + 0.0005f * st.feature(0); }
    float eyeLow() const { return 0.0053f + 0.0006f * kid; }
    float eyeTilt() const { return 0.07f + 0.05f * st.feature(1); }
    float eyeOpening(const vec3& q) const {                          // almond shape between the eyelids, q.x >= 0
        const float w = EYE_WIDTH, up = eyeUp(), low = eyeLow();
        const float R = (w * w + up * up) / (2.0f * up), S = (w * w + low * low) / (2.0f * low);
        float x = q.x - EYE_X, y = q.y - EYE_Y - eyeTilt() * x;
        float upper = std::sqrt(x * x + (y + R - up) * (y + R - up)) - R, lower = std::sqrt(x * x + (y - S + low) * (y - S + low)) - S;
        return maxf(upper, lower);
    }

    static constexpr float MOUTH_Y = 0.0520f;
    float mouthWidth() const { return 0.0245f + 0.0015f * st.feature(2) - 0.0015f * fem - 0.0030f * kid; }
    // height of the line between the lips: straight in the middle, the corners turn up a little
    float smile(float x) const { float u = x / 0.0245f; return MOUTH_Y - 0.0006f * std::cos(3.0f * u) + 0.0026f * u * u * u * u / (1.0f + 0.6f * u * u); }

    float earX = 0.0f;                                               // where the ears sit on the side of this head
    float sideOfHead(float y, float z) const {                       // half width of the head at this place
        float x = 0.115f;
        for (int step = 0; step < 40; ++step) x -= 0.8f * maxf(0.0f, face(vec3(x, y, z)));
        return x;
    }

    // Auricle: a thin plate that stands off at the back, a rolled rim, an inner fold, the hollow
    // in front of the ear canal, and the lobe.
    float ear(const vec3& p) const {
        const float u = std::fabs(p.x) - earX, h = p.y - 0.1110f, w = p.z - 0.0150f, k = (1.0f - 0.06f * fem) * (1.0f + 0.05f * st.feature(14));
        const float back = 0.44f * u + 0.90f * w, b = (0.90f * u - 0.44f * w) / k;             // turned out by 26 degrees
        const float a = (0.98f * back - 0.19f * h) / k, v = (0.98f * h + 0.19f * back) / k;    // leans back a little
        auto ring = [](float x, float y, float rx, float ry) {
            const float k0 = std::sqrt(sqr(x / rx) + sqr(y / ry)), k1 = std::sqrt(sqr(x / (rx * rx)) + sqr(y / (ry * ry)));
            return k1 < 1e-6f ? -rx : k0 * (k0 - 1.0f) / k1;
        };
        const float egg = 1.0f + 6.0f * v;                                                     // wider at the top
        float d = ellipsoid(vec3(b, v, a / egg), vec3(0.0030f, 0.0f, 0.0f), vec3(0.0038f, 0.0285f, 0.0165f));
        const float fold = ring(a / egg - 0.0005f, v + 0.0015f, 0.0088f, 0.0180f), inner = smoothstep(-0.004f, 0.003f, a);
        d = smoothUnion(d, std::sqrt(fold * fold + sqr(b - 0.0052f)) - 0.0024f * inner + 0.004f * (1.0f - inner), 0.0035f);
        d = smoothCut(d, ellipsoid(vec3(b, v, a), vec3(0.0088f, -0.0030f, -0.0030f), vec3(0.0078f, 0.0108f, 0.0066f)), 0.0035f);
        const float rim = ring(a / egg, v, 0.0155f, 0.0275f), low = smoothstep(-0.008f, -0.022f, v - 0.35f * a);
        d = smoothUnion(d, std::sqrt(rim * rim + sqr(b - 0.0056f)) - lerpf(0.0030f, 0.0016f, low), 0.0025f);
        d = smoothUnion(d, ellipsoid(vec3(b, v, a), vec3(0.0036f, -0.0275f, -0.0035f), vec3(0.0040f, 0.0085f, 0.0075f)), 0.0060f);
        d = smoothUnion(d, sphere(vec3(b, v, a), vec3(0.0046f, -0.0050f, -0.0125f), 0.0036f), 0.0050f);
        d = smoothUnion(d, limb(vec3(b, v, a), vec3(0.0030f, -0.0080f, -0.0120f), vec3(0.0030f, -0.0250f, -0.0065f), 0.0028f, 0.0032f), 0.0050f);
        return smoothUnion(d, ellipsoid(vec3(u, h, w), vec3(-0.0050f, -0.002f, -0.0010f), vec3(0.0080f, 0.0180f, 0.0100f)), 0.0050f);
    }

    template <class Weigh> void ears(const Weigh& weigh) {
        for (int side = -1; side <= 1; side += 2) {
            const float from = side < 0 ? -earX - 0.024f : earX - 0.008f;
            part(Axis(from).to(from + 0.032f, 0.0016f), Axis(0.066f).to(0.147f, 0.0019f), Axis(-0.012f).to(0.044f, 0.0016f),
                 [&](const vec3& p) { return ear(p); },
                 [&](const vec3& p) {
                     Material m = skin;
                     const vec3 hollow(earX + 0.005f, 0.1065f, 0.0110f), q(std::fabs(p.x), p.y, p.z);
                     m.color = m.color * mix(vec3(0.98f, 0.88f, 0.86f), vec3(0.68f, 0.50f, 0.47f), side01(0.0095f, 0.0020f, length(q - hollow)));
                     return m;
                 }, weigh);
        }
    }

    float face(const vec3& p) const {
        vec3 q(std::fabs(p.x), p.y, p.z);
        const float narrow = 1.0f - 0.045f * fem + 0.030f * st.feature(3);
        float d = ellipsoid(p, vec3(0, 0.152f, 0.010f), vec3(0.0760f, 0.084f, 0.094f));                                       // skull
        const float neck = (0.049f - 0.008f * fem - 0.007f * kid + 0.007f * fat) / (st.child ? CHILD_HEAD_SIZE : HEAD_SIZE);      // as neckPart()
        d = smoothUnion(d, ellipsoid(p, vec3(0, 0.092f, -0.012f), vec3((0.0610f - 0.0015f * fem + 0.005f * fat) * narrow, 0.074f, 0.070f)), 0.040f);
        if (d > 0.06f) return smoothUnion(d, limb(p, vec3(0, -0.02f, 0.021f), vec3(0, 0.06f, 0.019f), neck - 0.0080f, neck), 0.018f);
        // lower jaw: from the ear down to its angle and forward to the chin
        const float jaw = (0.0425f - 0.0065f * fem + 0.007f * fat - 0.002f * kid + 0.0025f * st.feature(13)) * narrow, chin = 0.0245f - 0.0015f * fem + 0.0030f * st.feature(4), r = 0.0135f - 0.0015f * fem + 0.0035f * fat + 0.001f * kid;
        d = smoothUnion(d, limb(q, vec3(jaw + 0.012f, 0.088f, 0.004f), vec3(jaw, 0.052f, -0.006f), r, r), 0.038f);
        d = smoothUnion(d, limb(q, vec3(jaw, 0.052f, -0.006f), vec3(0.0110f - 0.002f * fem, chin, -0.0610f), r, r + 0.0005f), 0.040f);
        d = smoothUnion(d, ellipsoid(p, vec3(0, chin + 0.0010f, -0.0665f + 0.002f * fem), vec3(0.0190f - 0.003f * fem, 0.0125f, 0.0130f)), 0.022f);   // chin
        d = smoothUnion(d, sphere(q, vec3(0.0430f * narrow, 0.0880f, -0.0480f), 0.0200f + 0.003f * kid + 0.003f * fat), 0.035f);                    // cheek bones
        d = smoothUnion(d, limb(q, vec3(0.008f, 0.1390f, -0.0760f), vec3(0.046f, 0.1400f, -0.0600f), 0.0075f, 0.0065f), 0.026f - 0.005f * fem);     // brow bone
        d = smoothCut(d, sphere(q, vec3(EYE_X + 0.0005f, EYE_Y - 0.0005f, -0.1010f), 0.0215f), 0.020f);                                    // eye sockets
        // nose: narrow bridge, rounded tip, wings
        const float size = 1.0f - 0.13f * fem - 0.22f * kid + 0.08f * st.feature(5), wide = 1.0f + 0.14f * st.feature(6) + 0.9f * saturate(0.75f - st.skin.x);
        const float tip = 0.0850f + 0.0015f * st.feature(7) + 0.002f * kid;
        d = smoothUnion(d, limb(p, vec3(0, 0.1240f, -0.0765f), vec3(0, tip + 0.0040f, -0.0935f - 0.004f * (size - 0.9f) / 0.1f * 0.5f), 0.0052f, 0.0066f * size), 0.014f);
        d = smoothUnion(d, sphere(p, vec3(0, tip, -0.0965f), 0.0092f * size), 0.009f);
        d = smoothUnion(d, ellipsoid(q, vec3(0.0098f * size * wide, tip - 0.0030f, -0.0850f), vec3(0.0062f, 0.0060f, 0.0085f) * size), 0.007f);
        // lips: two soft rolls above and below the line between them, a groove under the nose
        vec3 m(p.x, p.y - smile(p.x) + MOUTH_Y, p.z - 8.0f * p.x * p.x);
        const float full = (st.female ? 1.12f : 0.80f) + 0.18f * st.feature(8) + 0.8f * saturate(0.60f - st.skin.x), half = mouthWidth();
        d = smoothUnion(d, ellipsoid(m, vec3(0, MOUTH_Y - 0.001f, -0.0660f), vec3(0.0270f, 0.0170f, 0.0120f)), 0.018f);
        d = smoothUnion(d, ellipsoid(m, vec3(0, MOUTH_Y + 0.0040f, -0.0768f), vec3(half - 0.003f, 0.0038f * full, 0.0060f)), 0.007f);
        d = smoothUnion(d, ellipsoid(m, vec3(0, MOUTH_Y - 0.0048f, -0.0760f), vec3(half - 0.006f, 0.0046f * full, 0.0062f)), 0.007f);
        d = smoothCut(d, limb(p, vec3(0, tip - 0.0090f, -0.0890f), vec3(0, MOUTH_Y + 0.0090f, -0.0870f), 0.0026f, 0.0030f), 0.006f);
        d = smoothCut(d, limb(q, vec3(0.0f, MOUTH_Y - 0.0135f, -0.0850f), vec3(0.012f, MOUTH_Y - 0.0125f, -0.0820f), 0.0030f, 0.0020f), 0.012f);
        // ears
        if (lod > 0 && earX > 0.0f) {                                // from close by they are a part of their own, see ears()
            float ear = ellipsoid(q, vec3(earX + 0.005f, 0.110f, 0.014f), vec3(0.0085f, 0.030f, 0.0170f));
            ear = smoothCut(ear, ellipsoid(q, vec3(earX + 0.0125f, 0.113f, 0.008f), vec3(0.0065f, 0.019f, 0.0100f)), 0.007f);
            d = smoothUnion(d, ear, 0.008f);
        }
        return smoothUnion(d, limb(p, vec3(0, -0.02f, 0.021f), vec3(0, 0.06f, 0.019f), neck - 0.0080f, neck), 0.018f);
    }

    // Share of the lower jaw in the movement of a point of the face. The lips part along the
    // line between them; at the corners of the mouth they stay together.
    float jawShare(const vec3& p) const {
        const float x = std::fabs(p.x), line = p.y - smile(p.x);
        float below = side01(0.0008f, -0.0010f, line), front = side01(0.0f, -0.045f, p.z);
        float lips = 1.0f - sqr(saturate(x / (mouthWidth() + 0.0005f))), chin = side01(0.060f, 0.020f, x);
        return below * front * mix(vec3(lips), vec3(chin), side01(-0.004f, -0.022f, line)).x * side01(-0.012f, 0.010f, p.y);
    }
    float cornerShare(const vec3& p) const {
        float x = std::fabs(p.x) - mouthWidth(), y = p.y - smile(mouthWidth());
        return p.z < -0.03f ? 0.9f * std::exp(-(x * x + 0.7f * y * y) / sqr(0.0115f)) : 0.0f;
    }

    Material facePaint(const vec3& p) const {
        Material m = skin;
        vec3 q(std::fabs(p.x), p.y, p.z);
        bool front = p.z < -0.045f;
        const vec3 rose = st.skin * vec3(1.00f, 0.76f, 0.74f);
        const float line = p.y - smile(p.x), dark = saturate((0.80f - st.skin.x) * 2.0f);      // dark skin needs other lips
        if (front) {
            // cheeks and nose are a little redder
            m.color = mix(m.color, rose, (0.20f + 0.10f * fem + 0.10f * kid) * side01(0.034f, 0.004f, length(q - vec3(0.044f, 0.080f, -0.062f))) + 0.14f * side01(0.018f, 0.004f, length(p - vec3(0, 0.084f, -0.105f))));
            // lips
            float width = mouthWidth() + 0.0005f, taper = saturate(1.0f - sqr(p.x / width)), cupid = 1.0f - 0.16f * std::exp(-sqr(p.x / 0.0035f));
            float upper = line > 0.0f ? line / (0.0074f * cupid * taper + 0.0002f) : -line / (0.0092f * taper + 0.0002f);
            float lip = side01(1.10f, 0.85f, upper) * (q.x < width ? 1.0f : 0.0f);
            vec3 lipColor = st.female ? mix(rgb(190, 108, 104), st.skin * vec3(0.94f, 0.64f, 0.66f), dark) : st.skin * vec3(0.90f, 0.75f, 0.74f);
            m.color = mix(m.color, lipColor, lip * (st.female ? 0.72f : 0.55f));
            m.ks += 0.06f * lip;
            // the smile itself, with small dimples at the ends
            float mouth = side01(0.0019f, 0.0007f, std::fabs(line)) * side01(width + 0.002f, width - 0.001f, q.x);
            float dimple = side01(0.0045f, 0.0020f, length(vec3(q.x - width - 0.0012f, p.y - smile(width), 0.0f)));
            m.color = mix(m.color, st.skin * vec3(0.42f, 0.22f, 0.21f), maxf(lod < 2 ? 0.0f : 0.95f * mouth, lod == 0 ? 0.12f * dimple : 0.0f));
            // nostrils
            m.color = mix(m.color, st.skin * 0.50f, 0.8f * side01(0.0046f, 0.0022f, length(q - vec3(0.0060f, 0.0772f, -0.0935f))));
            // lashes: dark rim of the lids, thicker at the outer end
            float lid = lod == 0 ? 1.0f : eyeOpening(q), outer = saturate((q.x - EYE_X) / 0.016f);
            float rim = p.y > EYE_Y ? (st.female ? 0.0017f + 0.0011f * outer : 0.0010f) : 0.0004f;
            m.color = mix(m.color, rgb(40, 27, 23), side01(rim + 0.0009f, rim - 0.0006f, lid) * (p.y > EYE_Y ? (st.female ? 0.95f : 0.75f) : 0.35f));
            // crease above the upper lid, soft shadow around the eye
            float crease = p.y > EYE_Y ? side01(0.0016f, 0.0004f, std::fabs(lid - 0.0052f)) : 0.0f;
            m.color = mix(m.color, st.skin * vec3(0.72f, 0.60f, 0.57f), 0.55f * crease + 0.22f * side01(0.011f, 0.002f, lod == 0 ? eyeOpening(q) : lid));
            if (lod == 3 && lid < 0.002f) {                          // from afar the eyes are only painted
                float iris = length(vec3(q.x - EYE_X, p.y - EYE_Y, 0.0f));
                m.color = iris < 0.0080f ? rgb(52, 38, 30) : rgb(228, 224, 219);
            }
        }
        if (st.beard && p.z < 0.004f) {
            float low = side01(0.070f, 0.058f, p.y + 0.35f * maxf(0.0f, 0.045f - q.x) - 0.75f * maxf(0.0f, q.x - 0.045f)) * side01(-0.012f, 0.004f, p.y);
            float mouth = std::sqrt(sqr(p.x / 0.0225f) + sqr(line / 0.0078f));
            float moustache = side01(0.0725f, 0.067f, p.y) * side01(0.035f, 0.028f, q.x);
            float dense = maxf(low, moustache) * side01(0.95f, 1.15f, mouth);
            m.color = mix(m.color, st.hairColor, 0.80f * dense);
        }
        // fine short hair softens the border between skin and hair
        if (lod < 2 && !st.cap && p.y > 0.055f) m.color = mix(m.color, mix(st.skin, st.hairColor, 0.8f) * 0.85f, 0.60f * side01(0.0085f, 0.0005f, hairShape(p)));
        return m;
    }

    mutable float hairLine = 0.0f;                                   // distance of the last point from the border of the hair
    float hairShape(const vec3& p) const {
        vec3 q(std::fabs(p.x), p.y, p.z);
        const bool tidy = st.hair == PersonStyle::Ponytail || st.hair == PersonStyle::Bun;
        float volume = st.hair == PersonStyle::Curly ? 0.020f : (st.hair == PersonStyle::Thin ? 0.0015f : (tidy ? 0.005f : 0.008f));
        if (st.hair == PersonStyle::Short) volume = lerpf(0.0015f, 0.008f, smoothstep(0.11f, 0.19f, p.y));      // sides are cut shorter
        if (st.cap) volume = 0.002f;
        if (lod > 0) volume += 0.45f * strandLength();             // the strands are drawn only from close by
        float d = ellipsoid(p, vec3(0, 0.152f, 0.012f), vec3(0.0765f, 0.084f, 0.094f) + vec3(volume));
        // the hair line leaves the face, the ears and the neck free
        const float high = 0.0040f * st.feature(9);
        float faceHole = ellipsoid(p, vec3(0, 0.090f, -0.105f), vec3(0.0690f + 0.002f * fem, 0.1130f + high, 0.0840f));
        float lowest = 0.052f + (st.hair == PersonStyle::Short ? 1.15f : 0.55f) * maxf(0.0f, 0.035f - p.z);      // higher in front of the ears
        if (st.hair == PersonStyle::Short) {
            // swept up at the front, combed to one side
            float sweep = 0.0030f * std::sin(95.0f * (p.x + 0.35f * p.z) + 2.0f * std::sin(30.0f * p.z)) * smoothstep(0.17f, 0.21f, p.y);
            if (!st.cap) {
                d = smoothUnion(d, limb(p, vec3(0.034f, 0.210f, -0.044f), vec3(-0.036f, 0.216f, -0.042f), 0.013f, 0.016f + 0.003f * st.feature(10)), 0.030f);
                d = smoothUnion(d, ellipsoid(p, vec3(-0.004f, 0.220f, -0.004f), vec3(0.054f, 0.022f + 0.003f * st.feature(10), 0.062f)), 0.035f);
            }
            d = maxf(d + sweep, lowest - p.y);
        } else if (st.hair == PersonStyle::Curly) {
            d += 0.008f * noise3(p * 80.0f) + 0.004f * noise3(p * 150.0f + vec3(2.0f));
            d = maxf(d, lowest - 0.005f - p.y);
        } else if (st.hair == PersonStyle::Thin) {
            d = maxf(d, lowest - p.y);
            faceHole = minf(faceHole, ellipsoid(p, vec3(0, 0.225f, -0.050f), vec3(0.052f, 0.060f, 0.080f)));                    // receding
        } else {
            d = maxf(d, lowest - 0.012f - p.y);
            // side parting: two locks frame the forehead
            float part = 0.022f;
            float bang = limb(p, vec3(part - 0.004f, 0.219f, -0.052f), vec3(-0.066f, 0.150f, -0.050f), 0.011f, 0.010f);
            bang = minf(bang, limb(p, vec3(part + 0.004f, 0.219f, -0.052f), vec3(0.074f, 0.158f, -0.036f), 0.010f, 0.009f));
            if (!st.cap && !tidy) d = smoothUnion(d, bang, 0.030f);
            if (st.hair == PersonStyle::Long) {
                // falls over the ears down to the shoulder blades, ends curl inwards
                float wave = 0.007f * std::sin(p.y * 34.0f + 3.0f * p.x);
                float fall = roundBox(vec3(p.x, p.y, p.z + wave), vec3(0, 0.030f, 0.066f - 0.06f * minf(0.0f, p.y - 0.02f)),
                                      vec3(0.078f + 0.05f * saturate(0.10f - p.y), 0.150f, 0.032f), 0.031f);
                fall += 0.0022f * std::sin(p.x * 190.0f + 5.0f * std::sin(p.y * 20.0f));
                fall = smoothUnion(fall, limb(q, vec3(0.071f, 0.165f, -0.006f), vec3(0.077f, -0.030f, 0.036f), 0.016f, 0.012f), 0.025f);
                d = smoothUnion(d, fall, 0.030f);
            } else if (st.hair == PersonStyle::Ponytail) {
                d = smoothUnion(d, limb(p, tiePoint() * 0.90f + vec3(0, 0.016f, 0), tiePoint(), 0.020f, 0.011f), 0.030f);   // gathered at the back
            }
        }
        const float earHole = st.hair == PersonStyle::Long ? 1.0f : ellipsoid(q, vec3(maxf(earX, 0.070f) + 0.016f, 0.103f, 0.004f), vec3(0.018f, 0.036f, 0.024f));
        hairLine = minf(faceHole, earHole);
        if (st.hair != PersonStyle::Long) hairLine = minf(hairLine, p.y - lowest);              // long hair has no lower border on the head
        d = smoothCut(d, faceHole, 0.010f);
        return smoothCut(d, earHole, 0.008f);
    }

    // Where combed back hair is tied together
    vec3 tiePoint() const { return st.hair == PersonStyle::Bun ? vec3(0, 0.222f, 0.072f) : vec3(0, 0.182f, 0.112f); }

    float strandLength() const {
        if (st.cap) return 0.005f;
        switch (st.hair) {
            case PersonStyle::Short: return 0.010f;
            case PersonStyle::Curly: return 0.018f;
            case PersonStyle::Thin:  return 0.006f;
            case PersonStyle::Long:  return 0.007f;
            default:                 return 0.0045f;                   // combed back tightly
        }
    }

    // Hair is drawn as a stack of thin shells above the scalp. The fragment shader keeps only
    // those points of a shell that belong to a strand (hairGap() in surface.glsl), so the hair
    // gets depth, a soft outline and a soft hair line. All shells share the pattern
    // coordinates of the scalp: x, z = across the strands, y = distance from the crown.
    void strands(size_t firstVertex, size_t firstIndex) {
        const vec3 middle(0.0f, 0.152f, 0.012f);
        const bool curly = st.hair == PersonStyle::Curly;
        const bool tidy = st.hair == PersonStyle::Ponytail || st.hair == PersonStyle::Bun;
        const vec3 pole = tidy ? normalize(tiePoint() - middle) : vec3(0, 1, 0);        // the strands start (or meet) here
        const vec3 poleBack = tidy ? normalize(cross(vec3(1, 0, 0), pole)) : vec3(0, 0, 1);
        const size_t endVertex = o.mesh.vertices.size(), endIndex = o.mesh.indices.size();
        std::vector<vec3> flow(endVertex - firstVertex);
        std::vector<float> grown(endVertex - firstVertex, 1.0f);     // the hair gets shorter and thinner towards its border
        for (size_t i = firstVertex; i < endVertex; ++i) {
            Vertex& v = o.mesh.vertices[i];
            vec3 c = v.position - middle;
            hairShape(v.position);
            if (st.hair != PersonStyle::Long || c.y > 0.0f) grown[i - firstVertex] = smoothstep(-0.001f, curly ? 0.008f : 0.016f, hairLine);
            if (tidy) c = vec3(c.x, dot(c, pole), dot(c, poleBack));
            float r = maxf(0.004f, std::sqrt(c.x * c.x + c.z * c.z));
            float along = tidy || c.y > 0.0f ? 0.09f * std::atan2(r, c.y) : 0.1414f - c.y;
            vec3 q(0.09f * c.x / r, along, 0.09f * c.z / r);
            if (curly) q = v.position * vec3(1.0f, 14.0f, 1.0f);     // curls have no direction
            v.surface.x = q.x; v.surface.y = q.y; v.surface.z = q.z;
            // the strands lie down in this direction: away from the crown, later straight down
            vec3 away = normalize(mix(vec3(c.x, 0.0f, c.z) / r + vec3(0, -0.25f, 0), vec3(0, -1, 0), smoothstep(0.06f, -0.03f, c.y)));
            if (tidy) away = (pole * away.y + poleBack * away.z + vec3(away.x, 0, 0)) * -1.0f;      // towards the tie
            away = away - v.normal * dot(away, v.normal);
            if (st.hair == PersonStyle::Short) {                     // the fringe is combed up and to one side
                float front = smoothstep(-0.010f, -0.055f, c.z) * smoothstep(0.02f, 0.05f, c.y);
                vec3 combed(-0.75f, 0.45f, 0.35f);
                away = mix(away, normalize(combed - v.normal * dot(combed, v.normal)), front);
            }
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
                const float full = grown[i - firstVertex];
                v.position += (v.normal * (h * (1.0f - 0.35f * h)) + flow[i - firstVertex] * (0.9f * h * h)) * (reach * (0.25f + 0.75f * full));
                v.color.w = minf(1.0f, h + 0.30f * (1.0f - full));
                o.mesh.vertices.push_back(v);
                BoneWeights w = o.weights[i];
                o.weights.push_back(w);
            }
            for (size_t i = firstIndex; i < endIndex; ++i) {
                strandTriangles.push_back(o.mesh.indices[i] + shift);
            }
        }
    }

    // One lock of hair: a tube along path(t) with the radius thickness(t), 0 <= t <= 1.
    // 'middle(t)' = axis of the whole bundle; the light treats the bundle partly as one body.
    template <class Path, class Thick, class Middle, class Weigh>
    void lock(int sides, int rings, const Path& path, const Thick& thickness, const Middle& middle, float number, float tone, const Weigh& weigh) {
        const size_t first = o.mesh.vertices.size();
        Material m = hair;
        m.emissive = -tone;                                          // negative = closed surface, size = brightness
        vec3 side(1, 0, 0);
        float along = 0.0f;
        for (int i = 0; i <= rings; ++i) {
            const float t = (float)i / rings, r = thickness(t);
            const vec3 p = path(t), dir = normalize(path(minf(1.0f, t + 0.01f)) - path(maxf(0.0f, t - 0.01f)));
            side = normalize(side - dir * dot(side, dir));
            const vec3 other = cross(dir, side);
            if (i > 0) along += distance(p, path((float)(i - 1) / rings));
            for (int k = 0; k <= sides; ++k) {
                const float a = TWO_PI * k / sides;
                const vec3 n = side * std::cos(a) + other * std::sin(a), at = p + n * r;
                vec3 bundle = at - middle(t);
                bundle = bundle - dir * dot(bundle, dir);
                o.mesh.addVertex(at, normalize(n * 0.55f + normalize(bundle + n * 0.002f) * 0.65f), m,
                                 vec3(number * 0.137f + 0.016f * std::cos(a), along, number * 0.071f + 0.016f * std::sin(a)));
                o.weights.push_back(weigh(at));
            }
        }
        for (int i = 0; i < rings; ++i)
            for (int k = 0; k < sides; ++k) {
                unsigned int a = (unsigned int)first + i * (sides + 1) + k, b = a + sides + 1;
                o.mesh.addTriangle(a, a + 1, b + 1);
                o.mesh.addTriangle(a, b + 1, b);
            }
    }

    // Ponytail: a bundle of locks that hangs from an elastic band and thins out at the end
    template <class Weigh> void ponytail(const Weigh& weigh) {
        const vec3 a = tiePoint(), b = a + vec3(0, 0.026f, 0.048f), c(0, 0.085f, 0.196f), e(0, -0.070f, 0.136f);
        auto middle = [&](float t) {
            const float s = 1.0f - t;
            return a * (s * s * s) + b * (3.0f * s * s * t) + c * (3.0f * s * t * t) + e * (t * t * t);
        };
        auto width = [](float t) { return lerpf(0.0085f, 0.0235f, smoothstep(0.0f, 0.30f, t)) * lerpf(1.0f, 0.42f, smoothstep(0.35f, 1.0f, t)); };
        const int count = (int)pick(22, 11, 5), sides = (int)pick(7, 5, 4), rings = (int)pick(18, 11, 6);
        Random rng(77);
        for (int i = 0; i < count; ++i) {
            const float place = std::sqrt((i + 0.5f) / count), angle = 2.39996f * i, end = rng.range(0.80f, 1.0f), phase = rng.range(0.0f, TWO_PI);
            const float size = pick(0.40f, 0.52f, 0.72f) * rng.range(0.85f, 1.15f), tone = rng.range(0.50f, 0.85f);
            lock(sides, rings, [&](float t) {
                    t *= end;
                    const float r = width(t) * place * (1.0f - 0.45f * size) * (1.0f + 0.25f * t * t), turn = angle + 0.5f * t;
                    const float wave = 0.0016f * t * std::sin(9.0f * t + phase);
                    return middle(t) + vec3(r * std::cos(turn) + wave, 0.35f * r * std::sin(turn), r * std::sin(turn) + wave);
                 }, [&](float t) { return width(t * end) * size * std::sqrt(maxf(0.0f, 1.0f - std::pow(t, 5.0f))) + 0.0002f; },
                 [&](float t) { return middle(t * end); }, (float)i, tone, weigh);
        }
        // elastic band
        const vec3 axis = normalize(middle(0.06f) - middle(0.0f)), e1(1, 0, 0), e2 = cross(axis, e1), center = middle(0.03f);
        sheet((int)pick(20, 12, 7), (int)pick(8, 6, 4), [&](float u, float v) {
            const vec3 out = e1 * std::cos(TWO_PI * u) + e2 * std::sin(TWO_PI * u);
            return center + out * (0.0125f + 0.0045f * std::cos(TWO_PI * v)) - axis * (0.0060f * std::sin(TWO_PI * v));
        }, cloth(mix(st.bottomColor, st.shirt, 0.5f)), weigh);
    }

    // Bun: hair wound up in a spiral
    template <class Weigh> void bun(const Weigh& weigh) {
        const vec3 axis = normalize(tiePoint() - vec3(0.0f, 0.152f, 0.012f)), e1(1, 0, 0), e2 = cross(axis, e1), base = tiePoint() - axis * 0.004f;
        const int count = (int)pick(5, 3, 1);
        for (int i = 0; i < count; ++i) {
            const float shift = count > 1 ? (float)i / count : 0.0f, spread = count > 1 ? 0.0060f : 0.0f;
            lock((int)pick(8, 6, 5), (int)pick(44, 26, 14), [&](float t) {
                    const float a = TWO_PI * 2.1f * t, r = lerpf(0.0270f, 0.0035f, t * t), twist = TWO_PI * (shift + 1.5f * t);
                    return base + (e1 * std::cos(a) + e2 * std::sin(a)) * (r + spread * std::cos(twist)) + axis * (0.034f * t + 0.004f + spread * std::sin(twist));
                 }, [&](float t) { return (count > 1 ? 0.0092f : 0.0150f) * std::sqrt(maxf(0.0f, 1.0f - std::pow(t, 9.0f))) + 0.0002f; },
                 [&](float t) { return base + axis * (0.034f * t); }, (float)i, 0.55f + 0.08f * i, weigh);
        }
    }

    void headPart() {
        // children have a larger head in relation to the body
        const mat4 place = translate(0.0f, NECK_Y, 0.0f) * scale(st.child ? CHILD_HEAD_SIZE : HEAD_SIZE);
        const size_t firstVertex = o.mesh.vertices.size();
        earX = 0.0f;
        earX = sideOfHead(0.1080f, 0.0120f) - 0.0005f;
        makeEyeOutline();
        auto headWeights = [&](const vec3& p) {
            float chest = p.z > 0.0f ? smoothstep(0.02f, -0.12f, p.y) : 0.0f;       // long hair rests on the back
            return weights(HEAD, 1.0f - chest, CHEST, chest);
        };
        auto faceWeights = [&](const vec3& p) {
            float corner = cornerShare(p), jaw = jawShare(p) * (1.0f - corner);
            return weights(HEAD, 1.0f - corner - jaw, JAW, jaw, MOUTH_CORNERS, corner);
        };
        auto d = [&](const vec3& p) {
            float f = lod == 0 ? skinAroundEyes(p) : face(p);
            if (lod == 0 && p.z < -0.05f) f = maxf(f, -maxf(eyeDistance(vec3(std::fabs(p.x), p.y, p.z)) - 0.0051f, p.z + 0.050f));     // place for eyelids()
            return maxf(f, 0.004f - p.y - 0.5f * maxf(0.0f, -p.z));
        };
        if (lod == 0) {
            Axis X(-0.095f), Y(-0.015f), Z(-0.125f);
            X.to(-0.054f, 0.0072f).to(-0.012f, 0.0020f).to(0.012f, 0.0020f).to(0.054f, 0.0020f).to(0.095f, 0.0072f);
            Y.to(0.038f, 0.0080f).to(0.066f, 0.0017f).to(0.094f, 0.0034f).to(0.108f, 0.0026f).to(0.131f, 0.0016f).to(0.160f, 0.0050f).to(0.245f, 0.0110f);
            Z.to(-0.060f, 0.0026f).to(-0.040f, 0.0045f).to(0.0f, 0.0095f).to(0.115f, 0.0140f);
            part(X, Y, Z, d, [&](const vec3& p) { return facePaint(p); }, faceWeights);
            // the cut for the eyelids must not show in the shading of the skin next to it
            for (size_t i = firstVertex; i < o.mesh.vertices.size(); ++i) {
                Vertex& v = o.mesh.vertices[i];
                if (v.position.z < -0.05f && eyeDistance(vec3(std::fabs(v.position.x), v.position.y, v.position.z)) < 0.0100f) v.normal = skinNormal(v.position);
            }
        } else {
            float s = pick(0, 0.0140f, 0.028f), fine = pick(0, 0.0088f, 0.024f);
            part(Axis(-0.10f).to(0.10f, fine), Axis(-0.015f).to(0.15f, fine).to(0.25f, s), Axis(-0.13f).to(-0.05f, s).to(0.12f, s * 1.3f), d,
                 [&](const vec3& p) { return facePaint(p); }, faceWeights);
        }
        if (lod == 0) {
            eyelids();
            if (st.hair != PersonStyle::Long) ears(headWeights);
        }
        float s = pick(0.0088f, 0.0160f, 0.028f);
        bool longHair = st.hair == PersonStyle::Long;
        auto h = [&](const vec3& p) { return st.cap ? maxf(hairShape(p), p.y - 0.175f) : hairShape(p); };
        const size_t hairVertex = o.mesh.vertices.size(), hairIndex = o.mesh.indices.size();
        part(Axis(-0.13f).to(0.13f, s), Axis(longHair ? -0.17f : 0.02f).to(0.28f, s * (longHair ? 1.3f : 1.0f)), Axis(-0.14f).to(0.20f, s), h,
             [&](const vec3& p) {
                 Material m = hair;
                 hairShape(p);
                 if (lod == 0) m.color = mix(m.color, mix(st.skin * 0.80f, st.hairColor, 0.35f), 0.75f * smoothstep(0.009f, 0.0f, hairLine));
                 return m;
             }, headWeights);
        strands(hairVertex, hairIndex);
        if (st.hair == PersonStyle::Ponytail) ponytail(headWeights);
        if (st.hair == PersonStyle::Bun) bun(headWeights);
        if (st.cap) capPart(headWeights, s);
        if (lod < 3) eyes();
        if (lod < 3) eyebrows();
        if (lod < 2) mouthInside();
        if (st.glasses && lod < 2) glasses();

        for (size_t i = firstVertex; i < o.mesh.vertices.size(); ++i) o.mesh.vertices[i].position = transformPoint(place, o.mesh.vertices[i].position);
    }

    template <class Weigh>
    void capPart(const Weigh& weigh, float s) {
        const bool wool = st.warm;
        Material fabric = wool ? cloth(woolColor(), (float)PersonStyle::Knit) : cloth(mix(st.shirt, st.bottomColor, 0.65f));
        auto hem = [](float z) { return 0.158f - 0.10f * z; };         // height of the rim
        auto d = [&](const vec3& p) {
            float dome = ellipsoid(p, vec3(0, 0.158f, 0.010f), vec3(0.0880f, 0.089f, 0.1060f));
            dome = maxf(dome, 0.158f - 0.10f * p.z - p.y);
            float seam = 0.0010f * std::sin(6.0f * std::atan2(p.z - 0.01f, p.x));
            if (wool) {                                                 // knitted ribs and a bobble
                const float a = std::atan2(p.z - 0.01f, p.x);
                return smoothUnion(dome + 0.0012f * std::sin(26.0f * a) - 0.003f, sphere(p, vec3(0, 0.2620f, 0.014f), 0.0230f) + 0.0022f * noise3(p * 240.0f), 0.004f);
            }
            return smoothUnion(dome + seam, sphere(p, vec3(0, 0.2465f, 0.010f), 0.0055f), 0.003f);     // button on top
        };
        const size_t first = o.mesh.vertices.size();
        part(Axis(-0.10f).to(0.10f, s), Axis(0.11f).to(wool ? 0.295f : 0.265f, s * 0.8f), Axis(-0.18f).to(0.13f, s), d,
             [&](const vec3& p) { Material m = fabric; if (wool && p.y > 0.2475f) m.color = mix(woolColor(), rgb(244, 240, 232), 0.85f); return m; }, weigh);
        straightenHem(first, 0.75f * s, [&](const vec3& p) { return vec3(0.0f, 0.158f - 0.10f * p.z - p.y, 0.0f); }, [](const vec3&) { return 9.0f; });
        for (size_t i = first; i < o.mesh.vertices.size(); ++i) {      // rounded at the rim as well
            Vertex& v = o.mesh.vertices[i];
            if (std::fabs(0.158f - 0.10f * v.position.z - v.position.y) < 0.001f && v.position.x * v.position.x + sqr(v.position.z - 0.01f) > 0.005f)
                v.normal = normalize(vec3(v.position.x, 0.0f, v.position.z - 0.010f));
        }
        // band along the rim: one smooth strip that covers the hair and the end of the grid
        Material band = fabric;
        band.color = wool ? mix(woolColor(), rgb(244, 240, 232), 0.55f) : fabric.color * 0.90f;
        const float broad = wool ? 0.036f : 0.0165f, out = wool ? 0.075f : 0.040f;
        for (int k = 0; k < 2; ++k)                                    // outside, inside
            sheet((int)pick(56, 28, 14), 4, [&](float u, float v) {
                const float a = TWO_PI * (k ? u : 1.0f - u), z = 0.010f - 0.1060f * std::cos(a), y = hem(z) - (wool ? 0.012f : 0.0045f) + broad * v;
                const float high = clampf((y - 0.158f) / 0.089f, -0.5f, 0.9f), r = std::sqrt(1.0f - high * high) + (k ? -0.010f : (v > 0.9f ? -0.010f : out));
                return vec3(0.0880f * r * std::sin(a), y, 0.010f - 0.1060f * r * std::cos(a));
            }, band, weigh);
        if (wool) return;
        // peak: a curved plate in front of the forehead, upper and lower side
        Material below = fabric;
        below.color = fabric.color * 0.75f;
        for (int k = 0; k < 2; ++k)
            sheet((int)pick(22, 12, 6), (int)pick(6, 3, 2), [&](float u, float v) {
                float a = radians(72.0f) * (2.0f * (k ? 1.0f - u : u) - 1.0f), out = 0.074f * std::pow(maxf(0.0f, std::cos(1.25f * a)), 0.7f) * v;
                vec3 p(0.0865f * std::sin(a), 0.0f, 0.010f - 0.1045f * std::cos(a));
                p += vec3(0.20f * std::sin(a), 0.0f, -1.0f) * out;
                // begins under the band of the cap and gets its curve towards the front
                p.y = hem(p.z) + 0.0050f - 0.26f * out - 2.1f * p.x * p.x * smoothstep(0.0f, 0.035f, out) - (k ? 0.0030f * (1.0f - v) + 0.0004f : 0.0f);
                return p;
            }, k ? below : fabric, weigh);
    }

    // Outline of the eye opening: points on the almond and directions away from it. At the two
    // corners the direction turns while the point stays, so strips around the eye get round ends.
    struct Outline { float x, y, nx, ny; };
    std::vector<Outline> outline;
    void makeEyeOutline() {
        const int ARC = 22, FAN = 5;
        const float w = EYE_WIDTH;
        outline.clear();
        for (int half = 0; half < 2; ++half) {                       // upper edge from the temple to the nose, lower edge back
            const float s = half ? -1.0f : 1.0f, high = half ? eyeLow() : eyeUp(), R = (w * w + high * high) / (2.0f * high), most = std::asin(w / R);
            for (int i = 0; i <= ARC; ++i) {
                const float a = most * (1.0f - 2.0f * i / ARC);
                Outline p = {s * R * std::sin(a), s * (R * std::cos(a) - R + high), s * std::sin(a), s * std::cos(a)};
                outline.push_back(p);
            }
            const float begin = 0.5f * PI + most, end = PI + 0.5f * PI - std::asin(w / ((w * w + sqr(half ? eyeUp() : eyeLow())) / (2.0f * (half ? eyeUp() : eyeLow()))));
            for (int i = 1; i < FAN; ++i) {
                const float a = lerpf(begin, end, (float)i / FAN);
                Outline p = {-s * w, 0.0f, s * std::cos(a), s * std::sin(a)};
                outline.push_back(p);
            }
        }
        for (size_t i = 0; i < outline.size(); ++i) outline[i].y += eyeTilt() * outline[i].x;
    }
    float eyeDistance(const vec3& q) const {
        const float x = q.x - EYE_X, y = q.y - EYE_Y;
        if (std::fabs(x) > 0.032f || std::fabs(y) > 0.024f) return 0.02f;
        float best = 1.0f;
        for (size_t i = 0; i < outline.size(); ++i) {
            const Outline &a = outline[i], &b = outline[(i + 1) % outline.size()];
            const float dx = b.x - a.x, dy = b.y - a.y, t = saturate(((x - a.x) * dx + (y - a.y) * dy) / maxf(dx * dx + dy * dy, 1e-12f));
            best = minf(best, sqr(x - a.x - t * dx) + sqr(y - a.y - t * dy));
        }
        return eyeOpening(q) < 0.0f ? -std::sqrt(best) : std::sqrt(best);
    }

    // The face with closed eyes: next to the opening the skin lies on the eyeball like a thin lid.
    float skinAroundEyes(const vec3& p) const {
        float f = face(p);
        if (p.z > -0.045f || p.z < -0.11f) return f;
        const vec3 q(std::fabs(p.x), p.y, p.z);
        const float shell = sphere(q, vec3(EYE_X, EYE_Y, EYE_Z), EYE_RADIUS + 0.0019f);
        f = smoothUnion(f, shell, 0.007f);
        return smoothCut(f, maxf(eyeOpening(q) - 0.0020f, -shell), 0.0060f);
    }
    vec3 onSkin(float x, float y) const {                            // from the front onto the face
        vec3 p(x, y, -0.118f);
        for (int step = 0; step < 48; ++step) p.z += 0.8f * maxf(0.0f, skinAroundEyes(p));
        return p;
    }
    vec3 skinNormal(const vec3& p) const {
        const float h = 0.0008f;
        return normalize(vec3(skinAroundEyes(p + vec3(h, 0, 0)) - skinAroundEyes(p - vec3(h, 0, 0)), skinAroundEyes(p + vec3(0, h, 0)) - skinAroundEyes(p - vec3(0, h, 0)),
                              skinAroundEyes(p + vec3(0, 0, h)) - skinAroundEyes(p - vec3(0, 0, h))));
    }
    void triangleTowards(unsigned int a, unsigned int b, unsigned int c, const vec3& n) {      // front side = the side of n
        const vec3 A = o.mesh.vertices[a].position, B = o.mesh.vertices[b].position, C = o.mesh.vertices[c].position;
        if (dot(cross(B - A, C - A), n) >= 0.0f) o.mesh.addTriangle(a, b, c); else o.mesh.addTriangle(a, c, b);
    }

    // The upper edge of the opening follows the movable lid when the eye closes. share = how much.
    // A lid is never quite up (Crowd::bringToLife: blink >= 0.1), so the edge is modelled a bit higher.
    BoneWeights lidWeights(vec3& p, const vec3& center, float share) const {
        p = center + transformVector(rotateX(0.08f * share), p - center);
        return weights(HEAD, 1.0f - share, EYELIDS, share);
    }

    // Eyelids: rings around the opening. From the eyeball over the moist edge and the line of the
    // lashes onto the skin, with the fold of the upper lid. Rings with two colours appear twice.
    void eyelids() {
        const int ROWS = 11, N = (int)outline.size();
        const bool old = st.hair == PersonStyle::Thin;
        const vec3 lash = mix(rgb(38, 26, 22), st.skin * 0.45f, st.female ? 0.0f : 0.35f), moist = st.skin * vec3(0.96f, 0.79f, 0.76f);
        for (int side = -1; side <= 1; side += 2) {
            const unsigned int base = (unsigned int)o.mesh.vertices.size();
            const vec3 center(side * EYE_X, EYE_Y, EYE_Z);
            for (int i = 0; i < N; ++i) {
                const Outline& at = outline[i];
                const float upper = smoothstep(-0.15f, 0.35f, at.ny), outer = saturate(0.5f + 0.5f * at.x / EYE_WIDTH), fold = smoothstep(0.25f, 0.80f, at.ny);
                const float line = lerpf(0.0005f, (st.female ? 0.0013f + 0.0008f * outer : 0.0008f), upper);
                const float away[ROWS] = {-0.0004f, 0.0f, 0.0f, line, line, 0.0024f, 0.0034f, 0.0041f, 0.0050f, 0.0072f, 0.0100f};
                const float lift[ROWS] = {0, 0, 0, 0.0001f, 0.0001f, 0.0003f, 0.0003f - 0.0002f * fold, 0.0001f - 0.0008f * fold, 0.0002f + (old ? 0.0009f : 0.0005f) * fold, 0.0003f, -0.0003f};
                const float follows[ROWS] = {0.95f, 0.95f, 0.95f, 0.95f, 0.95f, 0.85f, 0.55f, 0.35f, 0.18f, 0.04f, 0.0f}, moves = upper * std::pow(maxf(0.0f, 1.0f - sqr(at.x / EYE_WIDTH)), 0.6f);
                for (int k = 0; k < ROWS; ++k) {
                    const float x = EYE_X + at.x + at.nx * away[k], y = EYE_Y + at.y + at.ny * away[k];
                    vec3 p(side * x, y, 0.0f), n;
                    Material m = skin;
                    if (k < 3) {
                        const float r = EYE_RADIUS + (k == 0 ? -0.0006f : 0.0012f);
                        p.z = EYE_Z - std::sqrt(maxf(1e-8f, r * r - sqr(x - EYE_X) - sqr(y - EYE_Y)));
                        n = normalize(vec3(-side * at.nx * 0.6f, -at.ny * 0.6f, -1.0f));
                        m.color = k < 2 ? moist : mix(moist, lash, 0.25f + 0.75f * upper);
                        m.ks += k < 2 ? 0.25f : 0.0f;
                    } else {
                        p = onSkin(side * x, y);
                        n = skinNormal(p);
                        p += n * lift[k];
                        if (k == 6) n = normalize(n + vec3(0.0f, 0.45f * fold, 0.0f));         // the lid turns into the fold ...
                        if (k == 8) n = normalize(n - vec3(0.0f, 0.55f * fold, 0.0f));         // ... and the skin above hangs over it
                        m = facePaint(p);
                        if (k == 3) m.color = mix(moist, lash, 0.15f + 0.85f * upper);
                        if (k == 7) m.color = mix(m.color, st.skin * vec3(0.62f, 0.46f, 0.43f), 0.75f * fold);
                    }
                    const BoneWeights w = lidWeights(p, center, follows[k] * moves);
                    o.mesh.addVertex(p, n, m, p);
                    o.weights.push_back(w);
                }
            }
            for (int i = 0; i < N; ++i)
                for (int k = 0; k + 1 < ROWS; ++k) {
                    if (k == 1 || k == 3) continue;                  // the same place twice
                    const unsigned int a = base + i * ROWS + k, b = base + (i + 1) % N * ROWS + k;
                    const vec3 n = k == 0 ? vec3(-side * outline[i].nx, -outline[i].ny, -0.5f) : o.mesh.vertices[a].normal;
                    triangleTowards(a, b, b + 1, n);
                    triangleTowards(a, b + 1, a + 1, n);
                }
            if (!st.female) continue;
            // upper lashes: fine bent hairs, longer towards the temple
            Material hairs = skin;
            hairs.color = rgb(30, 21, 18);
            hairs.ks = 0.05f;
            for (int i = 0; i < 17; ++i) {
                const Outline& at = outline[1 + i];
                const float outer = saturate(0.5f + 0.5f * at.x / EYE_WIDTH), reach = lerpf(0.0026f, 0.0058f, outer);
                const float r = EYE_RADIUS + 0.0014f;
                const vec3 from(center.x + side * at.x, center.y + at.y, center.z - std::sqrt(r * r - at.x * at.x - at.y * at.y));
                const vec3 way = normalize(vec3(side * (at.nx * 0.5f + 0.35f * (outer - 0.3f)), 0.10f, -1.0f)), bend(0.0f, 0.9f, 0.1f);
                const unsigned int first = (unsigned int)o.mesh.vertices.size();
                for (int k = 0; k < 4; ++k) {
                    const float t = k / 3.0f, half = 0.00030f * (1.0f - 0.85f * t);
                    const vec3 p = from + (way * t + bend * (0.55f * t * t)) * reach;
                    for (int e = -1; e <= 1; e += 2) {
                        vec3 q = p + vec3(e * half, 0, 0);
                        o.weights.push_back(lidWeights(q, center, 0.95f * std::pow(maxf(0.0f, 1.0f - sqr(at.x / EYE_WIDTH)), 0.6f)));
                        o.mesh.addVertex(q, vec3(0, 0.5f, -1), hairs, p);
                    }
                }
                for (unsigned int k = first; k < first + 6; k += 2)
                    for (int face = 0; face < 2; ++face) {           // visible from both sides
                        o.mesh.addTriangle(k, k + 1 + face, k + 2 - face);
                        o.mesh.addTriangle(k + 1, k + 2 + (face ? 0 : 1), k + 2 + (face ? 1 : 0));
                    }
            }
        }
    }

    void eyes() {
        static const vec3 IRIS[5] = {rgb(98, 64, 40), rgb(80, 50, 33), rgb(92, 122, 146), rgb(104, 114, 78), rgb(112, 80, 48)};
        const vec3 iris = IRIS[st.skin.x > 0.85f ? 2 + (int)(st.hairColor.x * 97.0f) % 3 : (int)(st.shirt.y * 97.0f) % 2];
        // rings around the line of sight; colours change at double rings, so the borders are sharp
        const int RINGS = 14;
        const vec3 white = rgb(222, 217, 211);
        const float ring[RINGS] = {0.0f, 0.125f, 0.135f, 0.19f, 0.26f, 0.325f, 0.358f, 0.385f, 0.52f, 0.70f, 0.90f, 1.15f, 1.45f, 1.80f};
        const vec3 color[RINGS] = {vec3(0.015f), vec3(0.015f), iris * 0.75f, iris * 1.18f, iris * 1.05f, iris * 0.72f, iris * 0.34f, white * 0.90f, white, white, rgb(218, 204, 197), rgb(212, 180, 172), rgb(205, 165, 156), rgb(205, 165, 156)};
        const int N = lod == 0 ? 48 : (lod == 1 ? 12 : 7);
        for (int side = 0; side < 2; ++side) {
            const float s = side == 0 ? -1.0f : 1.0f;
            const vec3 center(s * EYE_X, EYE_Y, EYE_Z);
            MeshBuilder b;
            for (int i = 0; i < RINGS; ++i)
                for (int k = 0; k <= N; ++k) {
                    float a = TWO_PI * k / N;
                    vec3 n(std::sin(ring[i]) * std::cos(a), std::sin(ring[i]) * std::sin(a), -std::cos(ring[i]));
                    float shade = 1.0f - 0.38f * smoothstep(0.02f, 0.34f, n.y);       // the lid throws a shadow
                    if (lod == 0 && i >= 2 && i <= 5) {                               // fibres of the iris
                        const float f = std::sin(k % N * 12.9898f + i / 4 * 1.7f) * 43758.5453f;
                        shade *= 0.84f + 0.34f * (f - std::floor(f));
                    }
                    b.addVertex(center + n * EYE_RADIUS, n, Material(color[i] * shade, 0.50f, 0.62f, 0.22f, 110.0f));
                }
            for (int i = 0; i + 1 < RINGS; ++i)
                for (int k = 0; k < N; ++k) {
                    unsigned int v0 = i * (N + 1) + k, v1 = v0 + N + 1;
                    b.addTriangle(v0, v0 + 1, v1 + 1);
                    b.addTriangle(v0, v1 + 1, v1);
                }
            attach(b, mat4(), EYE_L + side);

            // reflection of the sky: always at the same place, whatever the eye looks at
            if (lod < 2) {
                MeshBuilder spot;
                const vec3 n = normalize(vec3(-0.13f, 0.155f, -1.0f)), u = normalize(cross(n, vec3(0, 1, 0))), v = cross(u, n);
                Material bright(vec3(1.0f), 0.8f, 0.4f, 0.0f, 1.0f, 0.30f);
                spot.addVertex(center + n * (EYE_RADIUS + 0.0003f), n, bright);
                for (int k = 0; k <= 12; ++k) {
                    float a = TWO_PI * k / 12;
                    spot.addVertex(center + normalize(n + (u * std::cos(a) + v * std::sin(a)) * 0.052f) * (EYE_RADIUS + 0.0003f), n, bright);
                    if (k > 0) spot.addTriangle(0, k, k + 1);
                }
                attach(spot, mat4(), HEAD);
            }
            if (lod == 0) {                                          // the small pink corner next to the nose
                MeshBuilder corner;
                const vec3 way = normalize(vec3(-s * (EYE_WIDTH - 0.0022f), -eyeTilt() * EYE_WIDTH, -std::sqrt(sqr(EYE_RADIUS) - sqr(EYE_WIDTH - 0.0022f))));
                Material pink = skin;
                pink.color = st.skin * vec3(0.95f, 0.73f, 0.70f);
                pink.ks += 0.25f;
                corner.addSphere(translate(center + way * (EYE_RADIUS - 0.0004f)) * scale(0.0040f, 0.0030f, 0.0030f), pink, 10, 8);
                attach(corner, mat4(), HEAD);
            }

            // movable upper lid: a piece of a sphere just above the eyeball, dark at the lashes
            MeshBuilder lid;
            const int NU = lod == 0 ? 18 : 8, NV = lod == 0 ? 10 : 4;
            const float open = std::asin(eyeUp() / EYE_RADIUS) + 0.105f;
            for (int i = 0; i <= NV; ++i)
                for (int k = 0; k <= NU; ++k) {
                    float e = i == 0 ? open : (i == 1 ? open + 0.06f : lerpf(open + 0.06f, 2.35f, (float)(i - 1) / (NV - 1))), a = lerpf(-1.35f, 1.35f, (float)k / NU);
                    vec3 n(std::sin(a), std::cos(a) * std::sin(e), -std::cos(a) * std::cos(e));
                    Material m = skin;
                    m.color = i == 0 ? rgb(40, 27, 23) : st.skin * vec3(0.90f, 0.82f, 0.80f);
                    lid.addVertex(center + n * (EYE_RADIUS + (lod == 0 ? 0.0006f : 0.0016f)), n, m);
                }
            for (int i = 0; i < NV; ++i)
                for (int k = 0; k < NU; ++k) {
                    unsigned int v0 = i * (NU + 1) + k, v1 = v0 + NU + 1;
                    lid.addTriangle(v0, v0 + 1, v1 + 1);
                    lid.addTriangle(v0, v1 + 1, v1);
                }
            attach(lid, mat4(), EYELIDS);
        }
    }

    // Inside of the mouth: a strip in front of the skin between the lips. While the lips are
    // closed only its dark line is visible; the lower jaw pulls it open and shows teeth and tongue.
    void mouthInside() {
        const int N = lod == 0 ? 28 : 14, ROWS = 7;
        // height at rest, share of the lower jaw, colour
        const float height[ROWS] = {1.0f, 0.4f, 0.4f, 0.0f, -0.4f, -0.4f, -1.0f}, share[ROWS] = {0.0f, 0.02f, 0.36f, 0.42f, 0.72f, 0.98f, 1.0f};
        const vec3 dark = st.skin * vec3(0.36f, 0.17f, 0.16f), inside = rgb(66, 24, 24), teeth = rgb(226, 220, 208), tongue = rgb(168, 84, 80);
        const float width = mouthWidth() + 0.0008f;
        unsigned int base = (unsigned int)o.mesh.vertices.size();
        for (int band = 0; band < ROWS - 1; ++band)                  // every band has its own colour
            for (int i = 0; i <= N; ++i)
                for (int k = 0; k < 2; ++k) {
                    const int row = band + k;
                    float u = 2.0f * i / N - 1.0f, x = u * width, half = 0.0010f * (1.0f - 0.6f * sqr(sqr(u)));
                    vec3 p(x, smile(x) + height[row] * half, -0.125f);
                    for (int step = 0; step < 24; ++step) p.z += 0.9f * maxf(0.0f, face(p));
                    p.z -= lod == 0 ? 0.0005f : 0.0016f;
                    Material m = skin;
                    m.ks = 0.0f;
                    m.color = band == 0 || band == 5 ? dark : (band == 1 ? teeth * (1.0f - 0.55f * sqr(u)) : (band == 4 ? tongue : inside));
                    o.mesh.addVertex(p, vec3(0.0f, 0.0f, -1.0f), m, p);
                    float corner = cornerShare(p), jaw = share[row] * (1.0f - sqr(saturate(std::fabs(x) / (mouthWidth() + 0.0005f)))) * (1.0f - corner);
                    o.weights.push_back(weights(HEAD, 1.0f - corner - jaw, JAW, jaw, MOUTH_CORNERS, corner));
                }
        for (int band = 0; band < ROWS - 1; ++band)
            for (int i = 0; i < N; ++i) {
                unsigned int a = base + (band * (N + 1) + i) * 2;
                o.mesh.addTriangle(a, a + 2, a + 3);
                o.mesh.addTriangle(a, a + 3, a + 1);
            }
    }

    // Eyebrows: a soft shade on the skin and many short hairs that lie on it; they can move up
    void eyebrows() {
        const vec3 color = mix(st.hairColor, rgb(70, 52, 40), st.hairColor.x > 0.5f ? 0.35f : 0.0f);
        const float thick = (st.female ? 0.0024f : 0.0036f) * (1.0f + 0.25f * st.feature(11)) * (st.child ? 0.8f : 1.0f);
        const bool near = lod == 0;
        for (int side = -1; side <= 1; side += 2) {
            // u = 0 next to the nose .. 1 at the temple, across = -1 .. 1
            auto at = [&](float u, float across, float lift, vec3& n) {
                const float half = thick * (1.0f - 0.72f * u * u) * (0.50f + 0.50f * saturate(u * 5.0f));
                const float x = side * lerpf(0.0140f, 0.0510f, u), y = EYE_Y + 0.0190f + 0.0015f * fem + (0.0044f + 0.0012f * st.feature(12)) * std::sin(u * 2.6f) - 0.0040f * u + across * half;
                const vec3 p = onSkin(x, y);
                n = skinNormal(p);
                return p + n * lift;
            };
            const int NU = near ? 16 : 7, NV = 4;
            unsigned int base = (unsigned int)o.mesh.vertices.size();
            for (int i = 0; i <= NU; ++i)
                for (int k = 0; k <= NV; ++k) {
                    vec3 n;
                    const float u = (float)i / NU, across = 2.0f * k / NV - 1.0f, edge = (1.0f - sqr(across)) * smoothstep(0.0f, 0.10f, u) * smoothstep(1.0f, 0.85f, u);
                    const vec3 p = at(u, across, near ? 0.0002f : lerpf(0.0006f, 0.0016f, edge), n);
                    Material m = skin;
                    m.color = mix(st.skin, color, near ? 0.60f * edge : 0.45f + 0.50f * edge);
                    o.mesh.addVertex(p, n, m, p);
                    o.weights.push_back(weights(EYEBROWS, 1.0f));
                }
            for (int i = 0; i < NU; ++i)
                for (int k = 0; k < NV; ++k) {
                    const unsigned int a = base + i * (NV + 1) + k, b = a + NV + 1;
                    triangleTowards(a, b, b + 1, o.mesh.vertices[a].normal);
                    triangleTowards(a, b + 1, a + 1, o.mesh.vertices[a].normal);
                }
            if (!near) continue;
            const int HAIRS = 84;
            for (int i = 0; i < HAIRS; ++i) {
                const float f = std::sin(i * 78.233f + 1.3f) * 43758.5453f, rnd = f - std::floor(f), u = (i + 0.5f * rnd) / HAIRS * 0.93f;
                const float row = 2.0f * ((i * 5) % 8 + rnd) / 8.0f - 1.0f;                     // spread over the width
                const float up = lerpf(0.9f, -0.35f, smoothstep(0.0f, 0.55f, u)) - 0.5f * row * smoothstep(0.3f, 0.8f, u), width = 0.00034f + 0.00012f * rnd;
                Material m = skin;
                m.color = color * (0.72f + 0.45f * rnd);
                m.ks = 0.08f;
                const unsigned int first = (unsigned int)o.mesh.vertices.size();
                for (int k = 0; k < 3; ++k) {
                    vec3 n;
                    const float t = 0.5f * k;
                    const vec3 p = at(u + 0.125f * t * (0.55f + 0.45f * smoothstep(0.0f, 0.3f, u)), clampf(0.80f * row + up * t, -1.15f, 1.15f), 0.00035f + 0.0005f * t, n);
                    for (int e = -1; e <= 1; e += 2) {
                        o.mesh.addVertex(p + vec3(0.25f * side * -e, e, 0.0f) * (width * (1.0f - 0.80f * t)), n, m, p);
                        o.weights.push_back(weights(EYEBROWS, 1.0f));
                    }
                }
                for (unsigned int k = first; k < first + 4; k += 2) {
                    triangleTowards(k, k + 1, k + 3, o.mesh.vertices[k].normal);
                    triangleTowards(k, k + 3, k + 2, o.mesh.vertices[k].normal);
                }
            }
        }
    }

    void glasses() {
        MeshBuilder b;
        Material frame = Materials::plastic(rgb(38, 34, 36));
        const float r = 0.0013f, temple = maxf(sideOfHead(0.1235f, -0.050f), 0.060f) + 0.0022f, top = maxf(sideOfHead(0.1265f, -0.010f), earX) + 0.0022f;
        for (int side = -1; side <= 1; side += 2) {
            b.addTorus(translate(side * 0.0340f, 0.1175f, -0.0935f) * rotateY(side * -0.16f) * rotateX(PI * 0.5f) * scale(1.0f, 1.0f, 0.86f), frame, 0.0245f, 0.0015f, 40, 8);
            // the arm: hinge, along the temple, over the ear and down behind it
            const vec3 way[] = {vec3(side * 0.0575f, 0.1220f, -0.0895f), vec3(side * minf(temple, 0.066f), 0.1230f, -0.0840f), vec3(side * temple, 0.1235f, -0.0500f), vec3(side * top, 0.1265f, -0.0100f),
                                vec3(side * (earX + 0.0030f), 0.1310f, 0.0060f), vec3(side * (earX + 0.0015f), 0.1270f, 0.0240f), vec3(side * (earX + 0.0005f), 0.1100f, 0.0330f)};
            for (int i = 0; i + 1 < 7; ++i) {
                b.addTube(way[i], way[i + 1], r, frame, 8, false);
                b.addSphere(translate(way[i + 1]) * scale(2.0f * r), frame, 8, 6);
            }
        }
        b.addTube(vec3(-0.0100f, 0.1215f, -0.0970f), vec3(0.0100f, 0.1215f, -0.0970f), r, frame, 8, false);
        attach(b, mat4(), HEAD);
    }
};
constexpr float Sculptor::COLLAR;
constexpr float Sculptor::MOUTH_Y;
constexpr float Sculptor::EYE_WIDTH;

} // namespace

void buildPersonShape(PersonShape& out, const PersonStyle& style, int detail, bool seated) {
    Sculptor(out, style, detail, seated).buildAll();
}
