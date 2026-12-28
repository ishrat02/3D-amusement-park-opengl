// =============================================================================
//  Interaction.h  -  Proximity-based interaction system
// -----------------------------------------------------------------------------
//  Every interactive object registers an Interactable with a position and a
//  radius.  Each frame the system finds the closest one (preferring objects the
//  player is looking at):
//
//      distance = |playerPos.xz - object.xz|          (proximity test)
//      score    = distance - 1.5 * dot(viewDir, dirToObject)
//
//  Its prompt text is shown on screen; E calls onPrimary, F calls onSecondary, X calls onExtra.
// =============================================================================
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "math/MathLib.h"

class Ride;

struct Interactable {
    std::string name;
    vec3  position;
    float radius = 3.0f;
    std::function<std::string()> prompt;   // text shown when in range (may contain '\n')
    std::function<void()> onPrimary;       // key E
    std::function<void()> onSecondary;     // key F (optional)
    std::function<void()> onExtra;         // key X (optional)
    std::function<void(int)> onCycle;      // LEFT / RIGHT arrow keys (optional, e.g. cabin selection)
    Ride* ride = nullptr;                  // ride this object belongs to (HUD info)
};

class InteractionSystem {
public:
    void clear() { m_items.clear(); m_focus = -1; }
    void add(const Interactable& item) { m_items.push_back(item); }
    void update(const vec3& playerPos, const vec3& viewDir);
    const Interactable* focus() const { return m_focus >= 0 ? &m_items[m_focus] : nullptr; }
    bool primary();     // returns true if something was triggered
    bool secondary();
    bool extra();
    bool cycle(int direction);
    int count() const { return (int)m_items.size(); }

private:
    std::vector<Interactable> m_items;
    int m_focus = -1;
};
