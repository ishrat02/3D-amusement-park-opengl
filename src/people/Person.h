// =============================================================================
//  Person.h  -  Articulated human figure (forward = -Z, like the camera)
// -----------------------------------------------------------------------------
//  HIERARCHICAL TRANSFORMATION: every body part hangs on a joint of its parent.
//
//     pelvis -> torso -> head
//                     -> shoulder -> upper arm -> elbow -> forearm + hand   (x2)
//            -> hip   -> thigh    -> knee      -> shin + shoe               (x2)
//
//  e.g.  M_forearm = M_root * T(pelvis) * R(lean) * T(shoulder) * R(swing)
//                    * T(elbow) * R(bend)
//  Turning the shoulder therefore moves the elbow, the forearm and the hand.
// =============================================================================
#pragma once
#include <vector>
#include "gfx/Mesh.h"

class Renderer;

// Joint angles in radians. Index 0 = left, 1 = right.
struct Pose {
    float hip[2] = {0, 0};        // + = leg swings forward
    float knee[2] = {0, 0};       // + = shin bends backward
    float shoulder[2] = {0, 0};   // + = arm swings forward
    float elbow[2] = {0, 0};      // + = forearm bends forward
    float armSpread = 0.09f;      // arms away from the body
    float lean = 0.0f;            // + = torso leans forward
    float headYaw = 0.0f;
};

// Walk cycle: phase advances by 2*PI every two steps; amount 0 = standing, 1 = walking.
Pose walkPose(float phase, float amount);
Pose sittingPose();
Pose armsUpPose();                // sitting with raised arms (coaster, pirate ship)

struct PersonStyle {
    vec3 skin, hair, shirt, trousers, shoes;
    int  hairStyle;               // 0 = short, 1 = long, 2 = cap (shirt colour)
    bool skirt;
};

class PersonModel {
public:
    static constexpr float HIP_TO_EYE = 0.67f;     // sitting figure: eye above the hip joint
    static constexpr float STRIDE = 1.45f;         // metres per full walk cycle (two steps)
    static const int WALK_FRAMES = 12;

    void build(const PersonStyle& style);

    // Full joint hierarchy, one draw call per body part (origin = ground between the feet).
    void drawArticulated(Renderer& r, const mat4& root, const Pose& pose) const;
    // The same figure with a fixed pose merged into one mesh (far away, shadows).
    void drawWalkFrame(Renderer& r, const mat4& root, float phase, float amount) const;
    // Sitting figure: origin = hip joints. withShins = false hides the lower legs (coaster car).
    void drawSitting(Renderer& r, const mat4& root, bool armsUp, bool withShins) const;

private:
    enum Part { TORSO, HEAD, UPPER_ARM_L, UPPER_ARM_R, FOREARM_L, FOREARM_R,
                THIGH_L, THIGH_R, SHIN_L, SHIN_R, PART_COUNT };

    // Matrices of all parts relative to the hip joints (the hierarchy above).
    static void jointMatrices(const Pose& pose, mat4 out[PART_COUNT]);
    // Height of the hips that puts the lower foot exactly on the ground.
    static float hipHeight(const Pose& pose);
    void bake(Mesh& mesh, const Pose& pose, const mat4& root, bool withShins, bool withSkirt) const;

    MeshBuilder m_part[PART_COUNT], m_skirt;       // geometry in joint coordinates
    Mesh m_partMesh[PART_COUNT], m_skirtMesh;
    Mesh m_standing, m_walk[WALK_FRAMES];
    Mesh m_sitting[2][2];                          // [arms up][with shins]
};
