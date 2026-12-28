// =============================================================================
//  DropTower.h  -  Free fall tower
// -----------------------------------------------------------------------------
//  The carriage is a point mass on a vertical line, h = height above the station:
//     LIFT   the cable pulls with constant speed, soft start and stop
//     HOLD   waits at the top for a few seconds - nobody knows how long
//     FALL   nothing holds the carriage:  a = -g + c v^2
//     BRAKE  magnets and copper fins. The braking force of eddy currents grows with
//            the speed (F = k v), so the brake needs no contact and cannot fail:
//                a = min(k |v|, a_max) - g      ->  v approaches g / k
//     LAND   the cable lowers the carriage onto the cushions
//  Weight felt by the passengers:  G = 1 + a / g   (0 = weightless)
// =============================================================================
#pragma once
#include "gfx/Mesh.h"
#include "rides/Ride.h"

class StaticBatch;
class CollisionWorld;

class DropTower : public Ride {
public:
    DropTower(const vec3& basePosition, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return SEATS; }
    mat4 seatMatrix(int seat) const override;
    RiderPose riderPose(int) const override { return RiderPose::Harness; }
    void requestStart() override;
    void requestStop() override;
    float speedValue() const override { return std::fabs(m_v) * 3.6f; }
    const char* speedUnit() const override { return "km/h"; }
    void collectLights(std::vector<PointLight>& out, float night) const override;

    float height() const { return m_h; }
    float weight() const { return m_weight; }          // G
    const char* phaseName() const;

private:
    enum class Phase { Station, Lift, Hold, Fall, Brake, Land };
    static const int SEATS = 12;

    void buildStatic(StaticBatch& batch, CollisionWorld& col);
    void buildCarriage();
    void step(float dt);

    vec3  m_base;
    float m_top;                    // highest position of the carriage
    float m_brakeHeight;            // the magnets begin here
    Phase m_phase = Phase::Station;
    float m_h = 0.0f, m_v = 0.0f, m_weight = 1.0f, m_timer = 0.0f, m_time = 0.0f;
    int   m_dropsLeft = 0;
    Random m_rng{99};
    Mesh  m_carriage;
};
