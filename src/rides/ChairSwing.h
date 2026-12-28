// =============================================================================
//  ChairSwing.h  -  Wave-swinger ride
// -----------------------------------------------------------------------------
//  Rotation:      omega = omegaMax * power(t),      phi += omega * dt
//  Swing-out:     each chair is a conical pendulum.  In equilibrium the chain
//                 angle theta satisfies  tan(theta) = omega^2 * r / g  with the
//                 radius r = R_arm + L * sin(theta)  (solved by fixed-point
//                 iteration).  The chains lag behind with a damped spring:
//                     theta'' = -k (theta - theta_eq) - c * theta'
//  Hierarchy:     tower (static)
//                   -> top  = T(lift) * R_tilt * Ry(phi)
//                   -> arm  = Ry(2 pi i / N) * T(R_arm, 0, 0)
//                   -> chain/chair = Rz(theta)   (swings outward)
// =============================================================================
#pragma once
#include "rides/Ride.h"
#include "gfx/Mesh.h"

class StaticBatch;
class CollisionWorld;

class ChairSwing : public Ride {
public:
    ChairSwing(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return m_chairCount; }
    mat4 seatMatrix(int seat) const override;
    RiderFit riderFit(int) const override;
    float speedValue() const override { return m_omega * 60.0f / TWO_PI; }
    const char* speedUnit() const override { return "rpm"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;
    float swingAngleDegrees() const { return degrees(m_theta); }

private:
    void buildStatic(StaticBatch& batch, CollisionWorld& col);
    void buildMeshes();
    mat4 topMatrix() const;
    mat4 chairMatrix(int i) const;

    vec3  m_base;
    int   m_chairCount;
    float m_armRadius, m_chainLength;
    float m_topRestHeight;
    float m_phi = 0.0f, m_omega = 0.0f;
    float m_theta = 0.0f, m_thetaVel = 0.0f;
    float m_lift = 0.0f, m_tilt = 0.0f, m_time = 0.0f;
    Mesh  m_topMesh, m_chairMeshes[4];
};
