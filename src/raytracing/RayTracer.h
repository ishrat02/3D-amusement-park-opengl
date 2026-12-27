// =============================================================================
//  RayTracer.h  -  Real-time ray-tracing demo (optional feature)
// -----------------------------------------------------------------------------
//  A separate mode (key R). The CPU side only manages an orbit camera and
//  uploads its basis vectors; the actual ray tracing (ray generation,
//  ray-sphere / ray-plane intersection, Phong shading, shadow rays and
//  reflection bounces) runs per pixel in shaders/raytrace.frag.
// =============================================================================
#pragma once
#include "math/MathLib.h"

class Shader;
class Platform;

class RayTracer {
public:
    void update(const Platform& input, float dt);
    void render(Shader& shader, unsigned int emptyVAO, int width, int height);
    int  bounces() const { return m_bounces; }
    bool shadows() const { return m_shadows; }
    void cycleBounces();
    void toggleShadows() { m_shadows = !m_shadows; }

private:
    float m_yaw = 30.0f, m_pitch = 18.0f, m_distance = 13.0f;
    float m_time = 0.0f;
    int   m_bounces = 3;
    bool  m_shadows = true;
    bool  m_initialised = false;
};
