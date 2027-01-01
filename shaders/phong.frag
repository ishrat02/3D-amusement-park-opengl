#version 330 core
// =============================================================================
//  PHONG SHADING - fragment shader
//  Lighting is evaluated FOR EVERY PIXEL using the interpolated normal and
//  position:   normal/position -> fragment -> lighting calculation.
//  Result: smooth, round specular highlights even on low-polygon meshes.
// =============================================================================

#include "lighting.glsl"
#include "common_frag.glsl"
#include "season.glsl"
#include "surface.glsl"
#include "sky_common.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec4 vMaterial;
in vec4 vLightSpacePos;
in vec4 vNearLightSpacePos;
in vec3 vSurfaceCoords;
flat in int vSurfaceType;

out vec4 FragColor;

// Skin: light enters, spreads under the surface and comes out reddish a little further on,
// so the border between light and shadow is soft and warm.
vec3 skinGlow(vec3 N, vec3 albedo, float kd) {
    float lit = dot(N, normalize(uSunDirection));
    float spread = max((lit + 0.45) / 1.45, 0.0) - max(lit, 0.0);
    return kd * albedo * uSunColor * spread * vec3(0.55, 0.30, 0.22);
}

// Hair: thin cylinders reflect the light in a cone around the strand T (Kajiya and Kay 1989).
// First highlight: surface of the strand, second one: light that went through it.
vec3 hairShine(vec3 N, vec3 T, vec3 albedo, float noise) {
    vec3 H = normalize(normalize(uSunDirection) + normalize(uViewPos - vWorldPos));
    float a = dot(normalize(T + N * (0.10 + 0.22 * noise)), H), b = dot(normalize(T + N * (0.22 * noise - 0.14)), H);
    float facing = clamp(dot(N, normalize(uSunDirection)) + 0.25, 0.0, 1.0);
    return uSunColor * facing * (0.050 * pow(max(1.0 - a * a, 0.0), 70.0) + albedo * 0.55 * pow(max(1.0 - b * b, 0.0), 14.0));
}

void main() {
    if (vSurfaceType == SURF_SPARK) { FragColor = sparkLight(vSurfaceCoords, vColor.rgb); return; }
    // cloth and hair use the emissive channel for another purpose
    float emission = vColor.a;
    if (vSurfaceType == SURF_HAIR || vSurfaceType == SURF_CLOTH) {
        surfaceVariant = vColor.a;
        emission = 0.0;
#ifdef CUTOUT
        if (vSurfaceType == SURF_HAIR && hairGap(vSurfaceCoords, pixelFootprint(vSurfaceCoords))) discard;
#endif
    }

    // The interpolated normal is no longer unit length -> re-normalise per pixel
    vec3 N = normalize(vNormal);
    vec3 albedo = srgbToLinear(vColor.rgb);
    vec4 material = vMaterial;

    // procedural surface detail: colour pattern, bumps and varying shine
    vec3 tint; float height, gloss;
    surfaceDetail(vSurfaceType, vSurfaceCoords, pixelFootprint(vSurfaceCoords), tint, height, gloss);
    vec4 onTop = emission > 0.05 ? vec4(0.0) : seasonLayer(vSurfaceType, vWorldPos, N, uViewPos, pixelFootprint(vWorldPos), height, gloss);
    N = bumpNormal(N, vWorldPos, height);
    if (vSurfaceType == SURF_WATER && N.y > 0.7)
        N = waterNormal(N, vWorldPos.xz, uTime, pixelFootprint(vWorldPos));
    albedo = mix(albedo * tint, onTop.rgb, onTop.a);
    material.z *= gloss;

    LightingResult light = computeLighting(vWorldPos, N, albedo, material);
    float shadow = shadowFactor(vLightSpacePos, vNearLightSpacePos, normalize(vNormal));

    vec3 color = light.ambient + light.sun * shadow + light.local;
    if (vSurfaceType == SURF_SKIN) color += skinGlow(N, albedo, material.y) * mix(0.45, 1.0, shadow);
    if (vSurfaceType == SURF_LEAF || vSurfaceType == SURF_BLADE) color += leafGlow(vWorldPos, N, albedo, material.y) * shadow;
    if (vSurfaceType == SURF_PLUSH)                        // the tips of the fur catch the light at the outline
        color += 0.55 * (light.ambient + light.sun * shadow) * pow(1.0 - abs(dot(N, normalize(uViewPos - vWorldPos))), 3.0);
    if (vSurfaceType == SURF_HAIR) {
        vec3 along = surfaceGradient(N, vWorldPos, vSurfaceCoords.y);
        if (dot(along, along) > 1e-20)
            color += hairShine(N, normalize(along), albedo, 2.0 * valueNoise(vSurfaceCoords * vec3(160.0, 8.0, 160.0)) - 1.0) * shadow;
    }

    // Water and glass reflect the sky. Fresnel (Schlick):  F = F0 + (1 - F0)(1 - N.V)^5
    // - little reflection when looking straight down, much at a flat angle.
    if (vSurfaceType == SURF_WATER || vSurfaceType == SURF_GLASS) {
        vec3 V = normalize(uViewPos - vWorldPos);
        float NdotV = abs(dot(N, V));
        float F0 = vSurfaceType == SURF_WATER ? 0.03 : 0.10;
        float F = F0 + (1.0 - F0) * pow(1.0 - NdotV, 5.0);
        vec3 R = reflect(-V, dot(N, V) < 0.0 ? -N : N);
        if (vSurfaceType == SURF_WATER) R.y = abs(R.y);
        R = normalize(R);
        vec3 sky = skyGradient(R, normalize(uSunDirection));
        // clouds are blurred in water: few octaves, weak edges (sharp ones look like oil)
        bool water = vSurfaceType == SURF_WATER;
        vec4 clouds = skyClouds(R, water ? 2 : 3);
        sky = mix(sky, clouds.rgb, clouds.a * (water ? 0.45 : 0.85));
        if (R.y < 0.05) sky = mix(sky, uSkyHorizon * 0.35, 1.0 - smoothstep(-0.15, 0.05, R.y));   // trees, ground
        color = mix(color, sky, F);
    }
    vec3 emitted = albedo * emission;                      // emissive surfaces (bulbs, signs)
    if (vSurfaceType == SURF_LED) {
        emitted = ledColor(vSurfaceCoords, uTime) * emission;
        emission = max(emitted.r, max(emitted.g, emitted.b));
    }
    color += emitted * uEmissiveScale;
    color += uHighlight;                           // selection highlight

    float fog = fogAmount(vWorldPos, uViewPos);
    color = mix(color, uFogColor, fog);
    float alpha = glowMask(emission * uEmissiveScale, fog);
    if (vSurfaceType == SURF_FLAKE || (vSurfaceType >= SURF_DROPLET && vSurfaceType <= SURF_STREAM)) alpha = waterOpacity(vSurfaceType, vSurfaceCoords, uTime);
    FragColor = vec4(toneMap(color), alpha);
}
