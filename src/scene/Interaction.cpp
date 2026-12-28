#include "scene/Interaction.h"

void InteractionSystem::update(const vec3& playerPos, const vec3& viewDir) {
    m_focus = -1;
    float bestScore = 1e30f;
    vec3 flatView = normalize(vec3(viewDir.x, 0.0f, viewDir.z));
    for (size_t i = 0; i < m_items.size(); ++i) {
        const Interactable& it = m_items[i];
        float d = horizontalDistance(playerPos, it.position);
        if (d > it.radius) continue;                       // proximity test
        if (std::fabs(playerPos.y - it.position.y) > 4.0f) continue;
        vec3 toObj = vec3(it.position.x - playerPos.x, 0.0f, it.position.z - playerPos.z);
        float facing = d > 0.01f ? dot(flatView, toObj / d) : 1.0f;
        float score = d - 1.5f * facing;
        if (score < bestScore) { bestScore = score; m_focus = (int)i; }
    }
}

bool InteractionSystem::primary() {
    if (m_focus < 0 || !m_items[m_focus].onPrimary) return false;
    m_items[m_focus].onPrimary();
    return true;
}

bool InteractionSystem::cycle(int direction) {
    if (m_focus < 0 || !m_items[m_focus].onCycle) return false;
    m_items[m_focus].onCycle(direction);
    return true;
}

bool InteractionSystem::extra() {
    if (m_focus < 0 || !m_items[m_focus].onExtra) return false;
    m_items[m_focus].onExtra();
    return true;
}

bool InteractionSystem::secondary() {
    if (m_focus < 0 || !m_items[m_focus].onSecondary) return false;
    m_items[m_focus].onSecondary();
    return true;
}
