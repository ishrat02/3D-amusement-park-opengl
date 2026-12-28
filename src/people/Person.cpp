#include "people/Person.h"
#include "gfx/Renderer.h"

using namespace Materials;

constexpr float PersonModel::HIP_TO_EYE;
constexpr float PersonModel::STRIDE;

namespace {
// Body proportions in metres (standing height about 1.72 m)
const float THIGH = 0.44f, SHIN = 0.44f;
const float HIP_X = 0.09f;
const float SHOULDER_X = 0.195f, SHOULDER_Y = 0.48f;
const float UPPER_ARM = 0.27f;
const float NECK_Y = 0.55f;

// One elliptical cross-section of a body part
struct Ring { float y, rx, rz, cz; };

// Smooth surface through a list of elliptical cross-sections (along Y).
void loft(MeshBuilder& b, const Ring* ring, int count, int seg, const Material& mat) {
    unsigned int base = (unsigned int)b.vertices.size();
    for (int i = 0; i < count; ++i) {
        const Ring& lo = ring[i > 0 ? i - 1 : 0];
        const Ring& hi = ring[i < count - 1 ? i + 1 : count - 1];
        float dy = hi.y - lo.y;
        for (int k = 0; k <= seg; ++k) {
            float a = TWO_PI * (float)k / (float)seg, c = std::cos(a), s = std::sin(a);
            vec3 p(ring[i].rx * c, ring[i].y, ring[i].cz + ring[i].rz * s);
            // normal = (tangent around) x (tangent along)
            vec3 around(-ring[i].rx * s, 0.0f, ring[i].rz * c);
            vec3 along((hi.rx - lo.rx) * c, dy, (hi.cz - lo.cz) + (hi.rz - lo.rz) * s);
            vec3 n = cross(along, around);
            if (dot(n, vec3(c, 0.0f, s)) < 0.0f) n = -n;
            b.addVertex(p, n, mat);
        }
    }
    for (int i = 0; i + 1 < count; ++i)
        for (int k = 0; k < seg; ++k) {
            unsigned int a0 = base + i * (seg + 1) + k, a1 = a0 + 1, b0 = a0 + seg + 1, b1 = b0 + 1;
            b.addTriangle(a0, b0, a1);
            b.addTriangle(a1, b0, b1);
        }
}

Material skinMaterial(const vec3& c) { return Material(c, 0.38f, 0.85f, 0.12f, 18.0f); }
Material hairMaterial(const vec3& c) { return Material(c, 0.35f, 0.80f, 0.05f, 10.0f); }
} // namespace

// ------------------------------------------------------------------- poses --
Pose walkPose(float phase, float amount) {
    Pose p;
    for (int side = 0; side < 2; ++side) {
        float f = phase + (side == 0 ? 0.0f : PI);          // legs move in opposite phase
        float swing = std::sin(f), forward = maxf(0.0f, std::cos(f));
        p.hip[side] = amount * (0.44f * swing + 0.04f);
        p.knee[side] = amount * (0.10f + 0.85f * forward * forward);   // the knee bends while the leg swings
        p.shoulder[side] = amount * -0.40f * swing;         // arms swing against the legs
        p.elbow[side] = 0.12f + amount * (0.28f - 0.15f * swing);
    }
    p.lean = 0.04f * amount;
    return p;
}

Pose sittingPose() {
    Pose p;
    for (int side = 0; side < 2; ++side) {
        p.hip[side] = 1.48f;
        p.knee[side] = 1.42f;
        p.shoulder[side] = 0.45f;
        p.elbow[side] = 0.85f;
    }
    p.armSpread = 0.03f;
    return p;
}

Pose armsUpPose() {
    Pose p = sittingPose();
    p.shoulder[0] = 2.75f; p.shoulder[1] = 2.90f;
    p.elbow[0] = 0.25f;    p.elbow[1] = 0.15f;
    p.armSpread = -0.10f;                                    // raised arms open to a V
    return p;
}

// --------------------------------------------------------------- hierarchy --
void PersonModel::jointMatrices(const Pose& p, mat4 out[PART_COUNT]) {
    mat4 torso = rotateX(-p.lean);
    out[TORSO] = torso;
    out[HEAD] = torso * translate(0.0f, NECK_Y, 0.0f) * rotateY(p.headYaw);
    for (int side = 0; side < 2; ++side) {
        float s = side == 0 ? -1.0f : 1.0f;
        mat4 shoulder = torso * translate(s * SHOULDER_X, SHOULDER_Y, 0.0f)
                      * rotateZ(s * p.armSpread) * rotateX(p.shoulder[side]);
        mat4 elbow = shoulder * translate(0.0f, -UPPER_ARM, 0.0f) * rotateX(p.elbow[side]);
        mat4 hip = translate(s * HIP_X, 0.0f, 0.0f) * rotateX(p.hip[side]);
        mat4 knee = hip * translate(0.0f, -THIGH, 0.0f) * rotateX(-p.knee[side]);
        out[UPPER_ARM_L + side] = shoulder;
        out[FOREARM_L + side] = elbow;
        out[THIGH_L + side] = hip;
        out[SHIN_L + side] = knee;
    }
}

float PersonModel::hipHeight(const Pose& p) {
    float h = 0.0f;
    for (int side = 0; side < 2; ++side)
        h = maxf(h, THIGH * std::cos(p.hip[side]) + SHIN * std::cos(p.hip[side] - p.knee[side]));
    return h;
}

// ---------------------------------------------------------------- geometry --
void PersonModel::build(const PersonStyle& st) {
    const Material skin = skinMaterial(st.skin), hair = hairMaterial(st.hair);
    const Material shirt = fabric(st.shirt), trousers = fabric(st.trousers), shoe = plastic(st.shoes);

    {   // torso: hips in trouser colour, shirt, shoulders, neck
        MeshBuilder& b = m_part[TORSO];
        const Ring hips[] = {{-0.10f, 0.03f, 0.03f, 0}, {-0.07f, 0.125f, 0.095f, 0}, {0.00f, 0.168f, 0.112f, 0}, {0.10f, 0.156f, 0.105f, 0}};
        const Ring body[] = {{0.05f, 0.170f, 0.116f, 0}, {0.16f, 0.152f, 0.105f, 0}, {0.30f, 0.170f, 0.115f, -0.005f},
                             {0.42f, 0.188f, 0.112f, 0}, {0.49f, 0.165f, 0.095f, 0.005f}, {0.535f, 0.075f, 0.065f, 0.008f}};
        const Ring neck[] = {{0.50f, 0.055f, 0.055f, 0.008f}, {0.60f, 0.050f, 0.052f, 0}};
        loft(b, hips, 4, 14, trousers);
        loft(b, body, 6, 14, shirt);
        loft(b, neck, 2, 10, skin);
    }
    {   // head: origin = top of the neck, eyes 0.12 m above it
        MeshBuilder& b = m_part[HEAD];
        b.addSphere(translate(0.0f, 0.125f, 0.0f) * scale(0.165f, 0.235f, 0.195f), skin, 14, 10);
        b.addSphere(translate(0.0f, 0.105f, -0.102f) * scale(0.028f, 0.040f, 0.035f), skin, 6, 5);      // nose
        for (int side = -1; side <= 1; side += 2) {
            b.addSphere(translate(side * 0.033f, 0.135f, -0.085f) * scale(0.024f, 0.018f, 0.018f), hairMaterial(rgb(25, 22, 20)), 6, 5);
            b.addSphere(translate(side * 0.083f, 0.120f, 0.005f) * scale(0.022f, 0.055f, 0.035f), skin, 6, 5);
        }
        b.addBox(translate(0.0f, 0.068f, -0.0865f) * scale(0.045f, 0.007f, 0.010f), skinMaterial(st.skin * vec3(0.72f, 0.5f, 0.5f)));
        if (st.hairStyle == 2) {
            b.addHemisphere(translate(0.0f, 0.165f, 0.004f) * scale(0.185f, 0.180f, 0.215f), shirt, 14, 5);
            b.addBox(translate(0.0f, 0.172f, -0.135f) * rotateX(0.12f) * scale(0.150f, 0.012f, 0.100f), shirt);
            b.addSphere(translate(0.0f, 0.125f, 0.025f) * scale(0.168f, 0.170f, 0.165f), hair, 12, 8);
        } else {
            b.addSphere(translate(0.0f, 0.160f, 0.022f) * scale(0.186f, 0.200f, 0.195f), hair, 14, 10);
            if (st.hairStyle == 1) {
                const Ring longHair[] = {{0.17f, 0.090f, 0.060f, 0.045f}, {0.05f, 0.095f, 0.050f, 0.060f},
                                         {-0.08f, 0.090f, 0.035f, 0.085f}, {-0.17f, 0.055f, 0.018f, 0.095f}};
                loft(b, longHair, 4, 12, hair);
            }
        }
    }
    for (int side = 0; side < 2; ++side) {
        float s = side == 0 ? -1.0f : 1.0f;
        {   // upper arm: sleeve
            MeshBuilder& b = m_part[UPPER_ARM_L + side];
            b.addSphere(scale(0.108f), shirt, 10, 7);
            const Ring sleeve[] = {{0.0f, 0.053f, 0.053f, 0}, {-0.15f, 0.050f, 0.050f, 0}, {-0.19f, 0.052f, 0.052f, 0}};
            const Ring arm[] = {{-0.15f, 0.040f, 0.040f, 0}, {-UPPER_ARM, 0.036f, 0.036f, 0}};
            loft(b, sleeve, 3, 10, shirt);
            loft(b, arm, 2, 8, skin);
        }
        {   // forearm + hand
            MeshBuilder& b = m_part[FOREARM_L + side];
            b.addSphere(scale(0.074f), skin, 8, 6);
            const Ring arm[] = {{0.0f, 0.036f, 0.036f, 0}, {-0.08f, 0.038f, 0.038f, 0}, {-0.24f, 0.025f, 0.027f, 0}};
            loft(b, arm, 3, 8, skin);
            b.addSphere(translate(0.0f, -0.285f, -0.004f) * scale(0.042f, 0.130f, 0.075f), skin, 8, 6);
            b.addSphere(translate(-s * 0.012f, -0.265f, -0.036f) * scale(0.024f, 0.070f, 0.026f), skin, 6, 5);   // thumb
        }
        {   // thigh
            MeshBuilder& b = m_part[THIGH_L + side];
            const Ring leg[] = {{0.04f, 0.060f, 0.075f, 0}, {-0.04f, 0.083f, 0.092f, 0}, {-0.22f, 0.072f, 0.078f, 0}, {-THIGH, 0.055f, 0.058f, 0}};
            loft(b, leg, 4, 10, trousers);
        }
        {   // shin + shoe (sole at y = -SHIN)
            MeshBuilder& b = m_part[SHIN_L + side];
            const Material lower = st.skirt ? skin : trousers;
            b.addSphere(scale(0.112f, 0.112f, 0.118f), lower, 10, 7);
            const Ring leg[] = {{0.0f, 0.054f, 0.057f, 0}, {-0.13f, 0.055f, 0.062f, 0.008f}, {-0.38f, 0.045f, 0.050f, 0}};
            loft(b, leg, 3, 10, lower);
            b.addSphere(translate(0.0f, -SHIN + 0.045f, -0.045f) * scale(0.095f, 0.090f, 0.250f), shoe, 10, 7);
            b.addBox(translate(0.0f, -SHIN + 0.010f, -0.045f) * scale(0.084f, 0.020f, 0.225f), plastic(rgb(225, 222, 215)));
        }
    }
    if (st.skirt) {
        const Ring cloth[] = {{0.12f, 0.148f, 0.100f, 0}, {0.04f, 0.164f, 0.110f, 0}, {-0.06f, 0.196f, 0.150f, 0},
                              {-0.25f, 0.225f, 0.215f, 0}, {-0.42f, 0.245f, 0.265f, 0}};
        loft(m_skirt, cloth, 5, 14, trousers);
    }

    // ---- upload: single parts + merged figures with a fixed pose ----
    for (int i = 0; i < PART_COUNT; ++i) m_partMesh[i].upload(m_part[i]);
    m_skirtMesh.upload(m_skirt);
    Pose stand = walkPose(0.0f, 0.0f);
    bake(m_standing, stand, translate(0.0f, hipHeight(stand), 0.0f), true, true);
    for (int f = 0; f < WALK_FRAMES; ++f) {
        Pose p = walkPose(TWO_PI * (float)f / (float)WALK_FRAMES, 1.0f);
        bake(m_walk[f], p, translate(0.0f, hipHeight(p), 0.0f), true, true);
    }
    for (int up = 0; up < 2; ++up)
        for (int shins = 0; shins < 2; ++shins)
            bake(m_sitting[up][shins], up ? armsUpPose() : sittingPose(), mat4(), shins != 0, false);
}

void PersonModel::bake(Mesh& mesh, const Pose& pose, const mat4& root, bool withShins, bool withSkirt) const {
    mat4 joint[PART_COUNT];
    jointMatrices(pose, joint);
    MeshBuilder b;
    for (int i = 0; i < PART_COUNT; ++i) {
        if (!withShins && (i == SHIN_L || i == SHIN_R)) continue;
        b.append(m_part[i], root * joint[i]);
    }
    if (withSkirt && !m_skirt.empty()) b.append(m_skirt, root);
    mesh.upload(b);
}

// ----------------------------------------------------------------- drawing --
void PersonModel::drawArticulated(Renderer& r, const mat4& root, const Pose& pose) const {
    mat4 joint[PART_COUNT];
    jointMatrices(pose, joint);
    mat4 hips = root * translate(0.0f, hipHeight(pose), 0.0f);
    for (int i = 0; i < PART_COUNT; ++i) r.draw(m_partMesh[i], hips * joint[i]);
    if (m_skirtMesh.valid()) r.draw(m_skirtMesh, hips);
}

void PersonModel::drawWalkFrame(Renderer& r, const mat4& root, float phase, float amount) const {
    if (amount < 0.5f) { r.draw(m_standing, root); return; }
    int f = (int)(wrapf(phase, TWO_PI) / TWO_PI * WALK_FRAMES + 0.5f) % WALK_FRAMES;
    r.draw(m_walk[f], root);
}

void PersonModel::drawSitting(Renderer& r, const mat4& root, bool armsUp, bool withShins) const {
    r.draw(m_sitting[armsUp ? 1 : 0][withShins ? 1 : 0], root);
}
