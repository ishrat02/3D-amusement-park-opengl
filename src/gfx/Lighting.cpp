#include "gfx/Lighting.h"
#include "core/Config.h"
#include <algorithm>
#include <utility>

namespace {
// 0 below a, 1 above b, smooth in between
float ramp(float a, float b, float x) { return smoothstep01(clampf((x - a) / (b - a), 0.0f, 1.0f)); }
const float SUNSET_END = 0.55f;       // progress at which the moon replaces the sun
} // namespace

void DayNightCycle::update(float dt) {
    float step = dt / maxf(cfg.dayNightTransition, 0.01f);
    m_progress = m_targetNight ? minf(1.0f, m_progress + step) : maxf(0.0f, m_progress - step);
    m_night = ramp(0.30f, 0.75f, m_progress);
}

// Converts compass azimuth / elevation (degrees) into a unit vector that points
// from the ground TOWARD the light.  Azimuth 0 = north (-Z), 90 = east (+X).
static vec3 directionFromAngles(float azimuthDeg, float elevationDeg) {
    float az = radians(azimuthDeg), el = radians(elevationDeg);
    return normalize(vec3(std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el)));
}

void DayNightCycle::apply(FrameLighting& L) const {
    float t = m_progress, n = m_night;

    // --- directional light: the sun sinks below the horizon, then the moon rises. ---
    // Both have no intensity at the moment of the exchange, so the shadows never jump.
    if (t < SUNSET_END) {
        float x = t / SUNSET_END;
        float elevation = lerpf(cfg.sunElevation, -4.0f, 0.5f * x + 0.5f * smoothstep01(x));
        // Low sun: the light travels a long way through the air, which scatters blue away.
        float low = 1.0f - ramp(3.0f, 32.0f, elevation);
        L.sunDirection = directionFromAngles(cfg.sunAzimuth + 25.0f * x, elevation);
        L.sunColor = mix(vec3(1.00f, 0.95f, 0.86f), vec3(1.00f, 0.46f, 0.17f), low)
                   * (cfg.sunIntensity * ramp(-1.0f, 13.0f, elevation));
        L.discColor = mix(vec3(1.0f, 0.92f, 0.75f) * 12.0f, vec3(1.0f, 0.34f, 0.07f) * 3.0f, low);
        L.haloColor = mix(vec3(1.0f, 0.85f, 0.6f), vec3(1.0f, 0.45f, 0.16f), low) * 0.35f;
        L.moon = 0.0f;
    } else {
        float x = (t - SUNSET_END) / (1.0f - SUNSET_END);
        L.sunDirection = directionFromAngles(cfg.sunAzimuth - 95.0f + 20.0f * x, lerpf(2.0f, 38.0f, smoothstep01(x)));
        L.sunColor = vec3(0.55f, 0.65f, 1.00f) * (cfg.moonIntensity * smoothstep01(x));
        L.discColor = vec3(0.8f, 0.85f, 1.0f) * 3.0f;
        L.haloColor = vec3(0.3f, 0.35f, 0.5f) * (0.15f * smoothstep01(x));
        L.moon = 1.0f;
    }
    L.dusk = ramp(0.14f, 0.42f, t) * (1.0f - ramp(0.55f, 0.88f, t));
    L.duskDirection = directionFromAngles(cfg.sunAzimuth + 25.0f, 0.0f);

    // --- ambient light I_a ---
    vec3 dayAmbient   = vec3(0.62f, 0.70f, 0.85f) * cfg.ambientIntensity;
    vec3 nightAmbient = vec3(0.25f, 0.30f, 0.55f) * cfg.nightAmbient;
    L.ambient = mix(dayAmbient, nightAmbient, n) + vec3(0.13f, 0.065f, 0.07f) * (L.dusk * cfg.ambientIntensity);

    // --- sky, fog and glow ---
    L.skyZenith  = mix(vec3(0.08f, 0.24f, 0.62f), vec3(0.004f, 0.007f, 0.022f), n);
    L.skyHorizon = mix(vec3(0.52f, 0.66f, 0.84f), vec3(0.030f, 0.040f, 0.085f), n);
    L.skyZenith  = mix(L.skyZenith, vec3(0.050f, 0.085f, 0.20f), 0.75f * L.dusk);
    L.skyHorizon = mix(L.skyHorizon, vec3(0.34f, 0.20f, 0.14f), 0.90f * L.dusk);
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
