// =============================================================================
//  HUD.h  -  Heads-up display: controls, status, ride info, interaction
//            prompt, messages, debug/demo panel (F1) and pause menu.
// =============================================================================
#pragma once
#include <set>
#include <string>
#include <vector>
#include "math/MathLib.h"

class TextRenderer;
struct ParkMap;

struct HudInfo {
    int   screenWidth = 1, screenHeight = 1;
    bool  showHelp = true, showDebug = false, paused = false, rayTracing = false;
    const char* shadingMode = "PHONG";
    const char* lightingMode = "DAY";
    const char* season = "SUMMER";
    const char* cameraMode = "WALK";
    int   balance = 0, tickets = 0;
    std::string prompt;
    // conversation with a visitor
    bool  talking = false, speechFinished = false, typing = false, cursorVisible = false;
    std::string speaker, speech, playerLine, question;      // playerLine = question asked, question = being typed
    int   visibleLetters = 0, selectedReply = 0;
    std::vector<std::string> replies;

    bool  soda = false;           // the snack is soda, otherwise popcorn
    int   snack = 0, teddies = 0, ridesTaken = 0, ridesTotal = 0;
    bool  aiming = false;                                   // can toss: bar with the power of the throw
    float power = 0.0f, idealPower = 0.5f;
    float photoFlash = 0.0f;
    const ParkMap* map = nullptr;                           // shown when not null
    vec3  mapPlayer, mapView;
    int   mapChoice = 0;                                    // selected with the arrow keys
    const std::set<std::string>* stamps = nullptr;          // rides already taken

    std::string message;
    float messageAlpha = 0.0f;

    bool  hasRide = false;
    std::string rideName, rideState, rideSpeed, rideExtra;

    // debug / demo mode
    float fps = 0.0f, frameMs = 0.0f;
    vec3  cameraPos;
    float yaw = 0.0f, pitch = 0.0f, fov = 70.0f, nearPlane = 0.1f, farPlane = 900.0f;
    int   drawCalls = 0, culledCells = 0, pointLights = 0, totalPointLights = 0, spotLights = 0;
    unsigned int triangles = 0, staticVertices = 0;
    std::string selectedObject;
    std::string rayTraceInfo;
};

class HUD {
public:
    void draw(TextRenderer& t, const HudInfo& info) const;

private:
    void drawMap(TextRenderer& t, const HudInfo& info, float s) const;
};
