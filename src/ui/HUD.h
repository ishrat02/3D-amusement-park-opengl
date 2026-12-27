// =============================================================================
//  HUD.h  -  Heads-up display: controls, status, ride info, interaction
//            prompt, messages, debug/demo panel (F1) and pause menu.
// =============================================================================
#pragma once
#include <string>
#include "math/MathLib.h"

class TextRenderer;

struct HudInfo {
    int   screenWidth = 1, screenHeight = 1;
    bool  showHelp = true, showDebug = false, paused = false, rayTracing = false;
    const char* shadingMode = "PHONG";
    const char* lightingMode = "DAY";
    const char* cameraMode = "WALK";
    int   balance = 0, tickets = 0;
    std::string prompt;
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
};
