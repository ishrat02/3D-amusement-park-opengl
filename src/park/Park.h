// =============================================================================
//  Park.h  -  The whole amusement park: layout, rides, buildings, lights and
//             interactive objects.
// -----------------------------------------------------------------------------
//  Park layout (top view, -Z = north, the entrance is in the south):
//
//            z=-73 +------------------------------------------------+
//                  | FERRIS WHEEL     PARK TRAIN         ROLLER     |
//                  | (-38,-42)        (-2,-50)           COASTER    |
//                  |========= north path (z=-24) ====    (24..52)   |
//                  | CHAIR SWING  SKY DROP | CAROUSEL       |       |
//                  | (-33,-5)     (-12,-9) | (12,-7)     station    |
//                  |                central plaza (0,18)            |
//                  |========= main east-west path (z=18) ===========|
//                  | PIRATE SHIP  DEMO  |  POPCORN                  |
//                  | (-34,30)  (-14,32) |  (13,34)     BUMPER CARS  |
//                  |                    | TEA CUPS (22,39) (43,35)  |
//            z=46  +---------- ENTRANCE GATE (0,46) ----------------+
//                             road + parking (z = 56..88)
// =============================================================================
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "app/GameContext.h"
#include "gfx/Lighting.h"
#include "park/Balloons.h"
#include "park/CanToss.h"
#include "park/Door.h"
#include "park/Fireworks.h"
#include "park/Parachutes.h"
#include "people/Crowd.h"
#include "scene/Collision.h"
#include "scene/Interaction.h"
#include "scene/StaticBatch.h"
#include "scene/Grass.h"
#include "scene/Vegetation.h"

class Renderer;
class Ride;
class FerrisWheel;
class RollerCoaster;
class PirateShip;
class ChairSwing;
class TrainRide;
class Carousel;
class DropTower;
class BumperCars;
class TeaCups;

// Plan of the park, seen from above (x = east, z = south)
struct ParkMap {
    struct Place { std::string name; vec3 position; vec3 arrival; float yaw; };   // arrival = where a visitor is put down
    std::vector<Place> places;
    std::vector<vec4>  paths;            // minX, minZ, maxX, maxZ
    std::vector<vec3>  coaster, railway; // points along the tracks
    vec4 fence;
    vec3 fountain;
};

class Park {
public:
    explicit Park(GameContext& context);
    ~Park();

    void update(float dt, const vec3& playerPos);
    void draw(Renderer& r) const;
    void drawParachutes(Renderer& r, const PlayerHands& hands) const { m_parachutes.draw(r, m_crowd, hands); }
    const std::vector<PointLight>& streetLights() const { return m_nightLights; }
    void drawRoofs(Renderer& r) const;                // everything that keeps the snow off
    void drawTransparent(Renderer& r) const;          // water in the air, fireworks: after the sky
    void collectLights(std::vector<PointLight>& points, std::vector<SpotLight>& spots, float night) const;

    CollisionWorld& collision() { return m_collision; }
    Crowd& crowd() { return m_crowd; }
    InteractionSystem& interactions() { return m_interactions; }
    const std::vector<Ride*>& rides() const { return m_rides; }
    Ride* nearestRide(const vec3& p, float maxDistance) const;
    FerrisWheel* ferrisWheel() const { return m_ferris.get(); }
    RollerCoaster* rollerCoaster() const { return m_coaster.get(); }
    PirateShip* pirateShip() const { return m_pirate.get(); }
    TrainRide* train() const { return m_train.get(); }
    vec3 popcornShopPosition() const { return vec3(13.0f, 0.0f, 30.2f); }
    BumperCars* bumperCars() const { return m_bumpers.get(); }
    Balloons& balloons() { return m_balloons; }
    const Balloons& balloons() const { return m_balloons; }
    CanToss& canToss() { return m_canToss; }
    Parachutes& parachutes() { return m_parachutes; }
    const Parachutes& parachutes() const { return m_parachutes; }
    const Crowd& crowd() const { return m_crowd; }
    const CanToss& canToss() const { return m_canToss; }
    Fireworks& fireworks() { return m_fireworks; }
    const Fireworks& fireworks() const { return m_fireworks; }
    // Places and paths for the map of the park
    void describeMap(ParkMap& map) const;
    const vec3& fountainPosition() const { return m_fountainPos; }
    bool isPaved(float x, float z) const { return pathHeight(x, z) > 0.0f || m_collision.groundHeight(x, z) > 0.0f; }

    vec3  playerStart() const { return vec3(0.0f, 0.0f, 62.0f); }
    float playerStartYaw() const { return -90.0f; }
    bool  gateOpen() const { return m_gateLeft.isOpen(); }
    unsigned int staticVertexCount() const { return m_static.vertexCount() + m_flat.vertexCount(); }
    int   staticCellCount() const { return m_static.cellCount() + m_flat.cellCount(); }

private:
    struct BenchPlace { vec3 pos; float yaw; float freeX; };      // freeX = place for the player, from the middle

    // ---- layout (ParkLayout.cpp) ----
    void buildGround();
    void buildPaths();
    void buildFence();
    void buildEntrance();
    void buildPlaza();
    void buildFountainWater(const vec3& center);
    void buildPopcornShop();
    void buildCanToss();
    void buildBalloonStand();
    void buildShadingDemo();
    void buildStreetLights();
    void buildScenery();
    void buildOutside();
    void buildRideDecorations();
    void buildPeople();
    float pathHeight(float x, float z) const;   // surface height of the paths (0 = grass)
    static vec4 parkBounds();                   // fence: minX, minZ, maxX, maxZ
    static float grassVariation(float x, float z);    // brightness of the lawn
    void addPath(float minX, float minZ, float maxX, float maxZ);
    bool isFree(float x, float z, float margin) const;
    void reserve(float minX, float minZ, float maxX, float maxZ);

    vec3 keepClear(const vec3& p, float dt) const;        // pushes a parachute away from the tall rides

    // ---- interactions (Park.cpp) ----
    void registerInteractions();
    void addTicketBooth(Ride* ride, const vec3& pos, float yaw, const vec3& roofColor);
    void addBoardingPoint(Ride* ride);
    void addBenchSeats();
    mat4 benchMatrix(const BenchPlace& p) const;      // -Z = direction in which people look

    GameContext& m_ctx;
    StaticBatch m_static;
    StaticBatch m_flat;       // grass, paths, road: nothing lies below them, so they cast no shadow
    Vegetation m_plants;      // trees and bushes
    Grass m_grass;
    CollisionWorld m_collision;
    InteractionSystem m_interactions;

    std::unique_ptr<FerrisWheel> m_ferris;
    std::unique_ptr<RollerCoaster> m_coaster;
    std::unique_ptr<PirateShip> m_pirate;
    std::unique_ptr<ChairSwing> m_swing;
    std::unique_ptr<TrainRide> m_train;
    std::unique_ptr<Carousel> m_carousel;
    std::unique_ptr<DropTower> m_tower;
    std::unique_ptr<BumperCars> m_bumpers;
    std::unique_ptr<TeaCups> m_cups;
    std::vector<Ride*> m_rides;

    Door m_gateLeft, m_gateRight;
    Crowd m_crowd;

    Balloons  m_balloons;
    CanToss   m_canToss;
    Fireworks m_fireworks;
    Parachutes m_parachutes;
    std::vector<vec3> m_trackPoints;                     // of the roller coaster, parachutes keep away from them
    Mesh  m_waterfallMesh;    // transparent: sheets of water, jets, drops, foam
    vec3  m_fountainPos;

    // shading demo (low-poly spheres lit by an orbiting light)
    Mesh  m_demoLightMesh;
    Mesh  m_flakes;           // snow, falling leaves, petals
    float m_demoAngle = 0.0f;
    bool  m_demoOrbit = true;

    std::vector<PointLight> m_nightLights;   // street lights, lamps (switched on at night)
    std::vector<PointLight> m_alwaysLights;  // lights that are on day and night
    std::vector<SpotLight>  m_nightSpots;
    std::vector<SpotLight>  m_alwaysSpots;

    struct Rect { float minX, minZ, maxX, maxZ; };
    std::vector<Rect> m_reserved;            // areas where no trees may be placed
    struct PathArea { Rect area; float y; };
    std::vector<PathArea> m_paths;
    std::vector<BenchPlace> m_benches;
    std::vector<vec3> m_bins;
    mat4  m_popcornKettle;    // opening of the kettle in the popcorn machine
    float m_time = 0.0f;
};
