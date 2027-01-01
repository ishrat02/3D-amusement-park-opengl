// =============================================================================
//  Parachutes.h  -  Parachutists above the park, one of them may be the player
// -----------------------------------------------------------------------------
//  A canopy is a wing: it always glides forward (about 6.5 m/s) while it sinks
//  (about 2.4 m/s). Pulling one brake line turns it, pulling both slows it down.
//  In a turn the person swings outwards like a pendulum, so the whole system leans:
//      M = T(hips) * R_y(yaw) * R_z(bank) * R_x(pitch)
//  The guests circle over the park, then land on the meadow west of it.
// =============================================================================
#pragma once
#include <functional>
#include "gfx/Mesh.h"
#include "people/Person.h"

class Crowd;
class PlayerHands;
class Renderer;

class Parachutes {
public:
    static const int GUESTS = 3, PLAYER = GUESTS, COUNT = GUESTS + 1;
    static vec3 meadow() { return vec3(-98.0f, 0.0f, 0.0f); }                // kept free of trees

    void build();
    // ground(x, z) = height of the ground, avoid(p, dt) = p pushed away from tall rides
    void setPark(const std::function<float(float, float)>& ground, const std::function<vec3(const vec3&, float)>& avoid) { m_ground = ground; m_avoid = avoid; }
    void update(float dt);
    void draw(Renderer& r, const Crowd& crowd, const PlayerHands& hands) const;

    // ---- the player ----
    void jump(const vec3& from, float yaw);
    void steer(float forward, float side);              // -1 .. 1 each; forward: + = faster, - = brakes
    void end() { m_flights[PLAYER].active = false; }
    bool playerFlies() const { return m_flights[PLAYER].active; }
    bool playerLanded() const { return m_flights[PLAYER].active && m_flights[PLAYER].landed >= 0.0f; }
    bool headless = false;                               // the camera is where the player's head would be

    // ---- anybody ----
    mat4  hips(int who) const;                           // place and direction (-Z) of the person
    mat4  head(int who) const;                           // origin between the eyes
    vec3  position(int who) const { return m_flights[who].pos; }
    float yaw(int who) const { return m_flights[who].yaw; }
    float speed(int who) const { return m_flights[who].speed; }
    float sink(int who) const { return m_flights[who].sink; }
    bool  canopyOpen(int who) const { return m_flights[who].open > 0.8f; }

private:
    struct Flight {
        bool  active = true;
        vec3  pos;                                       // hip joints
        float yaw = 0.0f, turn = 0.0f, bank = 0.0f, pitch = 0.0f;       // turn: -1 .. 1, + = right
        float speed = 6.5f, sink = 2.4f, brake = 0.0f;   // m/s; brake: -1 = fast .. 1 = both lines pulled
        float open = 1.0f, age = 0.0f, landed = -1.0f;   // canopy 0 .. 1; seconds since the jump and since the landing (-1 = in the air)
        float pull[2] = {0.0f, 0.0f};                    // brake lines, 0 .. 1
        vec3  spot;                                      // where a guest lands
        int   model = 0;
        PosedBones bones;
    };
    void start(Flight& f, const vec3& from, float yaw) const;
    void fly(Flight& f, float dt, float turn, float brake) const;
    mat4 hips(const Flight& f) const;
    mat4 canopy(const Flight& f) const;

    Flight m_flights[COUNT];
    float  m_steerForward = 0.0f, m_steerSide = 0.0f, m_time = 0.0f;
    std::function<float(float, float)> m_ground;
    std::function<vec3(const vec3&, float)> m_avoid;
    Mesh m_canopy[COUNT], m_pack, m_line;
};
