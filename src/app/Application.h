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
#include "raytracing/RayTracer.h"
#include "scene/Camera.h"
#include "ui/HUD.h"
#include "ui/TextRenderer.h"

enum class CameraMode { Walk, Fly, Ride };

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
