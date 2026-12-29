// =============================================================================
//  BumperCars.h  -  Dodgems: the player drives car 0, visitors drive the others
// -----------------------------------------------------------------------------
//  Every car is a rigid body on a plane (position p, heading yaw, velocity v, spin w)
//  whose outline consists of two circles, one at the front and one at the back.
//     motor   : pulls the speed along the heading towards the wanted speed
//     tyres   : friction removes the sideways speed within a fraction of a second
//     contact : impulse along the contact normal n at the lever arm r
//                 j = (1 + e) v_n / (1/m1 + 1/m2 + (r1 x n)^2 / I1 + (r2 x n)^2 / I2)
//               v += j n / m,   w += j (r x n) / I       -> hits off centre spin a car
//  Visitors steer towards another car or a free place; if a car is stuck, it reverses.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"
#include "rides/Ride.h"

class StaticBatch;
class CollisionWorld;

class BumperCars : public Ride {
public:
    BumperCars(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return CARS; }
    mat4 seatMatrix(int seat) const override;
    RiderFit riderFit(int) const override;
    float wheelTurn(int seat) const override;
    void seatTaken(int seat) override { m_cars[seat].driver = true; }
    void playerEnters(int seat) override;
    void playerLeaves() override { m_player = -1; }
    void steer(float forward, float side) override { m_forward = forward; m_side = side; }
    const char* controlHint() const override { return "W / S: drive   A / D: steer"; }
    float speedValue() const override;
    const char* speedUnit() const override { return "km/h"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;

    int  hits() const { return m_hits; }                       // collisions of the player's car during this ride
    // ---- for the sound ----
    unsigned int bumps() const { return m_bumps; }              // counts the collisions that can be heard
    float bumpStrength() const { return m_bumpStrength; }       // of the last one, 0..1
    const vec3& bumpPosition() const { return m_bumpPosition; }

private:
    static const int CARS = 9, COLORS = 6;
    struct Car {
        vec3  p, v;                    // on the floor: y = 0
        float yaw = 0.0f, w = 0.0f;    // yaw 0 looks along -Z
        float gas = 0.0f, wheel = 0.0f;
        bool  driver = false;
        vec3  goal;                    // of a visitor
        int   victim = -1;
        float patience = 0.0f, stuck = 0.0f, reverse = 0.0f;
        vec3  head, headV;             // the head of the passenger lags behind in a collision
        float hitPause = 0.0f;
    };
    void buildHall(StaticBatch& batch, CollisionWorld& col);
    void buildCars();
    void think(Car& c, int i, float dt);
    void step(float dt, float power);
    void collide(Car& a, Car* b, const vec3& contact, const vec3& n, float depth);
    void strike(Car& a, Car* b, const vec3& at, float speed);
    mat4 carMatrix(int i) const;

    vec3  m_base;
    Car   m_cars[CARS];
    int   m_player = -1, m_hits = 0;
    float m_forward = 0.0f, m_side = 0.0f;
    unsigned int m_bumps = 0;
    float m_bumpStrength = 0.0f;
    vec3  m_bumpPosition;
    Random m_rng{1234};
    Mesh  m_carMeshes[COLORS], m_wheel;
};
