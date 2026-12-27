// =============================================================================
//  Camera.h  -  Perspective camera (VIEW + PROJECTION matrices)
// -----------------------------------------------------------------------------
//  The camera is described by a position, a forward direction and an up
//  vector.  The first-person controller sets them from yaw/pitch angles; ride
//  cameras set them from the seat's world matrix (so they inherit the ride's
//  position AND orientation).
//
//      View matrix        V = lookAt(position, position + forward, up)
//      Projection matrix  P = perspective(fov, aspect, near, far)
// =============================================================================
#pragma once
#include "math/MathLib.h"

class Camera {
public:
    vec3  position = vec3(0.0f, 1.7f, 0.0f);
    vec3  forward  = vec3(0.0f, 0.0f, -1.0f);
    vec3  up       = vec3(0.0f, 1.0f, 0.0f);
    float fovDegrees = 70.0f;
    float nearPlane = 0.1f;
    float farPlane = 900.0f;
    float aspect = 16.0f / 9.0f;

    mat4 viewMatrix() const { return lookAt(position, position + forward, up); }
    mat4 projectionMatrix() const { return perspective(radians(fovDegrees), aspect, nearPlane, farPlane); }

    // Direction from yaw / pitch (degrees). yaw = -90 looks toward -Z.
    static vec3 directionFromYawPitch(float yawDeg, float pitchDeg) {
        float y = radians(yawDeg), p = radians(pitchDeg);
        return normalize(vec3(std::cos(y) * std::cos(p), std::sin(p), std::sin(y) * std::cos(p)));
    }
};
