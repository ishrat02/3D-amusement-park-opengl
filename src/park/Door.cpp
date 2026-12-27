#include "park/Door.h"
#include "gfx/Renderer.h"

void Door::setup(const vec3& hinge, float closedAngle, float openAngle, float openTime) {
    m_hinge = hinge;
    m_closedAngle = closedAngle;
    m_openAngle = openAngle;
    m_openTime = maxf(openTime, 0.05f);
}

void Door::update(float dt) {
    float delta = dt / m_openTime;
    if (m_targetOpen) m_progress = minf(1.0f, m_progress + delta);
    else              m_progress = maxf(0.0f, m_progress - delta);
    m_blocking = m_progress < 0.6f;   // can walk through once it is more than half open
}

mat4 Door::modelMatrix() const {
    float angle = lerpf(m_closedAngle, m_openAngle, smoothstep01(m_progress));
    return translate(m_hinge) * rotateY(angle);
}

void Door::draw(Renderer& r) const {
    r.draw(m_mesh, modelMatrix());
}
