// =============================================================================
//  Config.h  -  ALL tweakable parameters of the project in ONE place.
// -----------------------------------------------------------------------------
//  Every value below has a default here AND can be overridden at runtime in
//  "config.ini" (project root).  Press F5 while the program runs to reload
//  config.ini + shaders and rebuild the park, so a changed value (ride speed,
//  light intensity, shininess, camera speed, ...) is visible immediately.
// =============================================================================
#pragma once
#include <string>

struct Config {
    // ---------------------------------------------------------- window -------
    float windowWidth        = 1600;
    float windowHeight       = 900;
    float vsync              = 1;      // 1 = on, 0 = off
    float msaaSamples        = 4;      // multisample anti-aliasing

    // ---------------------------------------------------------- camera -------
    float fov                = 70.0f;  // vertical field of view (degrees)
    float nearPlane          = 0.1f;   // near clipping plane (m)
    float farPlane           = 900.0f; // far clipping plane (m)
    float cameraSpeed        = 5.5f;   // walking speed (m/s)
    float sprintMultiplier   = 2.2f;   // SHIFT speed multiplier
    float flySpeed           = 18.0f;  // free-fly camera speed (m/s)
    float mouseSensitivity   = 0.10f;  // degrees per mouse pixel
    float cameraBob          = 1.0f;   // movement of the view while walking and shaking on rides (0 = off)
    float playerEyeHeight    = 1.70f;  // eye height above ground (m)
    float playerRadius       = 0.35f;  // collision radius (m)
    float interactDistance   = 3.5f;   // default interaction radius (m)

    // -------------------------------------------------------- lighting -------
    float sunIntensity       = 2.2f;   // I_l of the directional sun light
    float ambientIntensity   = 0.72f;  // I_a during the day
    float moonIntensity      = 0.30f;  // directional light at night
    float nightAmbient       = 0.22f;  // I_a at night
    float sunAzimuth         = 215.0f; // compass direction of the sun (degrees)
    float sunElevation       = 50.0f;  // sun height above horizon (degrees)
    float streetLightIntensity = 6.0f; // point light intensity of lamps
    float streetLightRadius  = 16.0f;  // point light range (m)
    float spotLightIntensity = 18.0f;  // spot light intensity
    float specularScale      = 1.0f;   // global multiplier for k_s
    float shininessScale     = 1.0f;   // global multiplier for n (shininess)
    float exposure           = 1.0f;   // tone-mapping exposure
    float fogDensityDay      = 0.0040f;
    float fogDensityNight    = 0.0070f;
    float bloom              = 1.4f;   // strength of the glow around lights (0 = off)
    float ambientOcclusion   = 1.0f;   // darkening of corners and contact areas (0 = off)
    float grassBlades        = 1.0f;   // density of the lawn around the camera (0 = flat ground)
    float wind               = 1.0f;   // movement of trees and flags (0 = calm)
    float season             = 1;      // at the start: 0 = spring, 1 = summer, 2 = autumn, 3 = winter
    float dayNightTransition = 14.0f;  // seconds from day to night (sunset, moonrise)

    // --------------------------------------------------------- shadows -------
    float shadowMapSize      = 4096;   // depth texture resolution
    float shadowBias         = 0.00005f;
    float shadowNormalOffset = 0.06f;  // world-space normal offset (m)
    float shadowNearArea     = 14.0f;  // half-size of the sharp shadow box around the viewer (m)
    float shadowArea         = 100.0f; // half-size of the sun's orthographic box (m)

    // ------------------------------------------------------- materials -------
    float metalShininess     = 96.0f;
    float paintShininess     = 40.0f;
    float plasticShininess   = 56.0f;
    float woodShininess      = 10.0f;
    float glassShininess     = 180.0f;
    float concreteShininess  = 6.0f;
    float grassShininess     = 4.0f;
    float surfaceDetail      = 1.0f;   // procedural patterns: 0 = plain colours, 1 = full
    float surfaceBump        = 1.0f;   // bump height of the patterns (Phong shading only)

    // ----------------------------------------------------------- sound -------
    float soundVolume        = 0.6f;   // 0 = silent

    // --------------------------------------------------------- physics -------
    float gravity            = 9.81f;
    float rideRunTime        = 40.0f;  // seconds at full speed before auto-stop (0 = manual)

    // ---------------------------------------------------- ferris wheel -------
    float ferrisRadius       = 15.0f;  // FERRIS_WHEEL_RADIUS (m)
    float ferrisCabins       = 12;     // number of cabins
    float ferrisMaxSpeed     = 5.0f;   // degrees per second at full speed
    float ferrisStartTime    = 6.0f;   // seconds to accelerate
    float ferrisStopTime     = 8.0f;   // seconds to decelerate

    // ---------------------------------------------------- roller coaster -----
    float coasterLiftSpeed   = 4.0f;   // chain-lift speed (m/s)
    float coasterLaunchAccel = 1.2f;   // station tyre acceleration (m/s^2)
    float coasterFriction    = 0.25f;  // rolling friction deceleration (m/s^2)
    float coasterDrag        = 0.0012f;// air drag coefficient (1/m)
    float coasterBrakeDecel  = 3.0f;   // magnetic brake deceleration (m/s^2)
    float coasterMaxBank     = 40.0f;  // max banking angle in curves (degrees)
    float coasterCars        = 3;

    // ------------------------------------------------------ pirate ship ------
    float pirateMaxAmplitude = 70.0f;  // degrees
    float pirateArmLength    = 8.0f;   // pivot -> hull distance (pendulum length)
    float pirateStartTime    = 20.0f;  // seconds to pump up to full amplitude
    float pirateStopTime     = 16.0f;  // seconds to brake to rest

    // ------------------------------------------------------ chair swing ------
    float swingMaxRPM        = 11.0f;  // rotations per minute at full speed
    float swingArmRadius     = 5.0f;   // radius of chain attachment (m)
    float swingChainLength   = 5.0f;   // chain length (m)
    float swingChairs        = 16;
    float swingStartTime     = 10.0f;
    float swingStopTime      = 12.0f;
    float swingLiftHeight    = 2.5f;   // how far the rotating top rises (m)
    float swingTiltDegrees   = 6.0f;   // wobble tilt of rotating top

    // ------------------------------------------------------------ train ------
    float trainCruiseSpeed   = 6.0f;   // m/s
    float trainAccel         = 0.8f;   // m/s^2
    float trainBrakeDecel    = 0.9f;   // m/s^2
    float trainLaps          = 2;
    float trainCars          = 3;

    // ------------------------------------------------- smaller rides ---------
    float carouselRPM        = 4.5f;   // turns per minute at full speed
    float towerHeight        = 35.0f;  // height of the drop tower (m)
    float bumperSpeed        = 3.2f;   // top speed of a bumper car (m/s)
    float bumperRunTime      = 90.0f;  // seconds until the power is switched off
    float teaCupsRPM         = 5.0f;   // big platform; the turntables are twice as fast

    // ----------------------------------------------------------- people ------
    float visitors           = 40;     // people walking through the park (0 = none)
    float riderFill          = 0.65f;  // share of the ride seats that is occupied (0..1)

    // ------------------------------------------------------------ doors ------
    float doorOpenTime       = 1.2f;   // seconds for a door to open
    float gateOpenTime       = 2.5f;   // seconds for the entrance gate

    // ---------------------------------------------------------- economy ------
    float startBalance       = 1000;
    float priceCoaster       = 150;
    float priceFerris        = 100;
    float pricePirate        = 100;
    float priceSwing         = 80;
    float priceTrain         = 60;
    float priceCarousel      = 60;
    float priceTower         = 120;
    float priceBumperCars    = 80;
    float priceTeaCups       = 70;
    float priceBalloon       = 10;
    float pricePopcorn       = 20;
    float priceSoda          = 15;
    float priceCanToss       = 20;
    float topUpAmount        = 500;

    // ------------------------------------------------------ ray tracing ------
    float rtMaxBounces       = 3;      // reflection depth of the ray-tracing demo
};

extern Config cfg;

// Loads key = value pairs from an ini file into cfg. Returns false if missing.
bool loadConfig(const std::string& path);
