#include "core/Config.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <string>

Config cfg;

namespace {
struct ConfigEntry { const char* key; float* value; };

// Maps the UPPER_CASE names used in config.ini to the fields of cfg.
int buildTable(ConfigEntry* t) {
    int n = 0;
#define ENTRY(KEY, FIELD) t[n].key = KEY; t[n].value = &cfg.FIELD; ++n;
    ENTRY("WINDOW_WIDTH", windowWidth)            ENTRY("WINDOW_HEIGHT", windowHeight)
    ENTRY("VSYNC", vsync)                         ENTRY("MSAA_SAMPLES", msaaSamples)
    ENTRY("FOV", fov)                             ENTRY("NEAR_PLANE", nearPlane)
    ENTRY("FAR_PLANE", farPlane)                  ENTRY("CAMERA_SPEED", cameraSpeed)
    ENTRY("SPRINT_MULTIPLIER", sprintMultiplier)  ENTRY("FLY_SPEED", flySpeed)
    ENTRY("MOUSE_SENSITIVITY", mouseSensitivity)  ENTRY("PLAYER_EYE_HEIGHT", playerEyeHeight)
    ENTRY("PLAYER_RADIUS", playerRadius)          ENTRY("INTERACT_DISTANCE", interactDistance)
    ENTRY("SUN_INTENSITY", sunIntensity)          ENTRY("AMBIENT_INTENSITY", ambientIntensity)
    ENTRY("MOON_INTENSITY", moonIntensity)        ENTRY("NIGHT_AMBIENT", nightAmbient)
    ENTRY("SUN_AZIMUTH", sunAzimuth)              ENTRY("SUN_ELEVATION", sunElevation)
    ENTRY("STREETLIGHT_INTENSITY", streetLightIntensity)
    ENTRY("STREETLIGHT_RADIUS", streetLightRadius)
    ENTRY("SPOTLIGHT_INTENSITY", spotLightIntensity)
    ENTRY("SPECULAR_SCALE", specularScale)        ENTRY("SHININESS_SCALE", shininessScale)
    ENTRY("EXPOSURE", exposure)
    ENTRY("FOG_DENSITY_DAY", fogDensityDay)       ENTRY("FOG_DENSITY_NIGHT", fogDensityNight)
    ENTRY("BLOOM", bloom)                         ENTRY("AMBIENT_OCCLUSION", ambientOcclusion)
    ENTRY("GRASS_BLADES", grassBlades)
    ENTRY("SEASON", season)
    ENTRY("WIND", wind)
    ENTRY("DAY_NIGHT_TRANSITION", dayNightTransition)
    ENTRY("SHADOW_MAP_SIZE", shadowMapSize)       ENTRY("SHADOW_BIAS", shadowBias)
    ENTRY("SHADOW_NORMAL_OFFSET", shadowNormalOffset)
    ENTRY("SHADOW_AREA", shadowArea)             ENTRY("SHADOW_NEAR_AREA", shadowNearArea)
    ENTRY("METAL_SHININESS", metalShininess)      ENTRY("PAINT_SHININESS", paintShininess)
    ENTRY("PLASTIC_SHININESS", plasticShininess)  ENTRY("WOOD_SHININESS", woodShininess)
    ENTRY("GLASS_SHININESS", glassShininess)      ENTRY("CONCRETE_SHININESS", concreteShininess)
    ENTRY("GRASS_SHININESS", grassShininess)
    ENTRY("SURFACE_DETAIL", surfaceDetail)        ENTRY("SURFACE_BUMP", surfaceBump)
    ENTRY("SOUND_VOLUME", soundVolume)            ENTRY("CAMERA_BOB", cameraBob)
    ENTRY("GRAVITY", gravity)                     ENTRY("RIDE_RUN_TIME", rideRunTime)
    ENTRY("FERRIS_WHEEL_RADIUS", ferrisRadius)    ENTRY("FERRIS_WHEEL_CABINS", ferrisCabins)
    ENTRY("FERRIS_WHEEL_SPEED", ferrisMaxSpeed)   ENTRY("FERRIS_START_TIME", ferrisStartTime)
    ENTRY("FERRIS_STOP_TIME", ferrisStopTime)
    ENTRY("COASTER_LIFT_SPEED", coasterLiftSpeed) ENTRY("COASTER_LAUNCH_ACCEL", coasterLaunchAccel)
    ENTRY("COASTER_FRICTION", coasterFriction)    ENTRY("COASTER_DRAG", coasterDrag)
    ENTRY("COASTER_BRAKE_DECEL", coasterBrakeDecel) ENTRY("COASTER_MAX_BANK", coasterMaxBank)
    ENTRY("COASTER_CARS", coasterCars)
    ENTRY("PIRATE_MAX_AMPLITUDE", pirateMaxAmplitude) ENTRY("PIRATE_ARM_LENGTH", pirateArmLength)
    ENTRY("PIRATE_START_TIME", pirateStartTime)   ENTRY("PIRATE_STOP_TIME", pirateStopTime)
    ENTRY("SWING_MAX_RPM", swingMaxRPM)           ENTRY("SWING_ARM_RADIUS", swingArmRadius)
    ENTRY("SWING_CHAIN_LENGTH", swingChainLength) ENTRY("SWING_CHAIRS", swingChairs)
    ENTRY("SWING_START_TIME", swingStartTime)     ENTRY("SWING_STOP_TIME", swingStopTime)
    ENTRY("SWING_LIFT_HEIGHT", swingLiftHeight)   ENTRY("SWING_TILT_DEGREES", swingTiltDegrees)
    ENTRY("TRAIN_CRUISE_SPEED", trainCruiseSpeed) ENTRY("TRAIN_ACCEL", trainAccel)
    ENTRY("TRAIN_BRAKE_DECEL", trainBrakeDecel)   ENTRY("TRAIN_LAPS", trainLaps)
    ENTRY("TRAIN_CARS", trainCars)
    ENTRY("CAROUSEL_RPM", carouselRPM)            ENTRY("TOWER_HEIGHT", towerHeight)
    ENTRY("BUMPER_SPEED", bumperSpeed)            ENTRY("BUMPER_RUN_TIME", bumperRunTime)
    ENTRY("TEA_CUPS_RPM", teaCupsRPM)
    ENTRY("PRICE_CAROUSEL", priceCarousel)        ENTRY("PRICE_TOWER", priceTower)
    ENTRY("PRICE_BUMPER_CARS", priceBumperCars)   ENTRY("PRICE_TEA_CUPS", priceTeaCups)
    ENTRY("PRICE_BALLOON", priceBalloon)
    ENTRY("VISITORS", visitors)                   ENTRY("RIDER_FILL", riderFill)
    ENTRY("DOOR_OPEN_TIME", doorOpenTime)         ENTRY("GATE_OPEN_TIME", gateOpenTime)
    ENTRY("START_BALANCE", startBalance)          ENTRY("PRICE_COASTER", priceCoaster)
    ENTRY("PRICE_FERRIS", priceFerris)            ENTRY("PRICE_PIRATE", pricePirate)
    ENTRY("PRICE_SWING", priceSwing)              ENTRY("PRICE_TRAIN", priceTrain)
    ENTRY("PRICE_POPCORN", pricePopcorn)         ENTRY("PRICE_SODA", priceSoda)
    ENTRY("PRICE_CAN_TOSS", priceCanToss)
    ENTRY("TOPUP_AMOUNT", topUpAmount)
    ENTRY("RT_MAX_BOUNCES", rtMaxBounces)
#undef ENTRY
    return n;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}
} // namespace

bool loadConfig(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) {
        std::printf("[config] '%s' not found - using built-in defaults\n", path.c_str());
        return false;
    }
    ConfigEntry table[192];
    int count = buildTable(table);

    char line[512];
    int applied = 0;
    while (std::fgets(line, sizeof(line), f)) {
        std::string s(line);
        size_t hash = s.find('#');
        if (hash != std::string::npos) s = s.substr(0, hash);
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(s.substr(0, eq));
        std::string val = trim(s.substr(eq + 1));
        if (key.empty() || val.empty()) continue;
        bool found = false;
        for (int i = 0; i < count; ++i) {
            if (key == table[i].key) {
                *table[i].value = (float)std::atof(val.c_str());
                found = true;
                ++applied;
                break;
            }
        }
        if (!found) std::printf("[config] unknown key '%s' ignored\n", key.c_str());
    }
    std::fclose(f);
    std::printf("[config] loaded %d values from '%s'\n", applied, path.c_str());
    return true;
}
