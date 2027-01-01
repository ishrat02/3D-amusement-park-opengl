// =============================================================================
//  PlayerHands.h  -  The arms of the player, seen while popcorn, soda or a teddy bear is held
// -----------------------------------------------------------------------------
//  In a ride the whole body is drawn in the seat, holding bar, harness or steering wheel.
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
class Ride;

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
    // Body, arms and legs in a ride. The camera is where the head would be, so the head only casts a shadow.
    void drawRiding(Renderer& r, const Ride& ride, int seat) const;
    // Below a parachute: M = hip joints. withHead: seen from outside
    void drawFlying(Renderer& r, const mat4& M, const PosedBones& bones, bool withHead) const;
    void forgetRide() { m_ride = nullptr; }
    void draw(Renderer& r, const Camera& camera, const PopcornModel& popcorn, float walked, float amount) const;

private:
    Mesh m_arms, m_bearMesh, m_body, m_head;
    // poses for the seat taken last: hands on the bar, or on the steering wheel at several angles
    static const int TURNS = 9;
    mutable const Ride* m_ride = nullptr;
    mutable int  m_rideSeat = -1;
    mutable Pose m_ridePose[TURNS];
    PosedBones m_bones;
    Snacking m_snack;
    float m_fill = -1.0f, m_shown = 0.0f;
    bool  m_wanted = false;
    int   m_bearColor = -1;
    float m_bear = 0.0f;                                    // 0 = in the bag .. 1 = in the right hand
};
