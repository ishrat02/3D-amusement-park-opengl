// =============================================================================
//  TrainRide.h  -  Small park train on a stadium-shaped track
// -----------------------------------------------------------------------------
//  Motion along the track (arc length s, speed v):
//    STARTING : v += a_accel * dt              until v = v_cruise
//    RUNNING  : v = v_cruise
//    STOPPING : begins when the remaining distance d to the station stop point
//               equals the braking distance  d_brake = v^2 / (2 a_brake);
//               then a = v^2 / (2 d) -> the train stops exactly at the station
//  The train runs TRAIN_LAPS laps and then stops by itself (or earlier at the
//  next station pass when the player requests a stop).
//  Every vehicle uses the curve frame at its own position s_i, so the cars
//  follow the bends; wheels spin by angle = s / wheelRadius.
// =============================================================================
#pragma once
#include "rides/Ride.h"
#include "anim/PathCurve.h"
#include "gfx/Mesh.h"

class StaticBatch;
class CollisionWorld;

class TrainRide : public Ride {
public:
    TrainRide(const vec3& center, StaticBatch& batch, CollisionWorld& collision);

    void update(float dt) override;
    void draw(Renderer& r) const override;
    int  seatCount() const override { return m_carCount * 4; }
    mat4 seatMatrix(int seat) const override;
    float speedValue() const override { return m_velocity * 3.6f; }
    std::vector<vec3> trackPoints(float spacing) const { return m_track.points(spacing); }   // for the map
    const char* speedUnit() const override { return "km/h"; }
    void requestStart() override;
    void requestStop() override;
    void collectLights(std::vector<PointLight>& out, float night) const override;
    int lapsRemaining() const;
    std::vector<vec3> benches;       // on the platform, facing the track

private:
    void buildTrack(StaticBatch& batch, CollisionWorld& col);
    void buildMeshes();
    float vehicleCenter(int index) const;   // arc length of vehicle centre (0 = locomotive)
    float vehicleLength(int index) const;

    vec3  m_center;
    PathCurve m_track;
    float m_s;               // front of the locomotive
    float m_velocity = 0.0f;
    float m_stopS;
    float m_travelled = 0.0f;
    float m_targetDistance = 0.0f;
    int   m_carCount;
    Mesh  m_locoMesh, m_carMesh, m_wheelMesh;
};
