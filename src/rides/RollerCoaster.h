// =============================================================================
//  RollerCoaster.h
// -----------------------------------------------------------------------------
//  The track is a closed Catmull-Rom spline (PathCurve) parameterised by arc
//  length s.  The train's motion is a small physics simulation along s:
//
//      ds/dt = v
//      dv/dt = -g * T.y  -  mu  -  k_drag * v^2        (free rolling)
//
//  where T.y is the vertical component of the unit tangent (slope).  This
//  makes the train slow down on climbs and accelerate on drops automatically.
//  Zones on the track override this:
//      station  : drive tyres push the train to 3 m/s        (STARTING)
//      lift hill: chain pulls at a constant lift speed       (STARTING)
//      free run : gravity physics only                       (RUNNING)
//      brakes   : v <= sqrt(2 * a_brake * d_remaining)       (STOPPING)
//  Each car is placed at s_i = s - i * spacing with the frame (tangent,
//  up, right incl. banking) of the curve -> it is oriented along the track.
// =============================================================================
#pragma once
#include "rides/Ride.h"
#include "anim/PathCurve.h"
#include "gfx/Mesh.h"

class StaticBatch;
class CollisionWorld;

class RollerCoaster : public Ride {
public:
    // offset: translation applied to the whole ride (track, station, supports)
    RollerCoaster(const vec3& offset, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return m_carCount * 4; }
    mat4 seatMatrix(int seat) const override;
    RiderFit riderFit(int) const override;
    float speedValue() const override { return m_velocity * 3.6f; }
    std::vector<vec3> trackPoints(float spacing) const { return m_track.points(spacing); }   // for the map
    const char* speedUnit() const override { return "km/h"; }
    void requestStart() override;
    void requestStop() override;
    void collectLights(std::vector<PointLight>& out, float night) const override;

    const char* phaseName() const;   // station / lift / free run / brakes
    float distance() const { return m_s; }
    bool isClimbing() const { return m_velocity > 0.1f && inLift(m_s); }   // pulled up by the chain

private:
    void buildTrack(StaticBatch& batch, CollisionWorld& collision);
    void buildStation(StaticBatch& batch, CollisionWorld& col);
    void buildCarMesh();
    mat4 carMatrix(int car) const;
    bool inLift(float s) const;
    void step(float dt);

    vec3 m_offset;
    PathCurve m_track;
    float m_s = 0.0f;          // arc-length position of the front car
    float m_velocity = 0.0f;   // m/s
    float m_stopS, m_liftStartS, m_liftEndS, m_brakeStartS;
    int   m_carCount;
    float m_carSpacing = 3.1f;   // wide enough that neighbouring cars never touch in tight turns
    int   m_phase = 0;

    Mesh m_carMesh, m_frontCarMesh;
};
