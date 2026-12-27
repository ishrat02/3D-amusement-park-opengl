#version 330 core
// =============================================================================
//  GOURAUD SHADING - fragment shader
//  NO lighting calculation happens here: the colour computed at the three
//  vertices has simply been interpolated by the rasteriser.
//  (Only the shadow-map lookup, fog and tone mapping are per pixel, so that
//  shadows look identical in both modes and only the SHADING differs.)
// =============================================================================

#include "common_frag.glsl"

uniform vec3 uViewPos;

in vec3 vAmbientLocal;
in vec3 vSunLight;
in vec3 vEmissive;
in vec3 vWorldPos;
in vec4 vLightSpacePos;

out vec4 FragColor;

void main() {
    float shadow = shadowFactor(vLightSpacePos);
    vec3 color = vAmbientLocal + vSunLight * shadow;
    color += vEmissive * uEmissiveScale;
    color += uHighlight;
    color = applyFog(color, vWorldPos, uViewPos);
    FragColor = vec4(toneMap(color), 1.0);
}
