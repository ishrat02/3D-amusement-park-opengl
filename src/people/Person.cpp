#include "people/Person.h"
#include "gfx/Renderer.h"

using namespace skeleton;

constexpr float PersonModel::HIP_TO_EYE;
constexpr float PersonModel::STRIDE;

// ------------------------------------------------------------------- poses --
namespace {
// Joint angles during one walk cycle in degrees, one value every 10 %, starting when
// the heel touches the ground (typical curves from gait analysis). The foot is on the
// ground for the first 60 % and swings forward during the rest.
const float HIP_CURVE[10]   = {29, 25, 16, 5, -6, -13, -7, 13, 29, 32};
const float KNEE_CURVE[10]  = {4, 16, 13, 6, 5, 12, 38, 60, 40, 8};
const float ANKLE_CURVE[10] = {2, -5, 2, 6, 9, 5, -15, -7, 2, 4};

// Smooth periodic curve through the ten values (Catmull-Rom spline); u in turns
float gait(const float* curve, float u) {
    u = wrapf(u, 1.0f) * 10.0f;
    int i = mini((int)u, 9);
    float t = u - (float)i;
    float a = curve[(i + 9) % 10], b = curve[i], c = curve[(i + 1) % 10], d = curve[(i + 2) % 10];
    float v = b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
    return radians(v);
}
}

Pose walkPose(float phase, float amount) {
    Pose p;
    float u = phase / TWO_PI;
    for (int side = 0; side < 2; ++side) {
        float leg = u + 0.5f * side, other = leg + 0.5f;    // the legs move in opposite phase
        p.hip[side] = amount * 1.05f * gait(HIP_CURVE, leg);
        p.knee[side] = amount * gait(KNEE_CURVE, leg);
        p.ankle[side] = amount * gait(ANKLE_CURVE, leg);
        float swing = gait(HIP_CURVE, other);                // an arm goes with the opposite leg
        p.shoulder[side] = 0.03f + amount * (0.62f * swing - 0.12f);
        p.elbow[side] = 0.16f + amount * (0.16f + 0.35f * maxf(0.0f, swing));
    }
    float s = std::sin(TWO_PI * u), c = std::cos(TWO_PI * u);
    p.sway = -0.018f * amount * s;                           // the weight moves over the standing leg
    p.pelvisRoll = 0.035f * amount * s;                      // and the other hip drops a little
    p.chestRoll = -0.030f * amount * s;
    p.pelvisYaw = -0.080f * amount * c;                      // hips and shoulders turn against each other
    p.chestYaw = 0.100f * amount * c;
    p.lean = 0.035f * amount;
    p.armTurn = 0.25f;                                       // palms face the thighs, slightly backwards
    p.legSpread = 0.03f - 0.025f * amount;
    return p;
}

Pose idlePose(float time, float habit) {
    Pose p = walkPose(0.0f, 0.0f);
    float side = std::sin(habit * 7.3f) > 0.0f ? 1.0f : -1.0f;                   // standing leg
    float shift = side * smoothstep(-0.25f, 0.25f, std::sin(0.21f * time + habit) + 0.5f);
    float breath = std::sin(1.5f * time + 3.0f * habit);
    p.sway = 0.035f * shift;
    p.pelvisRoll = 0.060f * shift;
    p.chestRoll = -0.055f * shift;
    int loose = shift > 0.0f ? 0 : 1;
    p.hip[loose] = 0.20f * std::fabs(shift);
    p.knee[loose] = 0.34f * std::fabs(shift);
    p.ankle[loose] = 0.14f * std::fabs(shift);
    p.legSpread = 0.065f;
    p.lean = 0.012f + 0.010f * breath;
    p.shoulder[0] = 0.05f + 0.015f * breath;
    p.shoulder[1] = 0.02f + 0.015f * breath;
    if (std::sin(habit * 3.1f) > 0.35f) {                    // some hold something in front (bag, phone)
        int arm = side > 0.0f ? 1 : 0;
        p.shoulder[arm] = 0.38f + 0.03f * std::sin(0.8f * time + habit);
        p.elbow[arm] = 1.55f;
        p.armTurn = 0.55f;
        p.headPitch = -0.16f;
    }
    p.headYaw = 0.5f * std::sin(0.45f * time + habit) * std::sin(0.17f * time + 2.0f * habit);
    return p;
}

Pose sittingPose() {
    Pose p;
    for (int side = 0; side < 2; ++side) {
        p.hip[side] = 1.48f;
        p.knee[side] = 1.42f;
        p.shoulder[side] = 0.50f;
        p.elbow[side] = 0.92f;
    }
    p.armSpread = 0.07f;
    p.armTurn = 0.45f;
    p.legSpread = 0.05f;
    return p;
}

Pose armsUpPose() {
    Pose p = sittingPose();
    p.shoulder[0] = 2.60f; p.shoulder[1] = 2.75f;
    p.elbow[0] = 0.35f;    p.elbow[1] = 0.22f;
    p.armSpread = -0.16f;                                    // raised arms open to a V
    p.armTurn = 0.0f;
    return p;
}

// A pose consists of floats only, so two poses can be blended angle by angle.
Pose mix(const Pose& a, const Pose& b, float t) {
    static_assert(sizeof(Pose) % sizeof(float) == 0, "Pose must contain nothing but floats");
    Pose out;
    const float* pa = &a.hip[0];
    const float* pb = &b.hip[0];
    float* po = &out.hip[0];
    for (size_t i = 0; i < sizeof(Pose) / sizeof(float); ++i) po[i] = pa[i] + (pb[i] - pa[i]) * t;
    return out;
}

// --------------------------------------------------------------- hierarchy --
namespace skeleton {
void boneMatrices(const Pose& p, mat4 out[BONE_COUNT]) {
    mat4 pelvis = translate(p.sway, 0.0f, 0.0f) * rotateY(p.pelvisYaw) * rotateZ(p.pelvisRoll);
    mat4 chest = pelvis * translate(0.0f, WAIST_Y, 0.0f) * rotateY(p.chestYaw) * rotateZ(p.chestRoll) * rotateX(-p.lean)
               * translate(0.0f, -WAIST_Y, 0.0f);
    out[PELVIS] = pelvis;
    out[CHEST] = chest;
    out[HEAD] = chest * translate(0.0f, NECK_Y, 0.0f) * rotateY(p.headYaw) * rotateX(p.headPitch + 0.7f * p.lean);
    // turns the legs back so that the feet stay on the ground when the hips move sideways
    float upright = -p.pelvisRoll - p.sway / (THIGH + SHIN + ANKLE);
    for (int side = 0; side < 2; ++side) {
        float s = side == 0 ? -1.0f : 1.0f;
        mat4 shoulder = chest * translate(s * SHOULDER_X, SHOULDER_Y, 0.0f) * rotateZ(s * p.armSpread) * rotateX(p.shoulder[side]);
        out[UPPER_ARM_L + side] = shoulder;
        out[FOREARM_L + side] = shoulder * translate(0.0f, -UPPER_ARM, 0.0f) * rotateY(s * p.armTurn) * rotateX(p.elbow[side]);
        mat4 hip = pelvis * translate(s * HIP_X, 0.0f, 0.0f) * rotateY(-p.pelvisYaw) * rotateZ(upright + s * p.legSpread) * rotateX(p.hip[side]);
        mat4 knee = hip * translate(0.0f, -THIGH, 0.0f) * rotateX(-p.knee[side]);
        out[THIGH_L + side] = hip;
        out[SHIN_L + side] = knee;
        out[FOOT_L + side] = knee * translate(0.0f, -SHIN, 0.0f) * rotateX(p.ankle[side]);
    }
    out[SKIRT] = pelvis * rotateX(0.5f * (p.hip[0] + p.hip[1]));
}

void restMatrices(mat4 out[BONE_COUNT]) {
    Pose rest;
    rest.armSpread = REST_ARM;
    rest.legSpread = REST_LEG;
    boneMatrices(rest, out);
}
}

namespace {
// Rotation of a matrix without scale as a quaternion (x, y, z, w)
vec4 quaternionOf(const mat4& M) {
    float a = M.at(0, 0), b = M.at(1, 1), c = M.at(2, 2), t = a + b + c;
    vec4 q;
    if (t > 0.0f) {
        float s = 2.0f * std::sqrt(t + 1.0f);
        q = vec4((M.at(1, 2) - M.at(2, 1)) / s, (M.at(2, 0) - M.at(0, 2)) / s, (M.at(0, 1) - M.at(1, 0)) / s, 0.25f * s);
    } else if (a > b && a > c) {
        float s = 2.0f * std::sqrt(1.0f + a - b - c);
        q = vec4(0.25f * s, (M.at(1, 0) + M.at(0, 1)) / s, (M.at(2, 0) + M.at(0, 2)) / s, (M.at(1, 2) - M.at(2, 1)) / s);
    } else if (b > c) {
        float s = 2.0f * std::sqrt(1.0f + b - a - c);
        q = vec4((M.at(1, 0) + M.at(0, 1)) / s, 0.25f * s, (M.at(2, 1) + M.at(1, 2)) / s, (M.at(2, 0) - M.at(0, 2)) / s);
    } else {
        float s = 2.0f * std::sqrt(1.0f + c - a - b);
        q = vec4((M.at(2, 0) + M.at(0, 2)) / s, (M.at(2, 1) + M.at(1, 2)) / s, 0.25f * s, (M.at(0, 1) - M.at(1, 0)) / s);
    }
    return q;
}

} // namespace

// Bone transformations "modelled pose -> current pose" as dual quaternions:
//   real = rotation q,   dual = 1/2 (translation, 0) * q
void PosedBones::set(const Pose& pose) {
    static mat4 inverseRest[BONE_COUNT];
    static bool ready = false;
    if (!ready) {
        restMatrices(inverseRest);
        for (int i = 0; i < BONE_COUNT; ++i) inverseRest[i] = inverse(inverseRest[i]);
        ready = true;
    }
    mat4 now[BONE_COUNT];
    boneMatrices(pose, now);
    for (int i = 0; i < BONE_COUNT; ++i) {
        mat4 M = now[i] * inverseRest[i];
        vec4 q = quaternionOf(M);
        vec3 t = M.translation(), v = q.xyz();
        bone[2 * i] = q;
        bone[2 * i + 1] = vec4((t * q.w + cross(t, v)) * 0.5f, -0.5f * dot(t, v));
    }
    // the lowest point of both shoes touches the ground
    float lowest = 0.0f;
    for (int side = 0; side < 2; ++side) {
        const mat4& foot = now[FOOT_L + side];
        lowest = minf(lowest, transformPoint(foot, vec3(0.0f, -ANKLE, 0.055f)).y);      // heel
        lowest = minf(lowest, transformPoint(foot, vec3(0.0f, -ANKLE, -0.115f)).y);     // ball of the foot
    }
    hipHeight = -lowest;
}

// ------------------------------------------------------------ mesh, drawing --
void PersonModel::sculpt(const PersonStyle& style, PersonShape shape[DETAIL_LEVELS]) {
    for (int i = 0; i < DETAIL_LEVELS; ++i) buildPersonShape(shape[i], style, i);
}

void PersonModel::upload(const PersonShape shape[DETAIL_LEVELS]) {
    for (int i = 0; i < DETAIL_LEVELS; ++i) {
        m_mesh[i].upload(shape[i].mesh);
        m_mesh[i].uploadBones(shape[i].weights);
        m_indicesWithoutShins[i] = shape[i].indicesWithoutShins;
        m_strandIndex[i] = shape[i].strandIndex;
    }
}

void PersonModel::draw(Renderer& r, const mat4& root, const PosedBones& pose, int detail) const {
    drawParts(r, root * translate(0.0f, pose.hipHeight, 0.0f), pose, true, detail);
}

void PersonModel::drawSitting(Renderer& r, const mat4& root, const PosedBones& pose, bool withShins, int detail) const {
    drawParts(r, root, pose, withShins, detail);
}

void PersonModel::drawParts(Renderer& r, const mat4& M, const PosedBones& pose, bool withShins, int detail) const {
    const Mesh& mesh = m_mesh[detail];
    const unsigned int body = m_strandIndex[detail];
    r.drawSkinned(mesh, M, pose.bone, BONE_COUNT, 0, withShins ? body : m_indicesWithoutShins[detail]);
    if (body < mesh.indexCount() && !r.isShadowPass()) {
        r.beginCutout();
        r.drawSkinned(mesh, M, pose.bone, BONE_COUNT, body, mesh.indexCount() - body);
        r.endCutout();
    }
}
