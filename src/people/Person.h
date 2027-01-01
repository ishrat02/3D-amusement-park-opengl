// =============================================================================
//  Person.h  -  Human figure with a skeleton (forward = -Z, like the camera)
// -----------------------------------------------------------------------------
//  HIERARCHICAL TRANSFORMATION: every bone hangs on a joint of its parent.
//
//     pelvis -> chest -> head
//                     -> shoulder -> upper arm -> elbow -> forearm + hand -> fingers  (x2)
//            -> hip   -> thigh    -> knee      -> shin  -> ankle -> foot      (x2)
//
//  e.g.  M_forearm = M_root * M_pelvis * M_chest * T(shoulder) * R(swing)
//                    * T(elbow) * R(bend)
//  Turning the shoulder therefore moves the elbow, the forearm and the hand.
//
//  The figure is ONE mesh (built in PersonShape.cpp). Its vertices are attached to
//  up to four bones, and the vertex shader blends the bone transformations
//  (skinning, motion.glsl), so that skin and clothes bend smoothly at the joints.
// =============================================================================
#pragma once
#include <cmath>
#include <vector>
#include "gfx/Mesh.h"

class Renderer;

// Joint angles in radians. Index 0 = left, 1 = right. Nothing but floats, see mix().
struct Pose {
    float hip[2] = {0, 0};        // + = leg swings forward
    float knee[2] = {0, 0};       // + = shin bends backward
    float ankle[2] = {0, 0};      // + = toes up
    float shoulder[2] = {0, 0};   // + = arm swings forward
    float elbow[2] = {0, 0};      // + = forearm bends forward
    float armSpread[2] = {0.13f, 0.13f};   // arms away from the body
    float armTurn[2] = {0, 0};    // + = forearms turn inwards (hands meet in front)
    float palm[2] = {0.55f, 0.55f};        // 0 = palms face the thighs, + = backs of the hands to the front
    float fingers[2] = {0, 0};    // + = the fingers close around something
    float thumb[2] = {0, 0};      // + = the thumb lies flat beside the palm
    float boxGap = 0.059f;        // middle of the box in the left hand, distance from the palm (m)
    float legSpread = 0.03f;      // feet apart
    float lean = 0.0f;            // + = torso leans forward
    float headYaw = 0.0f, headPitch = 0.0f, headRoll = 0.0f;
    float eyeYaw = 0.0f, eyePitch = 0.0f;  // relative to the head
    float blink = 0.0f;           // 0 = eyes open, 1 = closed
    float brows = 0.0f;           // + = raised (m)
    float mouth = 0.0f;           // 0 = lips closed, 1 = wide open
    float smile = 0.0f;           // + = corners of the mouth raised, 1 = laughing
    float sway = 0.0f;            // hips to the right (m); the feet stay where they are
    float pelvisYaw = 0.0f, pelvisRoll = 0.0f, chestYaw = 0.0f, chestRoll = 0.0f;
};

// Walk cycle: phase advances by 2*PI every two steps; amount 0 = standing, 1 = walking.
Pose walkPose(float phase, float amount);
// Standing relaxed: weight on one leg, slow breathing and shifting. habit = random number of the person.
Pose idlePose(float time, float habit);
Pose sittingPose();
Pose astridePose();               // on a horse, both hands at the pole
Pose steeringPose();              // hands at a steering wheel
Pose holdBar(Pose p, float radius, const vec3& right, const vec3& palmTo);   // both hands around a bar, mirrored; seen from the hips
Pose harnessPose();               // hands at the bars in front of the chest
Pose mix(const Pose& a, const Pose& b, float t);
Pose chutePose(float pullLeft, float pullRight, float legs);    // below a parachute, hands at the steering lines (0 = up .. 1 = pulled); legs = angle of the hips
Pose armsUpPose(float time);      // sitting with raised, waving arms (coaster, pirate ship)
void waveHand(Pose& p, float t);  // raises the right arm and waves for WAVE_TIME seconds; t = time since the start
const float WAVE_TIME = 2.6f;
// Gestures of a person who tells something; amount 0..1
void talkingHands(Pose& p, float time, float amount);
// Stretches an arm out horizontally; bearing = direction seen from the body in radians, + = right
// rightHand: always with the right arm, because the left hand holds something
void pointTo(Pose& p, float bearing, float amount, bool rightHand = false);

// INVERSE KINEMATICS: finds the angles of one arm that bring a point of the hand to 'target'
// (coordinates of the figure, origin between the hip joints). palmTo = direction in which the
// palm should look. handPoint: see gripPoint() and fingerTips().
void reachFor(Pose& p, int side, const vec3& handPoint, const vec3& target, const vec3& palmTo, float palmWeight = 0.02f);

// A snack from the box in the left hand
struct Snacking {
    enum Who { Adult, Child, Player, WHO_COUNT };
    float hold = 0.0f;            // 0 = no box .. 1 = the left hand holds it in front of the chest
    float bite = -1.0f;           // seconds since the right hand started to move, < 0 = it rests
    float order = 0.0f;           // 0 .. 1: the left hand reaches over the counter
    float over = 0.0f;            // 0 .. 1: ... holds the empty box over a litter bin
    bool  sideways = false;       // the bin stands beside the bench, not in front
    bool  drink = false;          // a cup with a straw: the left hand lifts it to the mouth, the right hand stays free
};
const float BITE_TIME = 2.3f, BITE_AT_BOX = 0.60f, BITE_AT_MOUTH = 1.35f;
const float SIP_BEGIN = 0.70f, SIP_END = 1.65f;                  // the straw is between the lips
void snackArms(Pose& p, const Snacking& s, Snacking::Who who);

// ---------------------------------------------------------------- skeleton --
namespace skeleton {
enum Bone { PELVIS, CHEST, HEAD, UPPER_ARM_L, UPPER_ARM_R, FOREARM_L, FOREARM_R, FINGERS_L, FINGERS_R, THUMB_L, THUMB_R, THIGH_L, THIGH_R,
            SHIN_L, SHIN_R, FOOT_L, FOOT_R, SKIRT, EYE_L, EYE_R, EYELIDS, EYEBROWS, JAW, MOUTH_CORNERS, BONE_COUNT };

// Joint positions in metres (standing height about 1.72 m); origin = between the hip joints
const float THIGH = 0.44f, SHIN = 0.36f, ANKLE = 0.08f;       // hip-knee, knee-ankle, ankle-ground
const float HIP_X = 0.09f, WAIST_Y = 0.12f, NECK_Y = 0.578f;
const float SHOULDER_X = 0.153f, SHOULDER_Y = 0.462f;
const float UPPER_ARM = 0.27f, FOREARM = 0.25f;
const float KNUCKLES = 0.086f;                                // wrist-knuckles
// Children have a larger head in relation to the body.
const float HEAD_SIZE = 1.05f, CHILD_HEAD_SIZE = 1.31f;
const float EYE_X = 0.0325f, EYE_Y = 0.1195f, EYE_Z = -0.0600f, EYE_RADIUS = 0.0190f;   // in head units
const float JAW_Y = 0.100f, JAW_Z = 0.005f;                    // joint of the lower jaw
// The mesh is modelled with the arms and legs a little apart, so that they do not melt together.
const float REST_ARM = 0.62f, REST_LEG = 0.07f, SITTING_HIP = 1.48f;

// Matrices of all bones relative to the origin
void boneMatrices(const Pose& pose, float headSize, mat4 out[BONE_COUNT]);
void restMatrices(float headSize, mat4 out[BONE_COUNT]);

// Points in the space of the forearm: axis of a bar with the given radius in the closed hand, ends of the fingers
inline vec3 gripPoint(int side, float radius) { return vec3((side ? -1.0f : 1.0f) * (0.0135f + radius), -FOREARM - 0.068f, 0.0f); }
// Middle of a box that stands beside the palm; the fingers go around its front edge
inline vec3 boxPoint(int side, float gap) { return vec3((side ? -1.0f : 1.0f) * (0.0135f + gap), -FOREARM - 0.045f, 0.0f); }
inline vec3 fingerTips(int side, float bent = 0.0f) {
    const float s = side ? 1.0f : -1.0f;
    return transformPoint(translate(0.0f, -FOREARM - KNUCKLES, 0.0f) * rotateZ(-s * bent), vec3(-s * 0.046f, KNUCKLES - 0.132f, -0.012f));
}
}

// A pose prepared for the graphics card. It is computed once per frame and used for the
// shadow map and for the picture.
struct PosedBones {
    vec4  bone[2 * skeleton::BONE_COUNT];          // dual quaternions, see Renderer::drawSkinned
    float hipHeight = 0.0f;                        // puts the lower shoe exactly on the ground
    mat4  box;                                     // place of a box in the left hand: origin where it is held, +X away from the palm
    mat4  cup;                                     // the same for a cup: +Z = towards the person
    mat4  head;                                    // origin between the eyes, -Z = direction of the face
    vec3  tips;                                    // ends of the fingers of the right hand
    void set(const Pose& pose, bool child = false);
};

struct PersonStyle {
    enum Hair { Short, Long, Ponytail, Bun, Curly, Thin };
    enum Bottom { Trousers, Shorts, Skirt };
    enum Cloth { Plain, Stripes, Checks, Denim, Knit };   // numbers as in surface.glsl

    vec3 skin, hairColor, shirt, bottomColor, shoes;
    Hair hair;
    Bottom bottom;
    float sleeve;                 // length of the sleeves: 0.17 = T-shirt, 0.50 = long
    bool female;
    float build;                  // 0 = slim .. 1 = heavy
    bool cap, glasses, backpack, beard;
    bool child;
    Cloth shirtCloth, bottomCloth;
    bool warm;                    // winter: scarf, tights below a skirt, the cap is a woollen hat

    // Every face is a little different: a number in [-1, 1] that belongs to feature k of this person
    float feature(int k) const {
        float x = std::sin(shirt.x * 311.7f + shirt.y * 183.3f + shirt.z * 74.7f + k * 12.9898f) * 43758.5453f;
        return 2.0f * (x - std::floor(x)) - 1.0f;
    }
};

// The modelled figure (PersonShape.cpp)
struct PersonShape {
    MeshBuilder mesh;
    std::vector<BoneWeights> weights;
    unsigned int indicesWithoutShins = 0, strandIndex = 0;    // order: body, lower legs, strands of hair
};
void buildPersonShape(PersonShape& out, const PersonStyle& style, int detail, bool seated);

class PersonModel {
public:
    static constexpr float HIP_TO_EYE = 0.67f;     // sitting figure: eye above the hip joint
    static constexpr float STRIDE = 1.27f;         // metres per full walk cycle (two steps)
    static const int DETAIL_LEVELS = 4;            // 0 = seen from close by

    // One shape per level of detail (no OpenGL, may run on another thread) ...
    // seated: clothes modelled for a sitting person (shirt on the lap, skirt over the knees).
    static void sculpt(const PersonStyle& style, PersonShape shape[DETAIL_LEVELS], bool seated = false);
    // ... which is then copied to the graphics card.
    void upload(const PersonShape standing[DETAIL_LEVELS], const PersonShape* seated);

    // Standing or walking figure; root = ground between the feet.
    void draw(Renderer& r, const mat4& root, const PosedBones& pose, int detail) const;
    // Sitting figure: origin = hip joints. withShins = false hides the lower legs (coaster car).
    void drawSitting(Renderer& r, const mat4& root, const PosedBones& pose, bool withShins, int detail) const;
    unsigned int triangleCount(int detail) const { return m_standing[detail].mesh.indexCount() / 3; }

private:
    struct Level {
        Mesh mesh;
        unsigned int indicesWithoutShins = 0, strandIndex = 0;
        void upload(const PersonShape& shape);
    };
    void drawParts(Renderer& r, const mat4& root, const PosedBones& pose, bool withShins, const Level& level) const;

    Level m_standing[DETAIL_LEVELS], m_seated[DETAIL_LEVELS];
};
