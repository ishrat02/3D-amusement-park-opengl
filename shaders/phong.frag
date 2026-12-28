#version 330 core
// =============================================================================
//  PHONG SHADING - fragment shader
//  Lighting is evaluated FOR EVERY PIXEL using the interpolated normal and
//  position:   normal/position -> fragment -> lighting calculation.
//  Result: smooth, round specular highlights even on low-polygon meshes.
// =============================================================================

#include "lighting.glsl"
#include "common_frag.glsl"
#include "surface.glsl"
#include "sky_common.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec4 vMaterial;
in vec4 vLightSpacePos;
in vec3 vSurfaceCoords;
flat in int vSurfaceType;

out vec4 FragColor;

void main() {
    // The interpolated normal is no longer unit length -> re-normalise per pixel
    vec3 N = normalize(vNormal);
    vec3 albedo = srgbToLinear(vColor.rgb);
    vec4 material = vMaterial;

    // procedural surface detail: colour pattern, bumps and varying shine
    vec3 tint; float height, gloss;
    surfaceDetail(vSurfaceType, vSurfaceCoords, pixelFootprint(vSurfaceCoords), tint, height, gloss);
    N = bumpNormal(N, vWorldPos, height);
    if (vSurfaceType == SURF_WATER && N.y > 0.7)
        N = waterNormal(N, vWorldPos.xz, uTime, pixelFootprint(vWorldPos));
    albedo *= tint;
    material.z *= gloss;

    LightingResult light = computeLighting(vWorldPos, N, albedo, material);
    float shadow = shadowFactor(vLightSpacePos);

    vec3 color = light.ambient + light.sun * shadow + light.local;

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
        if (R.y < 0.05) sky = mix(sky, uSkyHorizon * 0.35, smoothstep(0.05, -0.15, R.y));   // trees, ground
        color = mix(color, sky, F);
    }
    color += albedo * vColor.a * uEmissiveScale;   // emissive surfaces (bulbs, signs)
    color += uHighlight;                           // selection highlight

    float fog = fogAmount(vWorldPos, uViewPos);
    color = mix(color, uFogColor, fog);
    float alpha = glowMask(vColor.a * uEmissiveScale, fog);
    if (vSurfaceType >= SURF_DROPLET) alpha = waterOpacity(vSurfaceType, vSurfaceCoords, uTime);
    FragColor = vec4(toneMap(color), alpha);
}
