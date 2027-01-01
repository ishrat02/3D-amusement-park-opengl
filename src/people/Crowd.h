// =============================================================================
//  Crowd.h  -  Visitors of the park
// -----------------------------------------------------------------------------
//  Walkers  follow a graph of way points laid over the paths. Steering is the sum
//           of a "go to the target" velocity and a separation velocity that keeps
//           people (and the player) apart. Companions follow a leader. At the end
//           of a path (ride entrance, popcorn shop) people stop and look.
//  Sitters  sit on benches or stand at a fixed place (popcorn seller).
//  Popcorn  walkers stop at the shop, take a box from the counter, eat while they walk on
//           and carry the empty box to the next litter bin.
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
#include "park/Popcorn.h"
#include "people/Person.h"
#include "rides/Ride.h"

class Renderer;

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
    explicit Crowd(const GameContext& ctx) : m_ctx(ctx) { m_popcorn.build(); }
    ~Crowd();

    // Scarves, woollen hats, long sleeves and trousers. cold = 0 .. 1; not everybody changes at the same moment.
    // The warm clothes are modelled in the background when they are needed for the first time (wait: right now).
    void dressFor(float cold, bool wait = false);

    // ---- setup (done by the Park) ----
    // Way point at (x, z); people pass within 'spread' metres of it.
    int  addNode(float x, float z, float spread);
    void connect(int a, int b);
    void addObstacle(const vec3& center, float radius);  // round object close to the way points
    // Pushes a person (position, radius) out of fences, booths, benches ...
    void setSolids(const std::function<vec3(const vec3&, float)>& f) { m_solid = f; }
    void setGroundHeight(const std::function<float(float, float)>& f) { m_ground = f; }
    void addSitting(const mat4& eye);                   // seat given by the eye position (looks along -Z)
    void addStanding(const vec3& pos, float yaw);       // yaw 0 looks along -Z
    // Fills about cfg.riderFill of the seats (including Ride::companionSeats).
    struct RidingPose { const Ride* ride; RiderPose kind; bool cheers; Pose pose; PosedBones bones, cheering; };
    // Figure in a seat: hips relative to Ride::seatMatrix(), and the pose that fits to bars, wheel and leg room
    static mat4 hipsInSeat(const Ride& ride) { return translate(0.0f, ride.riderOffsetY - PersonModel::HIP_TO_EYE, 0.05f); }
    static RidingPose poseFor(const Ride* ride, const RiderFit& fit, bool raiseArms);
    void addRiders(Ride* ride, bool showShins, bool raiseArms);
    void populate(int walkers);                         // call after the graph is complete
    void setPopcornShop(int node, const vec3& counter) { m_shop = node; m_counter = counter; }
    void addBin(const vec3& pos) { m_bins.push_back(pos); }
    int  binNear(const vec3& pos, float reach) const;   // closest litter bin or -1
    void throwBox(const vec3& from, int bin, bool cup = false);         // an empty box flies in an arc into the bin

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

    // ---- seeing the park through the eyes of somebody else ----
    struct Eyes { mat4 head; vec3 chest; float yaw; bool rides; std::string where; };       // head: origin between the eyes; yaw of the body
    Eyes walkerEyes(int i) const;
    int  riderCount() const { return (int)m_riders.size(); }
    Eyes riderEyes(int i) const;
    void drawFigure(Renderer& r, int model, const mat4& hips, const PosedBones& bones) const;       // standing figure, M = hip joints

    const PopcornModel& popcorn() const { return m_popcorn; }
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
    // Box of popcorn or cup of soda
    struct Snack {
        float fill = -1.0f;                             // < 0 = no box, 0 .. 1 = popcorn left
        Snacking arms;
        float pause = 2.0f, chew = 0.0f;                // time until the next bite, time of chewing
        float order = 99.0f;                            // seconds since the hand reaches for a box on the counter
        float drop = 99.0f;                             // seconds since the hand moves the empty box over a litter bin
        bool  released = false;                         // lets go in this frame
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
        Snack snack;
        int   bin = -1;                                 // litter bin this person walks to
        float binTime = 0.0f, binPause = 0.0f;
    };
    struct Fixed { mat4 root; vec3 pos; int model; bool sitting; float gaze; PosedBones bones; Attention mind; float yaw; Snack snack; int bin; };
    struct Rider { const Ride* ride; int seat; bool mainSeat; mat4 local; int model; bool shins, raiseArms; int pose; };

    void buildModels();
    static std::vector<PersonStyle> styles();
    const PersonModel& figure(int model) const;
    static unsigned long __stdcall sculptWarm(void* crowd);
    void chooseNext(Walker& w);
    int  nextModel(bool child = false);
    static int detailFor(const Renderer& r, float dist);
    mat4 walkerMatrix(const Walker& w) const;
    void bringToLife(Pose& p, Attention& a, const vec3& eye, float bodyYaw, float habit, bool canWave, bool listens, float dt) const;
    bool looksAway() const;                             // glances at the place shown to the player
    void chat(Pose& p, size_t walker) const;
    void converse(Pose& p, Attention& a, int id, const vec3& eye, float bodyYaw, bool handFull, float dt);
    void snack(Pose& p, Snack& s, bool child, bool mayBite, float dt);
    void lookForBin(Walker& w, float dt);
    vec3 walkToBin(Walker& w, float& idleYaw, float dt);       // returns the wanted velocity
    void drawSnack(Renderer& r, const mat4& root, const PosedBones& bones, const Snack& s, float dist) const;
    void updatePoses(float dt);                         // bones of all people close enough to be seen

    const GameContext& m_ctx;
    std::vector<std::unique_ptr<PersonModel> > m_models, m_warmModels;
    std::vector<PersonShape> m_warmShapes;             // made by another thread, then copied to the graphics card
    void* m_tailor = nullptr;                           // ... this one
    float m_cold = 0.0f;
    std::vector<Node> m_nodes;
    struct Obstacle { vec3 center; float radius; };
    std::vector<Obstacle> m_obstacles;
    std::vector<Walker> m_walkers;
    std::vector<Fixed> m_fixed;
    std::vector<Rider> m_riders;
    PopcornModel m_popcorn;
    std::vector<vec3> m_bins;
    struct Flight { vec3 from, to; float t, duration; bool cup; };
    std::vector<Flight> m_flights;                      // empty boxes in the air
    int  m_shop = -1;                                   // way point in front of the popcorn counter
    vec3 m_counter;
    struct Traits { bool female, elder, skirt; };
    std::vector<Traits> m_traits;                       // of every model
    int    m_seller = -1;                               // person numbers: first the walkers, then the others
    Speech m_speech;                                    // of the partner of the player ...
    int    m_partner = -1;                              // ... who stays the partner until the arms are down again
    float  m_talk = 0.0f, m_gesture = 0.0f, m_point = 0.0f;       // fade in and out, 0..1
    float  m_bearing = 0.0f;
    std::vector<RidingPose> m_riderPoses;
    std::function<float(float, float)> m_ground;
    std::function<vec3(const vec3&, float)> m_solid;
    Random m_rng{4711};
    int   m_adults = 0, m_lastModel = 0, m_lastChild = 0;
    vec3  m_viewer;
    float m_time = 0.0f;
};
