// =============================================================================
//  FerrisWheel.h
// -----------------------------------------------------------------------------
//  HIERARCHICAL TRANSFORMATION:
//     hubWorld   = T(base + (0, hubHeight, 0))
//     wheel      = hubWorld * Rz(theta)                      (wheel + spokes)
//     cabin_i    = hubWorld * Rz(theta) * T(R cos a_i, R sin a_i, 0)
//                           * Rz(-theta)                     (keeps cabin upright)
//                           * Rz(sway_i)                     (pendulum swing)
//  MOTION:   omega = omegaMax * power(t),   theta += omega * dt
//  SWAY:     cabins are pendulums driven by the horizontal acceleration a_x
//            of their pivot:   target = -atan(a_x / g)
//            sway'' = -k (sway - target) - c * sway'
// =============================================================================
#pragma once
#include <vector>
#include "rides/Ride.h"
#include "gfx/Mesh.h"

class StaticBatch;
class CollisionWorld;

class FerrisWheel : public Ride {
public:
    FerrisWheel(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return m_cabinCount; }
    mat4 seatMatrix(int seat) const override;
    std::vector<mat4> companionSeats(int seat) const override;
    int  defaultSeat() const override { return selectedCabin; }
    float speedValue() const override { return degrees(m_omega); }
    const char* speedUnit() const override { return "deg/s"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;

    mat4 cabinMatrix(int i) const;
    void selectCabin(int delta);
    vec3 hubPosition() const { return m_hub; }

    int  selectedCabin = 0;
    bool showSelection = false;   // highlight the selected cabin
    int  riddenCabin = -1;

private:
    void buildStatic(StaticBatch& batch, CollisionWorld& collision);
    void buildWheelMesh();
    void buildCabinMeshes();

    vec3  m_base, m_hub;
    float m_radius;
    int   m_cabinCount;
    float m_angle = 0.0f;        // theta (radians)
    float m_omega = 0.0f;        // angular velocity (rad/s)
    float m_alpha = 0.0f;        // angular acceleration (rad/s^2)
    float m_time = 0.0f;
    std::vector<float> m_sway, m_swayVel;

    Mesh m_wheelMesh;
    Mesh m_cabinMeshes[6];
};
