// =============================================================================
//  Crowd.h  -  Visitors of the park
// -----------------------------------------------------------------------------
//  Walkers  follow a graph of way points laid over the paths. Steering is the sum
//           of a "go to the target" velocity and a separation velocity that keeps
//           people (and the player) apart. Companions follow a leader. At the end
//           of a path (ride entrance, popcorn shop) people stop and look.
//  Sitters  sit on benches or stand at a fixed place (popcorn seller).
//  Riders   sit in the rides: their matrix is  M_seat(t) * M_local, so they inherit
//           the complete motion of the cabin / car / ship / chair.
//
//  Level of detail: every figure exists in four resolutions; the finest one (with
//  eyelids and fingers) is only drawn within a few metres. One draw call per person.
// =============================================================================
#pragma once
#include <functional>
#include <memory>
#include <vector>
#include "app/GameContext.h"
#include "people/Person.h"

class Renderer;
class Ride;

// Somebody the player can talk to
struct Visitor {
    int  id = -1;
    bool female = false, child = false, elder = false, seller = false, sitting = false;
    int  company = 0, childrenAlong = 0;                // people walking together with this visitor
};

// What the partner of the player is doing at the moment (see Conversation)
struct Speech {
    int   person = -1;
    float mouth = 0.0f, mood = 0.0f;                    // 0 = closed .. 1 = open; 0 = serious .. 1 = laughing
    bool  speaking = false, pointing = false;
    vec3  target;                                       // the place shown to the player
    float since = 0.0f;                                 // seconds since the start of the sentence
};

class Crowd {
public:
    explicit Crowd(const GameContext& ctx) : m_ctx(ctx) {}

    // ---- setup (done by the Park) ----
    // Way point at (x, z); people pass within 'spread' metres of it.
    int  addNode(float x, float z, float spread);
    void connect(int a, int b);
    void addObstacle(const vec3& center, float radius);  // round object close to the way points
    void setGroundHeight(const std::function<float(float, float)>& f) { m_ground = f; }
    void addSitting(const mat4& eye);                   // seat given by the eye position (looks along -Z)
    void addStanding(const vec3& pos, float yaw);       // yaw 0 looks along -Z
    // Fills about cfg.riderFill of the seats (including Ride::companionSeats).
    void addRiders(const Ride* ride, float seatOffsetY, bool showShins, bool raiseArms);
    void populate(int walkers);                         // call after the graph is complete

    // ---- per frame ----
    void update(float dt, const vec3& playerPos);
    void draw(Renderer& r) const;
    // Pushes the player out of the people standing in the way.
    vec3 resolvePlayer(const vec3& pos, float radius) const;

    // ---- conversations ----
    // Person in the middle of the view within 'reach' metres, or -1. The popcorn seller stands
    // behind the counter and is addressed by seller().
    int  personInView(const vec3& eye, const vec3& view, float reach) const;
    int  seller() const { return m_seller; }
    Visitor visitor(int id) const;
    vec3 facePosition(int id) const;
    void setSpeech(const Speech& s);

    int walkerCount() const { return (int)m_walkers.size(); }
    vec3 walkerPosition(int i) const { return m_walkers[i].pos; }

private:
    // What makes a figure look alive: blinking, glances, looking at the player, waving
    struct Attention {
        float yaw = 0.0f, pitch = 0.0f;                 // direction of the head, relative to the body
        float eyeYaw = 0.0f, eyePitch = 0.0f;
        float interest = 0.0f;                          // 0 = looks around, 1 = looks at the player
        float wave = -1.0f, pause = 0.0f;               // time since the start of the wave, time until the next one
    };
    struct Node { vec3 pos; float spread; std::vector<int> next; };
    struct Walker {
        vec3  pos, vel, target;
        float yaw = 0.0f, phase = 0.0f, amount = 0.0f;  // facing, walk cycle, 0 = standing .. 1 = walking
        float speed = 1.2f, size = 1.0f, wait = 0.0f;
        int   from = -1, to = -1;                       // current edge of the graph
        int   leader = -1;                              // >= 0: companion of that walker
        float side = 0.0f;                              // place beside the leader (m)
        int   model = 0;
        float gaze = 0.0f;                              // random phase for looking around
        Attention mind;
        PosedBones bones;
    };
    struct Fixed { mat4 root; vec3 pos; int model; bool sitting; float gaze; PosedBones bones; Attention mind; float yaw; };
    struct Rider { const Ride* ride; int seat; bool mainSeat; mat4 local; int model; bool shins, raiseArms; };

    void buildModels();
    void chooseNext(Walker& w);
    int  nextModel(bool child = false);
    static int detailFor(const Renderer& r, float dist);
    mat4 walkerMatrix(const Walker& w) const;
    void bringToLife(Pose& p, Attention& a, const vec3& eye, float bodyYaw, float habit, bool canWave, bool listens, float dt) const;
    bool looksAway() const;                             // glances at the place shown to the player
    void chat(Pose& p, size_t walker) const;
    void converse(Pose& p, Attention& a, int id, const vec3& eye, float bodyYaw, float dt);
    void updatePoses(float dt);                         // bones of all people close enough to be seen

    const GameContext& m_ctx;
    std::vector<std::unique_ptr<PersonModel> > m_models;
    std::vector<Node> m_nodes;
    struct Obstacle { vec3 center; float radius; };
    std::vector<Obstacle> m_obstacles;
    std::vector<Walker> m_walkers;
    std::vector<Fixed> m_fixed;
    std::vector<Rider> m_riders;
    struct Traits { bool female, elder; };
    std::vector<Traits> m_traits;                       // of every model
    int    m_seller = -1;                               // person numbers: first the walkers, then the others
    Speech m_speech;                                    // of the partner of the player ...
    int    m_partner = -1;                              // ... who stays the partner until the arms are down again
    float  m_talk = 0.0f, m_gesture = 0.0f, m_point = 0.0f;       // fade in and out, 0..1
    float  m_bearing = 0.0f;
    PosedBones m_riderBones[2];                         // [arms up], the same for all passengers
    std::function<float(float, float)> m_ground;
    Random m_rng{4711};
    int   m_adults = 0, m_lastModel = 0, m_lastChild = 0;
    vec3  m_viewer;
    float m_time = 0.0f;
};
