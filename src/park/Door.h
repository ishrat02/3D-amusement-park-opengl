// =============================================================================
//  Door.h  -  Hinged door / gate leaf with smooth open/close animation
// -----------------------------------------------------------------------------
//  progress p moves linearly 0 -> 1 over 'openTime' seconds; the visible angle
//  uses an ease-in-out curve:
//      angle = closedAngle + (openAngle - closedAngle) * smoothstep(p)
//  Model matrix of the leaf:   M = T(hinge) * R_y(angle) * (leaf mesh)
//  While the door is (mostly) closed it registers as a solid collider.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"

class Renderer;

class Door {
public:
    // The leaf mesh is built in local space: hinge at the origin, the leaf
    // extending along +X (or -X for a mirrored leaf).
    void setup(const vec3& hinge, float closedAngle, float openAngle, float openTime);
    MeshBuilder& builder() { return m_builder; }
    void finish() { m_mesh.upload(m_builder); m_builder.clear(); }

    void toggle() { m_targetOpen = !m_targetOpen; }
    void setOpen(bool open) { m_targetOpen = open; }
    void update(float dt);
    void draw(Renderer& r) const;

    bool isOpen() const { return m_targetOpen; }
    bool isMoving() const { return m_progress > 0.0f && m_progress < 1.0f; }
    float openness() const { return smoothstep01(m_progress); }
    mat4 modelMatrix() const;
    const bool* blockingFlag() const { return &m_blocking; }

private:
    vec3  m_hinge;
    float m_closedAngle = 0.0f, m_openAngle = 1.5f, m_openTime = 1.0f;
    float m_progress = 0.0f;
    bool  m_targetOpen = false;
    bool  m_blocking = true;
    MeshBuilder m_builder;
    Mesh  m_mesh;
};
