#include "raytracing/RayTracer.h"
#include "core/Config.h"
#include "core/Platform.h"
#include "gfx/GL.h"
#include "gfx/Shader.h"

void RayTracer::cycleBounces() {
    m_bounces = (m_bounces + 1) % 6;   // 0..5 reflection bounces
}

void RayTracer::update(const Platform& input, float dt) {
    if (!m_initialised) {
        m_bounces = (int)clampf(cfg.rtMaxBounces, 0.0f, 5.0f);
        m_initialised = true;
    }
    m_time += dt;
    m_yaw += input.mouseDeltaX() * cfg.mouseSensitivity;
    m_pitch = clampf(m_pitch + input.mouseDeltaY() * cfg.mouseSensitivity, 3.0f, 80.0f);
    m_distance = clampf(m_distance - input.scrollDelta() * 1.0f, 5.0f, 30.0f);
}

void RayTracer::render(Shader& shader, unsigned int emptyVAO, int width, int height) {
    // Orbit camera: position on a sphere around the scene centre
    vec3 target(0.0f, 1.5f, 0.0f);
    float yaw = radians(m_yaw), pitch = radians(m_pitch);
    vec3 eye = target + vec3(std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)) * m_distance;
    vec3 forward = normalize(target - eye);
    vec3 right = normalize(cross(forward, vec3(0, 1, 0)));
    vec3 up = cross(right, forward);

    glDisable(GL_DEPTH_TEST);
    shader.use();
    shader.setVec3("uCamPos", eye);
    shader.setVec3("uCamRight", right);
    shader.setVec3("uCamUp", up);
    shader.setVec3("uCamForward", forward);
    shader.setFloat("uTanHalfFov", std::tan(radians(cfg.fov) * 0.5f));
    shader.setFloat("uAspect", (float)width / (float)(height > 0 ? height : 1));
    shader.setFloat("uTime", m_time);
    shader.setInt("uMaxBounces", m_bounces);
    shader.setInt("uShadows", m_shadows ? 1 : 0);
    glBindVertexArray(emptyVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
}
