// =============================================================================
//  Application.h  -  Main loop: input -> simulation -> rendering
// -----------------------------------------------------------------------------
//  Camera modes:
//    WALK : first-person walking (collision, platforms, eye height)
//    FLY  : free camera without collision (alternate view mode, key C)
//    RIDE : camera attached to a ride seat - its position AND orientation are
//           taken from the seat's world matrix every frame (inherits the
//           motion of the Ferris-wheel cabin, coaster car, ...)
// =============================================================================
#pragma once
#include <memory>
#include <vector>
#include "app/GameContext.h"
#include "core/Platform.h"
#include "audio/AudioOutput.h"
#include "gfx/Lighting.h"
#include "gfx/PostProcess.h"
#include "gfx/Renderer.h"
#include "park/Park.h"
#include "people/Conversation.h"
#include "people/PlayerHands.h"
#include "raytracing/RayTracer.h"
#include "scene/Camera.h"
#include "ui/HUD.h"
#include "ui/TextRenderer.h"

// Sit: on a bench; Play: at the counter of the can toss, the mouse aims and throws
// Follow: with the eyes of somebody else, or behind that person; Chute: below the player's parachute
enum class CameraMode { Walk, Fly, Ride, Sit, Play, Follow, Chute };

class Application {
public:
    int run();

private:
    bool init();
    void shutdown();
    void createPark();
    void reloadAll();

    void handleGlobalKeys();
    void updateWalkOrFly(float dt);
    void updateRideCamera();
    void handleInteractionKeys();
    void updateSound(float dt);
    void render();
    void fillHud(HudInfo& info) const;

    void boardRide(Ride* ride, int seat);
    void leaveRide();
    void sitDown(const mat4& eye);
    void standUp();
    void updateSitting(float dt);
    void talkTo(int person);
    void updateConversation(float dt);
    void handleTalkKeys();
    ParkKnowledge parkKnowledge() const;
    void playCanToss();
    void leaveCanToss();
    void updateCanToss(float dt);
    void updateFireworks(float dt);
    void updateBalloon();
    void updatePopcorn(float dt);
    void stampRidePass(const Ride& ride);
    void travelTo(int place);       // walk to a place chosen on the map
    void takePhoto();
    void follow(int group, int who);          // see the park like somebody else
    void leaveFollow();
    void updateFollow(float dt);
    void jumpWithParachute();
    void updateChute(float dt);
    bool outOfBody() const { return m_mode == CameraMode::Follow || m_mode == CameraMode::Chute; }
    void setPaused(bool paused);

    Platform      m_platform;
    Renderer      m_renderer;
    PostProcess   m_post;
    AudioOutput   m_audio;
    TextRenderer  m_text;
    HUD           m_hud;
    RayTracer     m_rayTracer;
    Camera        m_camera;
    GameContext   m_ctx;
    std::unique_ptr<Park> m_park;
    DayNightCycle m_dayNight;
    SeasonCycle m_seasons;
    FrameLighting m_lighting;
    std::vector<PointLight> m_allPointLights;
    std::vector<SpotLight>  m_allSpotLights;

    CameraMode m_mode = CameraMode::Walk;
    CameraMode m_modeBeforeRide = CameraMode::Walk;
    vec3  m_feet;                 // player position on the ground
    float m_yaw = -90.0f, m_pitch = 0.0f;
    Ride* m_ride = nullptr;
    int   m_seat = 0;
    float m_rideYaw = 0.0f, m_ridePitch = 0.0f;

    // sitting on a bench: the camera glides between the standing and the sitting position
    mat4  m_benchEye;
    vec3  m_standEye;             // eye position before sitting down / after getting up
    float m_standYaw = 0.0f, m_standPitch = 0.0f;
    float m_seated = 0.0f;        // 0 = standing .. 1 = sitting
    bool  m_gettingUp = false;

    // following: 0 = visitors, 1 = people on the rides, 2 = parachutists, 3 = hot-air balloons
    static const int GROUPS = 4;
    int   groupSize(int group) const;
    int   m_group = 0, m_who[GROUPS] = {0, 0, 0, 0};
    bool  m_fromBehind = false;
    vec3  m_followView = vec3(0.0f, 0.0f, -1.0f), m_followUp = vec3(0.0f, 1.0f, 0.0f);
    bool  m_followStarts = true;  // no smoothing in the first frame
    std::string m_followName;

    Conversation m_talk;
    int   m_personInView = -1;    // somebody close enough to talk to
    bool  m_typing = false;       // the keyboard writes a question instead of moving the player
    std::string m_question;
    float m_faceTimer = 0.0f;     // the view turns to the face of the partner at the beginning

    // can toss
    bool  m_throwReady = false;   // the button was released since the game started
    bool  m_prizeGiven = false;
    std::string m_gameResult;

    PlayerHands m_hands;          // hold the popcorn
    bool  m_clickUsed = false;    // this click only gave the mouse back to the program

    ParkMap m_map;
    bool  m_showMap = false;
    int   m_mapChoice = 0;
    bool  m_photoWanted = false;
    float m_photoFlash = 0.0f;
    bool  m_showSeen = false;     // tonight's fireworks have started
    float m_showDelay = 0.0f;

    // walking: progress in steps (1 = one step), how much the view moves, footsteps so far
    float m_stride = 0.0f, m_walkAmount = 0.0f;
    SoundScene m_sound;
    bool  m_muted = false, m_trainWasStopped = true;
    vec3  m_lastEar;

    bool  m_paused = false, m_showHelp = true, m_showDebug = false, m_rayTracing = false;
    bool  m_hadFocus = true;
    bool  m_quit = false;
    float m_time = 0.0f;
    float m_fps = 0.0f, m_frameMs = 0.0f;
    int   m_lastDrawCalls = 0, m_lastCulled = 0;
    unsigned int m_lastTriangles = 0;
};
