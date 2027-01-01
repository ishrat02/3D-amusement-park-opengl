// =============================================================================
//  Lighting.h  -  Light sources, day/night cycle and per-frame light selection
// -----------------------------------------------------------------------------
//  Light types (all evaluated with the Phong reflection model in the shaders):
//    * Directional light  - the sun (day) / moon (night): constant direction L
//    * Point lights       - street lamps, ride bulbs, shop lamps:
//                           L = normalize(lightPos - P), attenuated by distance
//    * Spot lights        - point light restricted to a cone (smooth edge)
//    * Ambient light      - constant I_a approximating indirect sky light
// =============================================================================
#pragma once
#include <vector>
#include "math/MathLib.h"

const int MAX_POINT_LIGHTS = 16;   // must match lighting.glsl
const int MAX_SPOT_LIGHTS  = 4;    // must match lighting.glsl

struct PointLight {
    vec3  position;
    vec3  color;          // linear RGB
    float intensity;
    float radius;         // range (m) - light fades to zero at this distance

    PointLight() : color(1.0f), intensity(1.0f), radius(10.0f) {}
    PointLight(const vec3& p, const vec3& c, float i, float r)
        : position(p), color(c), intensity(i), radius(r) {}
};

struct SpotLight {
    vec3  position;
    vec3  direction;      // direction the spot points to
    vec3  color;
    float intensity;
    float radius;
    float innerAngleDeg;  // full intensity inside this half-angle
    float outerAngleDeg;  // zero intensity outside this half-angle

    SpotLight() : direction(0, -1, 0), color(1.0f), intensity(1.0f), radius(20.0f),
                  innerAngleDeg(15.0f), outerAngleDeg(25.0f) {}
};

// Everything the lit shaders need for one frame.
struct FrameLighting {
    vec3 sunDirection;          // unit vector from the surface TOWARD the sun/moon
    vec3 sunColor;              // colour * intensity of the directional light (I_l)
    vec3 ambient;               // I_a
    std::vector<PointLight> pointLights;   // at most MAX_POINT_LIGHTS (selected)
    std::vector<SpotLight>  spotLights;    // at most MAX_SPOT_LIGHTS
    vec3 skyZenith, skyHorizon; // sky gradient colours (linear)
    vec3 discColor, haloColor;  // sun or moon disc and the bright sky around it
    float moon;                 // 0 = the disc is the sun, 1 = the moon
    float dusk;                 // 0..1 strength of the red evening sky
    vec3 duskDirection;         // horizontal direction in which the sun sets
    vec3 fogColor;
    float fogDensity;
    float emissiveScale;        // bulbs/neon glow stronger at night
    float night;                // 0 = full day, 1 = full night
    float clouds = 0.0f;        // 0 = a few clouds .. 0.4 = grey sky
    mat4 lightSpace;            // sun projection * view (for shadow mapping)
    mat4 nearLightSpace;        // the same for the small, sharp map around the viewer
    float lampCutoff = 1e30f;   // distance of the first light that did not fit into pointLights
    int  totalPointLights;      // before selection (for the debug panel)
};

enum class Season { Spring, Summer, Autumn, Winter };

// The season changes within a few seconds; weights() = share of each season, the sum is always 1.
class SeasonCycle {
public:
    Season current() const { return m_target; }
    const char* name() const;
    void set(Season s) { m_target = s; m_weights = goal(); }          // at once
    void next() { m_target = (Season)(((int)m_target + 1) % 4); }
    void update(float dt);
    const vec4& weights() const { return m_weights; }
    // Adapts sun, sky, clouds and fog, call it after DayNightCycle::apply()
    void apply(FrameLighting& out) const;

private:
    vec4 goal() const { return vec4(m_target == Season::Spring, m_target == Season::Summer, m_target == Season::Autumn, m_target == Season::Winter); }
    Season m_target = Season::Summer;
    vec4 m_weights = vec4(0.0f, 1.0f, 0.0f, 0.0f);
};

// Moves from day to night (sunset, dusk, moonrise) and back. The progress t runs from
// 0 to 1:  sun goes down 0 - 0.55 | lamps switch on 0.30 - 0.75 | moon rises 0.55 - 1
class DayNightCycle {
public:
    bool isNight() const { return m_targetNight; }
    float nightFactor() const { return m_night; }   // 0..1: darkness, brightness of the lamps
    float progress() const { return m_progress; }
    void toggle() { m_targetNight = !m_targetNight; }
    void setNight(bool night) { m_targetNight = night; }
    void update(float dt);
    // Fills the environment part of FrameLighting (sun, ambient, sky, fog). sunHeight = 1 in summer, the sun stays lower in winter
    void apply(FrameLighting& out, float sunHeight = 1.0f) const;

private:
    bool  m_targetNight = false;
    float m_progress = 0.0f;
    float m_night = 0.0f;
};

// Picks the MAX_POINT_LIGHTS lights that matter most for the camera position.
// Lights near the cut-off are faded out smoothly to avoid popping.
// Returns the distance of the first light that is left out; lights fade out over LIGHT_FADE_BAND before it.
const float LIGHT_FADE_BAND = 12.0f;
float selectPointLights(const std::vector<PointLight>& all, const vec3& cameraPos,
                       std::vector<PointLight>& out);
void selectSpotLights(const std::vector<SpotLight>& all, const vec3& cameraPos,
                      std::vector<SpotLight>& out);
