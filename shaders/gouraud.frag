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
#include "surface.glsl"

uniform vec3 uViewPos;

in vec3 vAmbientLocal;
in vec3 vSunLight;
in vec4 vEmissive;
in vec3 vWorldPos;
in vec4 vLightSpacePos;
in vec3 vSurfaceCoords;
flat in int vSurfaceType;

out vec4 FragColor;

void main() {
    float shadow = shadowFactor(vLightSpacePos);
    vec3 color = vAmbientLocal + vSunLight * shadow;
    vec3 tint; float height, gloss;
    surfaceDetail(vSurfaceType, vSurfaceCoords, pixelFootprint(vSurfaceCoords), tint, height, gloss);
    color *= tint;
    color += vEmissive.rgb * uEmissiveScale;
    color += uHighlight;
    float fog = fogAmount(vWorldPos, uViewPos);
    color = mix(color, uFogColor, fog);
    FragColor = vec4(toneMap(color), glowMask(vEmissive.a * uEmissiveScale, fog));
}
