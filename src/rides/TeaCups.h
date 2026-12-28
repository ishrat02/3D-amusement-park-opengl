// =============================================================================
//  TeaCups.h  -  Spinning tea cups: three rotations, one inside the other
// -----------------------------------------------------------------------------
//     M_cup = T(base) * Ry(a1) * T(R1) * Ry(a2 + i*120deg) * T(R2) * Ry(a3)
//       a1 big platform, a2 one of three turntables (other direction), a3 the cup
//  A cup is spun by hand at the wheel in its middle: a torque against friction,
//     w3' = torque / I - c * w3
//  The player spins the own cup with A and D, the visitors spin the others.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"
#include "rides/Ride.h"

class StaticBatch;
class CollisionWorld;

class TeaCups : public Ride {
public:
    TeaCups(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return CUPS; }
    mat4 seatMatrix(int seat) const override;
    std::vector<mat4> companionSeats(int seat) const override;
    RiderPose riderPose(int) const override { return RiderPose::Steering; }
    void playerEnters(int seat) override { m_player = seat; m_side = 0.0f; }
    void playerLeaves() override { m_player = -1; }
    void steer(float, float side) override { m_side = side; }
    const char* controlHint() const override { return "A / D: spin the cup"; }
    float speedValue() const override;
    const char* speedUnit() const override { return "rpm"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;

private:
    static const int TABLES = 3, CUPS = 9, COLORS = 5;
    void buildStatic(StaticBatch& batch, CollisionWorld& col);
    void buildMeshes();
    mat4 tableMatrix(int table) const;
    mat4 cupMatrix(int cup) const;

    vec3  m_base;
    float m_a1 = 0.0f, m_a2 = 0.0f, m_w1 = 0.0f, m_time = 0.0f;
    float m_a3[CUPS], m_w3[CUPS];
    int   m_player = -1;
    float m_side = 0.0f;
    Mesh  m_platform, m_table, m_cups[COLORS];
};
