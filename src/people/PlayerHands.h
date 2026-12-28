// =============================================================================
//  PlayerHands.h  -  The arms of the player, seen while popcorn, soda or a teddy bear is held
// -----------------------------------------------------------------------------
//  The arms are cut out of the figure of a visitor (all triangles that follow the bones
//  of the arms), so they bend with the same skeleton and the same skinning. The body hangs
//  below the camera:  M = inverse(V) * T(eye -> hip joints)
// =============================================================================
#pragma once
#include "gfx/Mesh.h"
#include "people/Person.h"

class Renderer;
class PopcornModel;
class Camera;

class PlayerHands {
public:
    static constexpr float BITE = 1.0f / 12.0f, SIP = 1.0f / 8.0f;            // twelve handfuls in a box, eight sips in a cup

    void init();
    // fill: < 0 = no box, 0 .. 1 = what is left. soda: a cup instead of the box. Returns true when nothing is left.
    // teddy: number of the colour, < 0 = no bear; showTeddy: it is held, otherwise it is in the bag.
    bool update(float dt, float& fill, bool soda, bool visible, int teddy = -1, bool showTeddy = false);
    void eat() { m_wanted = true; }
    bool idle() const { return m_snack.bite < 0.0f && m_shown >= 1.0f; }
    void letGo() { m_shown = 0.0f; m_fill = -1.0f; }        // the box has left the hand
    vec3 boxPosition(const Camera& camera) const;
    // walked = progress in steps, amount = 0 standing .. 1 walking
    void draw(Renderer& r, const Camera& camera, const PopcornModel& popcorn, float walked, float amount) const;

private:
    Mesh m_arms, m_bearMesh;
    PosedBones m_bones;
    Snacking m_snack;
    float m_fill = -1.0f, m_shown = 0.0f;
    bool  m_wanted = false;
    int   m_bearColor = -1;
    float m_bear = 0.0f;                                    // 0 = in the bag .. 1 = in the right hand
};
