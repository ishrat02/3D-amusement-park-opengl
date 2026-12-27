#version 330 core
// Shadow pass: transform vertices into the sun's clip space. Only depth is
// written, so no lighting or colour attributes are needed.
layout(location = 0) in vec3 aPosition;

uniform mat4 uModel;
uniform mat4 uLightSpace;   // orthographic projection * light view

void main() {
    gl_Position = uLightSpace * uModel * vec4(aPosition, 1.0);
}
