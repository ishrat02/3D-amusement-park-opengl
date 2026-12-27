#version 330 core
// =============================================================================
//  GOURAUD SHADING - vertex shader
//  Lighting is evaluated ONCE PER VERTEX here:
//        lighting -> vertex -> (rasteriser interpolates the colour)
//  The fragment shader only receives the already-lit, interpolated colour, so
//  specular highlights that fall between vertices are smeared or lost.
// =============================================================================

#include "lighting.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aMaterial;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat3 uNormalMatrix;
uniform mat4 uLightSpace;
uniform float uShadowNormalOffset;

// Per-vertex lighting results (interpolated linearly across the triangle)
out vec3 vAmbientLocal;   // ambient + point + spot light colour
out vec3 vSunLight;       // directional light colour (shadow applied per pixel)
out vec3 vEmissive;
out vec3 vWorldPos;
out vec4 vLightSpacePos;

void main() {
    vec4 worldPos = uModel * vec4(aPosition, 1.0);
    vec3 N = normalize(uNormalMatrix * aNormal);
    vec3 albedo = srgbToLinear(aColor.rgb);

    // ---- the Phong illumination model, evaluated at the VERTEX ----
    LightingResult light = computeLighting(worldPos.xyz, N, albedo, aMaterial);

    vAmbientLocal = light.ambient + light.local;
    vSunLight     = light.sun;
    vEmissive     = albedo * aColor.a;
    vWorldPos     = worldPos.xyz;
    vLightSpacePos = uLightSpace * vec4(worldPos.xyz + N * uShadowNormalOffset, 1.0);

    gl_Position = uProjection * uView * worldPos;    // P * V * M
}
