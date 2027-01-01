// =============================================================================
//  Balloons.h  -  Balloon stand, the balloon of the player, hot-air balloons
// -----------------------------------------------------------------------------
//  Balloon on a string: a light mass that is pushed up by the air it displaces,
//  slowed down by drag and held back by a string of fixed length:
//      v' = up * lift + (wind - v) * c
//      if |x - hand| > L :  x moves onto the sphere of radius L around the hand and
//                           the part of v that would stretch the string is removed
//  After letting go the same equations carry it away.
// =============================================================================
#pragma once
#include <vector>
#include "gfx/Mesh.h"
#include "people/Person.h"

class Renderer;
class CollisionWorld;
class Crowd;

class Balloons {
public:
    static const int COLORS = 6;

    void build(MeshBuilder& b, const vec3& pos, CollisionWorld& col);       // the stand; front = +Z
    void update(float dt, const vec3& wind);
    void draw(Renderer& r) const;
    void drawPassengers(Renderer& r, const Crowd& crowd) const;              // people in the baskets

    // ---- the player ----
    void give(int color, const vec3& hand);
    void setHand(const vec3& hand) { m_hand = hand; }
    void letGo();
    bool held() const { return m_held; }
    bool visible = true;                                     // hidden while the player sits in a ride

    // ---- hot-air balloons: they travel in wide circles, the front of the basket (-Z) faces the park ----
    static const int HOT_AIR_COUNT = 3;
    mat4  basket(int i) const;                               // bottom of the basket
    mat4  basketView(int i) const { return basket(i) * translate(0.30f, 1.74f, -0.42f); }      // eyes of a guest at the edge
    float burner(int i) const;                               // size of the flame: 0 .. 1, a few seconds at a time

    vec3 counter() const { return m_pos + vec3(0.0f, 0.0f, 1.5f); }
    int  chosen = 0;                                         // colour offered at the stand
    static const char* colorName(int color);

private:
    struct Balloon { vec3 p, v; int color; float age; };
    void move(Balloon& b, float dt, const vec3& wind, bool tied) const;
    mat4 balloonMatrix(const Balloon& b, const vec3& below) const;

    vec3 m_pos, m_hand;
    bool m_held = false;
    Balloon m_mine;
    std::vector<Balloon> m_flying;
    float m_time = 0.0f;
    Mesh m_balloon[COLORS], m_string, m_bunch, m_hotAir[HOT_AIR_COUNT], m_flame;
    PosedBones m_passengers[HOT_AIR_COUNT][2];
};
