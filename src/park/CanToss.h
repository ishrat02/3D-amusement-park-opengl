// =============================================================================
//  CanToss.h  -  Fairground game: knock down a pyramid of cans with five balls
// -----------------------------------------------------------------------------
//  Balls and cans are rigid bodies with position, velocity, orientation and spin,
//  simulated in small fixed steps:
//    * gravity:    v += g dt,  p += v dt,  q += 1/2 (w x q) dt
//    * collisions: impulse along the contact normal (restitution e) and friction
//                  across it (Coulomb), which also makes the bodies spin
//  A can is approximated by two spheres on its axis and small ones around its flat
//  ends. It counts when it falls off the table. Cans of the pyramid stay at
//  rest until something hits them or the can below them is gone.
//  The simulation runs in the space of the booth: +Z = towards the player.
// =============================================================================
#pragma once
#include <vector>
#include "gfx/Mesh.h"
#include "scene/Collision.h"

class Renderer;

class CanToss {
public:
    static const int CANS = 10, BALLS = 5;
    enum class Phase { Idle, Playing, Finished };

    // Adds the booth to 'b'. pos = middle of the booth, yaw = direction of its front.
    void build(MeshBuilder& b, const vec3& pos, float yaw, CollisionWorld& collision);

    void start();                                   // sets up the cans, five new balls
    void reset();                                   // pyramid without a game (nobody plays)
    void update(float dt);
    void draw(Renderer& r) const;

    // ---- player ----
    vec3 standPoint() const { return toWorld(vec3(0.0f, 0.0f, 3.25f)); }
    vec3 counter() const    { return toWorld(vec3(0.0f, 0.0f, 3.0f)); }
    vec3 target() const     { return toWorld(vec3(0.0f, 1.55f, SHELF_Z)); }
    // Holding the button lets the power rise and fall, letting go throws.
    void aim(bool held, const vec3& eye, const vec3& direction, float dt);

    void cancelAim() { m_aiming = false; }

    Phase phase() const { return m_phase; }
    int   ballsLeft() const { return m_ballsLeft; }
    int   cansDown() const;
    bool  aiming() const { return m_aiming; }
    float power() const { return m_power; }         // 0..1
    static float idealPower() { return 0.62f; }     // with it a ball flies to the crosshair

    // Impacts since the start of the program (for the sound) and strength of the last one
    unsigned int impacts() const { return m_impacts; }
    float impactStrength() const { return m_impactStrength; }

private:
    static constexpr float SHELF_Z = -1.1f, SHELF_TOP = 1.12f, FLOOR = 0.15f;
    static constexpr float CAN_RADIUS = 0.085f, CAN_HEIGHT = 0.23f, BALL_RADIUS = 0.062f;

    struct Body {
        vec3 p, v, w;                               // position, velocity, spin (rad/s)
        vec4 q = vec4(0.0f, 0.0f, 0.0f, 1.0f);      // orientation (quaternion)
        vec3 home;
        float invMass = 1.0f, invInertia = 1.0f;
        bool can = false, resting = false;
    };
    struct Box { vec3 lo, hi; };

    vec3 toWorld(const vec3& p) const { return transformPoint(m_place, p); }
    void setUpCans();
    void step(float dt);
    void collideWithBooth(Body& a);
    void collide(Body& a, Body& b);
    void wake(Body& b);
    // Changes the velocities at a contact; n points from b to a, b = nullptr: solid world
    void impulse(Body& a, Body* b, const vec3& point, const vec3& n, float depth);
    static vec3 axis(const Body& b);
    vec3 throwVelocity(const vec3& start) const;

    mat4  m_place;
    std::vector<Body> m_cans, m_balls;
    std::vector<Box>  m_boxes;                      // shelf, walls, floor, counter
    Mesh  m_canMesh, m_ballMesh, m_dotMesh;
    Phase m_phase = Phase::Idle;
    int   m_ballsLeft = 0;
    bool  m_aiming = false;
    float m_power = 0.0f, m_powerTime = 0.0f, m_calm = 0.0f, m_rest = 0.0f;
    vec3  m_hand, m_look;                           // start of the throw and direction of view
    unsigned int m_impacts = 0;
    float m_impactStrength = 0.0f;
};
