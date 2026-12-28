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
        float leg = u + 0.5f * side;                         // the legs move in opposite phase
        p.hip[side] = amount * 1.05f * gait(HIP_CURVE, leg);
        p.knee[side] = amount * gait(KNEE_CURVE, leg);
        p.ankle[side] = amount * gait(ANKLE_CURVE, leg);
        // An arm swings with the opposite leg like a pendulum: as far to the back as to the
        // front. The elbow follows a moment later and bends only on the way forward.
        float swing = -std::cos(TWO_PI * (leg - 0.03f)), late = -std::cos(TWO_PI * (leg - 0.11f));
        p.shoulder[side] = 0.03f + amount * (0.40f * swing - 0.01f);
        p.elbow[side] = 0.20f + amount * (0.12f + 0.24f * maxf(0.0f, late) + 0.08f * late);
        p.armSpread[side] = 0.10f + 0.02f * amount;
        p.armTurn[side] = 0.15f + 0.12f * amount * maxf(0.0f, swing);
        p.palm[side] = 0.55f;
    }
    float s = std::sin(TWO_PI * u), c = std::cos(TWO_PI * u);
    p.sway = -0.022f * amount * s;                           // the weight moves over the standing leg
    p.pelvisRoll = 0.050f * amount * s;                      // and the other hip drops a little
    p.chestRoll = -0.055f * amount * s;
    p.pelvisYaw = -0.100f * amount * c;                      // hips and shoulders turn against each other
    p.chestYaw = 0.190f * amount * c;
    p.lean = 0.045f * amount + 0.012f * amount * std::cos(2.0f * TWO_PI * u);
    p.headYaw = -0.09f * amount * c;                         // the head keeps looking ahead
    p.headPitch = -0.02f * amount * std::cos(2.0f * TWO_PI * (u - 0.08f));
    p.headRoll = 0.012f * amount * s;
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
    p.lean = 0.012f + 0.012f * breath;
    p.chestYaw = 0.05f * std::sin(0.33f * time + habit);
    p.shoulder[0] = 0.05f + 0.020f * breath;
    p.shoulder[1] = 0.02f + 0.020f * breath;
    if (std::sin(habit * 3.1f) > 0.1f) {
        // tells something and moves the hands, with pauses
        float talk = smoothstep(-0.2f, 0.3f, std::sin(0.37f * time + habit));
        for (int arm = 0; arm < 2; ++arm) {
            float beat = std::sin(2.3f * time + 1.9f * arm + habit) + 0.6f * std::sin(3.7f * time + 2.0f * habit + arm);
            p.shoulder[arm] += talk * (0.24f + 0.07f * beat);
            p.elbow[arm] += talk * (1.10f + 0.20f * beat);
            p.armTurn[arm] = 0.25f + talk * (0.10f - 0.12f * beat);
            p.palm[arm] = 0.55f - talk * 0.75f;              // open hands
        }
        p.headPitch = 0.05f * talk * std::sin(2.1f * time + habit);
        p.brows = 0.0025f * talk * maxf(0.0f, std::sin(1.3f * time + habit));
    }
    p.headYaw = 0.45f * std::sin(0.45f * time + habit) * std::sin(0.17f * time + 2.0f * habit);
    p.headRoll = 0.05f * std::sin(0.23f * time + 1.7f * habit);
    return p;
}

Pose sittingPose() {
    Pose p;
    for (int side = 0; side < 2; ++side) {
        p.hip[side] = 1.48f;
        p.knee[side] = 1.42f;
        p.shoulder[side] = 0.50f;
        p.elbow[side] = 0.92f;
        p.armSpread[side] = 0.07f;
        p.armTurn[side] = 0.45f;
        p.palm[side] = 0.75f;
    }
    p.legSpread = 0.05f;
    return p;
}

Pose armsUpPose(float time) {
    Pose p = sittingPose();
    for (int side = 0; side < 2; ++side) {
        float wave = std::sin(7.0f * time + 2.0f * side);
        p.shoulder[side] = 2.65f + 0.10f * wave;
        p.elbow[side] = 0.30f + 0.14f * std::sin(7.0f * time + 2.0f * side - 0.8f);
        p.armSpread[side] = -0.18f - 0.05f * wave;           // raised arms open to a V
        p.armTurn[side] = 0.0f;
        p.palm[side] = 0.0f;
    }
    p.brows = 0.003f;
    p.headPitch = 0.08f;
    return p;
}

void waveHand(Pose& p, float t) {
    if (t < 0.0f || t > WAVE_TIME) return;
    float up = smoothstep(0.0f, 0.45f, t) * (1.0f - smoothstep(WAVE_TIME - 0.55f, WAVE_TIME, t));
    float swing = std::sin(9.0f * (t - 0.35f)) * smoothstep(0.35f, 0.6f, t);
    // The upper arm goes out to the side, the forearm points up and swings.
    p.shoulder[1] = lerpf(p.shoulder[1], 0.25f, up);
    p.armSpread[1] = lerpf(p.armSpread[1], 0.95f, up);
    p.armTurn[1] = lerpf(p.armTurn[1], -1.25f, up);
    p.elbow[1] = lerpf(p.elbow[1], 1.95f + 0.28f * swing, up);
    p.palm[1] = lerpf(p.palm[1], 1.35f, up);                 // the palm shows to the front
    p.chestRoll += 0.04f * up;
    p.headRoll -= 0.07f * up;
    p.brows += 0.0035f * up;
}

void talkingHands(Pose& p, float t, float amount) {
    for (int arm = 0; arm < 2; ++arm) {
        float beat = std::sin(2.9f * t + 1.9f * arm) + 0.5f * std::sin(4.7f * t + 1.3f * arm);
        float lead = 0.65f + 0.35f * std::sin(0.8f * t + PI * arm);      // the hands take turns
        p.shoulder[arm] += amount * lead * (0.18f + 0.07f * beat);
        p.elbow[arm] += amount * lead * (1.05f + 0.22f * beat);
        p.armTurn[arm] = lerpf(p.armTurn[arm], 0.22f - 0.12f * beat, amount);
        p.palm[arm] = lerpf(p.palm[arm], -0.25f, amount * lead);
    }
    p.headPitch += amount * (0.045f * std::sin(3.1f * t) + 0.025f * std::sin(5.3f * t));
    p.headRoll += amount * 0.045f * std::sin(1.3f * t);
    p.chestYaw += amount * 0.05f * std::sin(0.9f * t);
    p.brows += amount * 0.0028f * maxf(0.0f, std::sin(1.7f * t));
}

// With the upper arm lifted to the side (spread = 90 degrees) the shoulder angle turns it
// around the vertical axis: 0 = to the side, 90 degrees = to the front.
void pointTo(Pose& p, float bearing, float amount) {
    int arm = bearing > 0.0f ? 1 : 0;
    float side = clampf(std::fabs(bearing), 0.70f, 2.0f);            // never straight into the face of the listener
    p.chestYaw += amount * (bearing > 0.0f ? -1.0f : 1.0f) * 0.22f * side;
    side -= 0.22f * side;
    p.armSpread[arm] = lerpf(p.armSpread[arm], 1.50f, amount);
    p.shoulder[arm] = lerpf(p.shoulder[arm], PI * 0.5f - side, amount);
    p.elbow[arm] = lerpf(p.elbow[arm], 0.12f, amount);
    p.armTurn[arm] = lerpf(p.armTurn[arm], 0.0f, amount);
    p.palm[arm] = lerpf(p.palm[arm], 0.0f, amount);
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
void boneMatrices(const Pose& p, float headSize, mat4 out[BONE_COUNT]) {
    mat4 pelvis = translate(p.sway, 0.0f, 0.0f) * rotateY(p.pelvisYaw) * rotateZ(p.pelvisRoll);
    mat4 chest = pelvis * translate(0.0f, WAIST_Y, 0.0f) * rotateY(p.chestYaw) * rotateZ(p.chestRoll) * rotateX(-p.lean)
               * translate(0.0f, -WAIST_Y, 0.0f);
    out[PELVIS] = pelvis;
    out[CHEST] = chest;
    out[HEAD] = chest * translate(0.0f, NECK_Y, 0.0f) * rotateY(p.headYaw) * rotateX(p.headPitch + 0.7f * p.lean) * rotateZ(p.headRoll);
    mat4 face = out[HEAD] * scale(headSize) * translate(0.0f, EYE_Y, EYE_Z) * scale(1.0f / headSize);
    // turns the legs back so that the feet stay on the ground when the hips move sideways
    float upright = -p.pelvisRoll - p.sway / (THIGH + SHIN + ANKLE);
    for (int side = 0; side < 2; ++side) {
        float s = side == 0 ? -1.0f : 1.0f;
        mat4 shoulder = chest * translate(s * SHOULDER_X, SHOULDER_Y, 0.0f) * rotateZ(s * p.armSpread[side]) * rotateX(p.shoulder[side]);
        out[UPPER_ARM_L + side] = shoulder;
        out[FOREARM_L + side] = shoulder * translate(0.0f, -UPPER_ARM, 0.0f) * rotateY(s * p.armTurn[side]) * rotateX(p.elbow[side]) * rotateY(s * p.palm[side]);
        out[EYE_L + side] = face * translate(s * EYE_X * headSize, 0.0f, 0.0f) * rotateY(p.eyeYaw) * rotateX(p.eyePitch);
        mat4 hip = pelvis * translate(s * HIP_X, 0.0f, 0.0f) * rotateY(-p.pelvisYaw) * rotateZ(upright + s * p.legSpread) * rotateX(p.hip[side]);
        mat4 knee = hip * translate(0.0f, -THIGH, 0.0f) * rotateX(-p.knee[side]);
        out[THIGH_L + side] = hip;
        out[SHIN_L + side] = knee;
        out[FOOT_L + side] = knee * translate(0.0f, -SHIN, 0.0f) * rotateX(p.ankle[side]);
    }
    out[EYELIDS] = face * rotateX(-1.08f * p.blink);         // both upper lids turn around the line through the eyes
    out[EYEBROWS] = out[HEAD] * translate(0.0f, p.brows, 0.0f);
    out[JAW] = out[HEAD] * translate(0.0f, JAW_Y * headSize, JAW_Z * headSize) * rotateX(-0.21f * p.mouth);
    out[MOUTH_CORNERS] = out[HEAD] * translate(0.0f, 0.0044f * p.smile, 0.0016f * p.smile);
    out[SKIRT] = pelvis * rotateX(0.5f * (p.hip[0] + p.hip[1]));
}

void restMatrices(float headSize, mat4 out[BONE_COUNT]) {
    Pose rest;
    rest.armSpread[0] = rest.armSpread[1] = REST_ARM;
    rest.palm[0] = rest.palm[1] = 0.0f;
    rest.legSpread = REST_LEG;
    boneMatrices(rest, headSize, out);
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
void PosedBones::set(const Pose& pose, bool child) {
    static mat4 inverseRest[2][BONE_COUNT];                 // adults, children
    static bool ready = false;
    if (!ready) {
        for (int k = 0; k < 2; ++k) {
            restMatrices(k ? CHILD_HEAD_SIZE : HEAD_SIZE, inverseRest[k]);
            for (int i = 0; i < BONE_COUNT; ++i) inverseRest[k][i] = inverse(inverseRest[k][i]);
        }
        ready = true;
    }
    mat4 now[BONE_COUNT];
    boneMatrices(pose, child ? CHILD_HEAD_SIZE : HEAD_SIZE, now);
    for (int i = 0; i < BONE_COUNT; ++i) {
        mat4 M = now[i] * inverseRest[child ? 1 : 0][i];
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
void PersonModel::sculpt(const PersonStyle& style, PersonShape shape[DETAIL_LEVELS], bool seated) {
    for (int i = 0; i < DETAIL_LEVELS; ++i) buildPersonShape(shape[i], style, i, seated);
}

void PersonModel::Level::upload(const PersonShape& shape) {
    mesh.upload(shape.mesh);
    mesh.uploadBones(shape.weights);
    indicesWithoutShins = shape.indicesWithoutShins;
    strandIndex = shape.strandIndex;
}

void PersonModel::upload(const PersonShape standing[DETAIL_LEVELS], const PersonShape* seated) {
    m_hasSeatedShape = seated != nullptr;
    for (int i = 0; i < DETAIL_LEVELS; ++i) {
        m_standing[i].upload(standing[i]);
        if (seated) m_seated[i].upload(seated[i]);
    }
}

void PersonModel::draw(Renderer& r, const mat4& root, const PosedBones& pose, int detail) const {
    drawParts(r, root * translate(0.0f, pose.hipHeight, 0.0f), pose, true, m_standing[detail]);
}

void PersonModel::drawSitting(Renderer& r, const mat4& root, const PosedBones& pose, bool withShins, int detail) const {
    drawParts(r, root, pose, withShins, m_hasSeatedShape ? m_seated[detail] : m_standing[detail]);
}

void PersonModel::drawParts(Renderer& r, const mat4& M, const PosedBones& pose, bool withShins, const Level& level) const {
    const Mesh& mesh = level.mesh;
    const unsigned int body = level.strandIndex;
    r.drawSkinned(mesh, M, pose.bone, BONE_COUNT, 0, withShins ? body : level.indicesWithoutShins);
    if (body < mesh.indexCount() && !r.isShadowPass()) {
        r.beginCutout();
        r.drawSkinned(mesh, M, pose.bone, BONE_COUNT, body, mesh.indexCount() - body);
        r.endCutout();
    }
}
