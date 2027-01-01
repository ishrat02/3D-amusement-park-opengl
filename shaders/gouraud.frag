#version 330 core
// =============================================================================
//  GOURAUD SHADING - fragment shader
//  NO lighting calculation happens here: the colour computed at the three
//  vertices has simply been interpolated by the rasteriser.
//  (Only the shadow-map lookup, the colour pattern, fog and tone mapping are per
//  pixel, so that both modes look alike and only the SHADING differs. The pattern
//  is multiplied onto the lit colour; its bumps cannot be shown here, because they
//  would need a normal - and therefore lighting - for every pixel.)
// =============================================================================

#include "common_frag.glsl"
#include "season.glsl"
#include "surface.glsl"

uniform vec3 uViewPos;
uniform float uTime;

in vec3 vAmbientLocal;
in vec3 vSunLight;
in vec4 vEmissive;
in vec3 vAlbedo;
in vec3 vNormal;
in vec3 vWorldPos;
in vec4 vLightSpacePos;
in vec4 vNearLightSpacePos;
in vec3 vSurfaceCoords;
flat in int vSurfaceType;

out vec4 FragColor;

void main() {
    if (vSurfaceType == SURF_SPARK) { FragColor = sparkLight(vSurfaceCoords, pow(vEmissive.rgb, vec3(1.0 / 2.2))); return; }
    // cloth and hair use the emissive channel for another purpose
    float emission = vEmissive.a;
    vec3 emitted = vEmissive.rgb;
    if (vSurfaceType == SURF_HAIR || vSurfaceType == SURF_CLOTH) {
        surfaceVariant = vEmissive.a;
        emission = 0.0;
        emitted = vec3(0.0);
#ifdef CUTOUT
        if (vSurfaceType == SURF_HAIR && hairGap(vSurfaceCoords, pixelFootprint(vSurfaceCoords))) discard;
#endif
    }
    if (vSurfaceType == SURF_LED) {
        emitted = ledColor(vSurfaceCoords, uTime) * emission;
        emission = max(emitted.r, max(emitted.g, emitted.b));
    }
    float shadow = shadowFactor(vLightSpacePos, vNearLightSpacePos, normalize(vNormal));
    vec3 color = vAmbientLocal + vSunLight * shadow;
    vec3 tint; float height, gloss;
    surfaceDetail(vSurfaceType, vSurfaceCoords, pixelFootprint(vSurfaceCoords), tint, height, gloss);
    // snow and leaves: the light that reached the vertices, on another colour
    vec4 onTop = emission > 0.05 ? vec4(0.0) : seasonLayer(vSurfaceType, vWorldPos, normalize(vNormal), uViewPos, pixelFootprint(vWorldPos), height, gloss);
    color = mix(color * tint, color / max(vAlbedo, vec3(0.03)) * onTop.rgb, onTop.a);
    color += emitted * uEmissiveScale;
    color += uHighlight;
    float fog = fogAmount(vWorldPos, uViewPos);
    color = mix(color, uFogColor, fog);
    float alpha = glowMask(emission * uEmissiveScale, fog);
    if (vSurfaceType == SURF_FLAKE || (vSurfaceType >= SURF_DROPLET && vSurfaceType <= SURF_STREAM)) alpha = waterOpacity(vSurfaceType, vSurfaceCoords, uTime);
    FragColor = vec4(toneMap(color), alpha);
}
