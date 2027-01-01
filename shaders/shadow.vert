#version 330 core
// Shadow pass: transform vertices into the sun's clip space. Only depth is
// written, so no lighting or colour attributes are needed.
#include "motion.glsl"

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 4) in vec4 aSurface;    // pattern coordinates, surface type

uniform mat4 uModel;
uniform mat4 uLightSpace;   // orthographic projection * light view

void main() {
    vec3 position = aPosition, normal = aNormal;
    skin(position, normal);
    vec4 surface = aSurface;
    animateObject(position, normal, surface, 1.0, vec3(0.0));
    vec4 worldPos = uModel * vec4(position, 1.0);
    worldPos.xyz += windOffset(worldPos.xyz, int(aSurface.w + 0.5));
    if (int(aSurface.w + 0.5) == MOVE_LEAF && leafGone(aSurface.z)) worldPos.xyz = vec3(0.0, -900.0, 0.0);
    gl_Position = uLightSpace * worldPos;
}
