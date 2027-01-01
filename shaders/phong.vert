#version 330 core
// =============================================================================
//  PHONG SHADING - vertex shader
//  Does NOT compute lighting. It only transforms the vertex and passes the
//  world-space position and normal to the fragment shader, where they are
//  interpolated per pixel and the lighting is evaluated (see phong.frag).
// =============================================================================

#include "motion.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aColor;      // rgb = albedo, a = emissive
layout(location = 3) in vec4 aMaterial;   // k_a, k_d, k_s, shininess
layout(location = 4) in vec4 aSurface;    // pattern coordinates (m), surface type

uniform mat4 uModel;          // M : object -> world
uniform mat4 uView;           // V : world  -> camera
uniform mat4 uProjection;     // P : camera -> clip (perspective)
uniform mat3 uNormalMatrix;   // (M^-1)^T for normals
uniform mat4 uLightSpace;     // sun projection * sun view (shadow mapping)
uniform float uShadowNormalOffset;
uniform mat4 uNearLightSpace; // the same for the small map around the viewer
uniform vec3 uTint;            // colour factor of the object (1 = unchanged)
uniform vec3 uViewPos;         // camera position

out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vColor;
out vec4 vMaterial;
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
    vNormal   = normalize(uNormalMatrix * normal);
    if (int(aSurface.w + 0.5) == MOVE_LED) worldPos.xyz += lampGlare(worldPos.xyz, vNormal, uViewPos);
    vWorldPos = worldPos.xyz;
    vColor    = vec4(color, aColor.a);
    vMaterial = aMaterial;
    vSurfaceCoords = surface.xyz;
    vSurfaceType   = int(aSurface.w + 0.5);
    // small offset along the normal reduces shadow acne
    vLightSpacePos = uLightSpace * vec4(worldPos.xyz + vNormal * uShadowNormalOffset, 1.0);
    vNearLightSpacePos = uNearLightSpace * vec4(worldPos.xyz + vNormal * (0.25 * uShadowNormalOffset), 1.0);

    // MVP transformation:  clip = P * V * M * position
    gl_Position = uProjection * uView * worldPos;
}
