#include "gfx/Lighting.h"
#include "core/Config.h"
#include <algorithm>
#include <utility>

void DayNightCycle::update(float dt) {
    float speed = 1.0f / maxf(cfg.dayNightTransition, 0.01f);
    float target = m_targetNight ? 1.0f : 0.0f;
    if (m_linear < target) m_linear = minf(target, m_linear + speed * dt);
    else                   m_linear = maxf(target, m_linear - speed * dt);
    m_blend = smoothstep01(m_linear);
}

// Converts compass azimuth / elevation (degrees) into a unit vector that points
// from the ground TOWARD the light.  Azimuth 0 = north (-Z), 90 = east (+X).
static vec3 directionFromAngles(float azimuthDeg, float elevationDeg) {
    float az = radians(azimuthDeg), el = radians(elevationDeg);
    return normalize(vec3(std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el)));
}

void DayNightCycle::apply(FrameLighting& L) const {
    float n = m_blend;

    // --- directional light: sun by day, moon by night ---
    vec3 sunDir  = directionFromAngles(cfg.sunAzimuth, cfg.sunElevation);
    vec3 moonDir = directionFromAngles(cfg.sunAzimuth - 75.0f, 38.0f);
    vec3 sunCol  = vec3(1.00f, 0.95f, 0.86f) * cfg.sunIntensity;
    vec3 moonCol = vec3(0.55f, 0.65f, 1.00f) * cfg.moonIntensity;
    L.sunDirection = normalize(mix(sunDir, moonDir, n));
    L.sunColor = mix(sunCol, moonCol, n);

    // --- ambient light I_a ---
    vec3 dayAmbient   = vec3(0.62f, 0.70f, 0.85f) * cfg.ambientIntensity;
    vec3 nightAmbient = vec3(0.25f, 0.30f, 0.55f) * cfg.nightAmbient;
    L.ambient = mix(dayAmbient, nightAmbient, n);

    // --- sky, fog and glow ---
    L.skyZenith  = mix(vec3(0.10f, 0.30f, 0.75f), vec3(0.004f, 0.007f, 0.022f), n);
    L.skyHorizon = mix(vec3(0.62f, 0.75f, 0.90f), vec3(0.030f, 0.040f, 0.085f), n);
    L.fogColor   = L.skyHorizon;
    L.fogDensity = lerpf(cfg.fogDensityDay, cfg.fogDensityNight, n);
    L.emissiveScale = lerpf(0.55f, 2.4f, n);
    L.night = n;
}

void selectPointLights(const std::vector<PointLight>& all, const vec3& cam, std::vector<PointLight>& out) {
    out.clear();
    std::vector<std::pair<float, int> > order;
    order.reserve(all.size());
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].intensity <= 0.001f) continue;
        order.push_back(std::make_pair(distance(all[i].position, cam), (int)i));
    }
    std::sort(order.begin(), order.end());

    // Distance of the first light that did NOT make it into the list
    float cutoff = 1e30f;
    if ((int)order.size() > MAX_POINT_LIGHTS) cutoff = order[MAX_POINT_LIGHTS].first;
    const float fadeBand = 12.0f;

    for (int k = 0; k < (int)order.size() && k < MAX_POINT_LIGHTS; ++k) {
        PointLight l = all[order[k].second];
        float fade = saturate((cutoff - order[k].first) / fadeBand);
        l.intensity *= fade;
        out.push_back(l);
    }
}

void selectSpotLights(const std::vector<SpotLight>& all, const vec3& cam, std::vector<SpotLight>& out) {
    out.clear();
    std::vector<std::pair<float, int> > order;
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].intensity <= 0.001f) continue;
        order.push_back(std::make_pair(distance(all[i].position, cam), (int)i));
    }
    std::sort(order.begin(), order.end());
    for (int k = 0; k < (int)order.size() && k < MAX_SPOT_LIGHTS; ++k) out.push_back(all[order[k].second]);
}
