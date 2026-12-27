#version 330 core
// =============================================================================
//  PHONG SHADING - fragment shader
//  Lighting is evaluated FOR EVERY PIXEL using the interpolated normal and
//  position:   normal/position -> fragment -> lighting calculation.
//  Result: smooth, round specular highlights even on low-polygon meshes.
// =============================================================================

#include "lighting.glsl"
#include "common_frag.glsl"

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec4 vMaterial;
in vec4 vLightSpacePos;

out vec4 FragColor;

void main() {
    // The interpolated normal is no longer unit length -> re-normalise per pixel
    vec3 N = normalize(vNormal);
    vec3 albedo = srgbToLinear(vColor.rgb);

    LightingResult light = computeLighting(vWorldPos, N, albedo, vMaterial);
    float shadow = shadowFactor(vLightSpacePos);

    vec3 color = light.ambient + light.sun * shadow + light.local;
    color += albedo * vColor.a * uEmissiveScale;   // emissive surfaces (bulbs, signs)
    color += uHighlight;                           // selection highlight

    color = applyFog(color, vWorldPos, uViewPos);
    FragColor = vec4(toneMap(color), 1.0);
}
