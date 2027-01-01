#version 330 core
// =============================================================================
//  GOURAUD SHADING - vertex shader
//  Lighting is evaluated ONCE PER VERTEX here:
//        lighting -> vertex -> (rasteriser interpolates the colour)
//  The fragment shader only receives the already-lit, interpolated colour, so
//  specular highlights that fall between vertices are smeared or lost.
// =============================================================================

#include "lighting.glsl"
#include "motion.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;
layout(location = 3) in vec4 aMaterial;
layout(location = 4) in vec4 aSurface;    // pattern coordinates (m), surface type

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat3 uNormalMatrix;
uniform mat4 uLightSpace;
uniform float uShadowNormalOffset;
uniform mat4 uNearLightSpace;
uniform vec3 uTint;            // colour factor of the object (1 = unchanged)

// Per-vertex lighting results (interpolated linearly across the triangle)
out vec3 vAmbientLocal;   // ambient + point + spot light colour
out vec3 vSunLight;       // directional light colour (shadow applied per pixel)
out vec4 vEmissive;       // rgb = emitted colour, a = strength
out vec3 vAlbedo;         // colour of the material, for snow and fallen leaves
out vec3 vNormal;
out vec3 vWorldPos;
out vec4 vLightSpacePos;
out vec4 vNearLightSpacePos;
out vec3 vSurfaceCoords;
flat out int vSurfaceType;

void main() {
    // wind and fountain drops move the vertex before it is transformed
    vec3 position = aPosition, normal = aNormal;
    skin(position, normal);
    vec4 surface = aSurface;
    animateObject(position, normal, surface, aMaterial.w * 0.01, uViewPos);
    vec4 worldPos = uModel * vec4(position, 1.0);
    worldPos.xyz += windOffset(worldPos.xyz, int(aSurface.w + 0.5));
    vec3 color = aColor.rgb * uTint;
    int type = int(aSurface.w + 0.5);
    if (type == MOVE_FLAKE) { worldPos.xyz = position; driftFlake(worldPos.xyz, normal, surface, color, uViewPos); }
    if (type == MOVE_LEAF) {
        if (leafGone(aSurface.z)) worldPos.xyz = vec3(0.0, -900.0, 0.0);      // all corners in one point: nothing is drawn
        color = seasonLeafColor(color, aSurface.z, uModel[3].xz);
    }
    if (int(aSurface.w + 0.5) == MOVE_BLADE) growBlade(uModel, clamp(aPosition.y / 0.065, 0.0, 1.0), worldPos.xyz, surface, color, uViewPos);
    vec3 N = normalize(uNormalMatrix * normal);
    if (int(aSurface.w + 0.5) == MOVE_LED) worldPos.xyz += lampGlare(worldPos.xyz, N, uViewPos);
    vec3 albedo = srgbToLinear(color);

    // ---- the Phong illumination model, evaluated at the VERTEX ----
    LightingResult light = computeLighting(worldPos.xyz, N, albedo, aMaterial);

    vAmbientLocal = light.ambient + light.local;
    vSunLight     = light.sun;
    if (int(aSurface.w + 0.5) == MOVE_LEAF) vSunLight += leafGlow(worldPos.xyz, N, albedo, aMaterial.y);
    vEmissive     = vec4(albedo * aColor.a, aColor.a);
    vAlbedo       = albedo;
    vNormal       = N;
    vWorldPos     = worldPos.xyz;
    vSurfaceCoords = surface.xyz;
    vSurfaceType   = int(aSurface.w + 0.5);
    vLightSpacePos = uLightSpace * vec4(worldPos.xyz + N * uShadowNormalOffset, 1.0);
    vNearLightSpacePos = uNearLightSpace * vec4(worldPos.xyz + N * (0.25 * uShadowNormalOffset), 1.0);

    gl_Position = uProjection * uView * worldPos;    // P * V * M
}
