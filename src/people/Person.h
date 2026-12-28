// =============================================================================
//  Person.h  -  Human figure with a skeleton (forward = -Z, like the camera)
// -----------------------------------------------------------------------------
//  HIERARCHICAL TRANSFORMATION: every bone hangs on a joint of its parent.
//
//     pelvis -> chest -> head
//                     -> shoulder -> upper arm -> elbow -> forearm + hand     (x2)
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
#include <vector>
#include "gfx/Mesh.h"

class Renderer;

// Joint angles in radians. Index 0 = left, 1 = right.
struct Pose {
    float hip[2] = {0, 0};        // + = leg swings forward
    float knee[2] = {0, 0};       // + = shin bends backward
    float ankle[2] = {0, 0};      // + = toes up
    float shoulder[2] = {0, 0};   // + = arm swings forward
    float elbow[2] = {0, 0};      // + = forearm bends forward
    float armSpread = 0.13f;      // arms away from the body
    float armTurn = 0.0f;         // + = forearms turn inwards (hands meet in front)
    float legSpread = 0.03f;      // feet apart
    float lean = 0.0f;            // + = torso leans forward
    float headYaw = 0.0f, headPitch = 0.0f;
    float sway = 0.0f;            // hips to the right (m); the feet stay where they are
    float pelvisYaw = 0.0f, pelvisRoll = 0.0f, chestYaw = 0.0f, chestRoll = 0.0f;
};

// Walk cycle: phase advances by 2*PI every two steps; amount 0 = standing, 1 = walking.
Pose walkPose(float phase, float amount);
// Standing relaxed: weight on one leg, slow breathing and shifting. habit = random number of the person.
Pose idlePose(float time, float habit);
Pose sittingPose();
Pose mix(const Pose& a, const Pose& b, float t);
Pose armsUpPose();                // sitting with raised arms (coaster, pirate ship)

// ---------------------------------------------------------------- skeleton --
namespace skeleton {
enum Bone { PELVIS, CHEST, HEAD, UPPER_ARM_L, UPPER_ARM_R, FOREARM_L, FOREARM_R, THIGH_L, THIGH_R,
            SHIN_L, SHIN_R, FOOT_L, FOOT_R, SKIRT, BONE_COUNT };

// Joint positions in metres (standing height about 1.72 m); origin = between the hip joints
const float THIGH = 0.44f, SHIN = 0.36f, ANKLE = 0.08f;       // hip-knee, knee-ankle, ankle-ground
const float HIP_X = 0.09f, WAIST_Y = 0.12f, NECK_Y = 0.560f;
const float SHOULDER_X = 0.153f, SHOULDER_Y = 0.462f;
const float UPPER_ARM = 0.27f, FOREARM = 0.25f;
// The mesh is modelled with the arms and legs a little apart, so that they do not melt together.
const float REST_ARM = 0.62f, REST_LEG = 0.07f;

// Matrices of all bones relative to the origin
void boneMatrices(const Pose& pose, mat4 out[BONE_COUNT]);
void restMatrices(mat4 out[BONE_COUNT]);
}

// A pose prepared for the graphics card. It is computed once per frame and used for the
// shadow map and for the picture.
struct PosedBones {
    vec4  bone[2 * skeleton::BONE_COUNT];          // dual quaternions, see Renderer::drawSkinned
    float hipHeight = 0.0f;                        // puts the lower shoe exactly on the ground
    void set(const Pose& pose);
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
};

// The modelled figure (PersonShape.cpp)
struct PersonShape {
    MeshBuilder mesh;
    std::vector<BoneWeights> weights;
    unsigned int indicesWithoutShins = 0, strandIndex = 0;    // order: body, lower legs, strands of hair
};
void buildPersonShape(PersonShape& out, const PersonStyle& style, int detail);

class PersonModel {
public:
    static constexpr float HIP_TO_EYE = 0.67f;     // sitting figure: eye above the hip joint
    static constexpr float STRIDE = 1.27f;         // metres per full walk cycle (two steps)
    static const int DETAIL_LEVELS = 4;            // 0 = seen from close by

    // One shape per level of detail (no OpenGL, may run on another thread) ...
    static void sculpt(const PersonStyle& style, PersonShape shape[DETAIL_LEVELS]);
    // ... which is then copied to the graphics card.
    void upload(const PersonShape shape[DETAIL_LEVELS]);

    // Standing or walking figure; root = ground between the feet.
    void draw(Renderer& r, const mat4& root, const PosedBones& pose, int detail) const;
    // Sitting figure: origin = hip joints. withShins = false hides the lower legs (coaster car).
    void drawSitting(Renderer& r, const mat4& root, const PosedBones& pose, bool withShins, int detail) const;
    unsigned int triangleCount(int detail) const { return m_mesh[detail].indexCount() / 3; }

private:
    void drawParts(Renderer& r, const mat4& root, const PosedBones& pose, bool withShins, int detail) const;

    Mesh m_mesh[DETAIL_LEVELS];
    unsigned int m_indicesWithoutShins[DETAIL_LEVELS] = {0, 0, 0, 0}, m_strandIndex[DETAIL_LEVELS] = {0, 0, 0, 0};
};
