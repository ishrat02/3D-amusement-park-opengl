// =============================================================================
//  Carousel.h  -  Merry-go-round with galloping horses
// -----------------------------------------------------------------------------
//  Rotation:   omega = omegaMax * power(t),   phi += omega * dt
//  Horses:     every pole hangs on a crank that is driven by the rotation, so the
//              horse moves  y = A sin(4 phi + i * 2 pi / 3)  and stands still
//              together with the platform. A small nodding belongs to the movement.
//  Hierarchy:  base -> platform = Ry(phi) -> place = Ry(-a_i) T(r, y, 0) -> horse + pole
//  The horses are smooth solids made of distance functions, in two resolutions.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"
#include "rides/Ride.h"

class StaticBatch;
class CollisionWorld;

class Carousel : public Ride {
public:
    Carousel(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return HORSES + BENCHES; }        // the horses come first
    mat4 seatMatrix(int seat) const override;
    std::vector<mat4> companionSeats(int seat) const override;
    RiderPose riderPose(int seat) const override { return seat < HORSES ? RiderPose::Astride : RiderPose::Relaxed; }
    float speedValue() const override { return m_omega * 60.0f / TWO_PI; }
    const char* speedUnit() const override { return "rpm"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;

private:
    static const int OUTER = 10, INNER = 6, HORSES = OUTER + INNER, BENCHES = 2, COATS = 4;

    void buildStatic(StaticBatch& batch, CollisionWorld& col);
    void buildPlatform();
    void buildHorses();
    mat4 horseMatrix(int i) const;
    mat4 benchMatrix(int i) const;

    vec3  m_base;
    float m_phi = 0.0f, m_omega = 0.0f;
    Mesh  m_platform, m_horses[COATS][2];
};
