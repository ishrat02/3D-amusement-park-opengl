// =============================================================================
//  PirateShip.h
// -----------------------------------------------------------------------------
//  The ship is a pendulum hanging from a pivot axle (axis = world Z).
//  Swing angle (time-dependent angular function):
//
//        theta(t) = A(t) * sin(phi(t)),     dphi/dt = omega0 = sqrt(g / L)
//
//  omega0 is the natural frequency of a pendulum of length L (arm length), so
//  the period T = 2*pi*sqrt(L/g) looks physically correct (~5.7 s for 8 m).
//  The amplitude envelope A(t) = A_max * power(t) comes from the
//  RideController: it grows slowly while STARTING (the motor "pumps" the
//  ship), stays at A_max while RUNNING and decays while STOPPING.
//
//  The axle height is derived from the ship mesh (sweep radius + clearance), so
//  the ship stays above the ground for every arm length and amplitude.
//
//  Hierarchy:  frame (static)  ->  pivot  T(pivot) * Rz(theta)  ->  ship hull
// =============================================================================
#pragma once
#include "rides/Ride.h"
#include "gfx/Mesh.h"

class StaticBatch;
class CollisionWorld;

class PirateShip : public Ride {
public:
    PirateShip(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return 6; }
    mat4 seatMatrix(int seat) const override;
    RiderFit riderFit(int) const override;
    std::vector<mat4> companionSeats(int seat) const override;
    float speedValue() const override { return degrees(m_theta); }
    float angularSpeed() const { return m_angularSpeed; }      // rad/s
    const char* speedUnit() const override { return "deg (angle)"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;
    float amplitudeDegrees() const { return degrees(m_amplitude); }

private:
    float buildStatic(StaticBatch& batch, CollisionWorld& col);
    void buildShip();
    mat4 shipMatrix() const;

    vec3  m_base, m_pivot;
    float m_armLength;
    float m_sweepRadius = 0.0f; // farthest ship point from the axle; sets the axle height
    float m_phase = 0.0f;       // phi(t)
    float m_amplitude = 0.0f;   // A(t) in radians
    float m_theta = 0.0f;       // current swing angle
    float m_angularSpeed = 0.0f;   // rad/s
    float m_time = 0.0f;
    Mesh  m_shipMesh;
};
