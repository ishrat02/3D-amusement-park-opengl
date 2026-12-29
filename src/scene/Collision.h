// =============================================================================
//  Collision.h  -  Simple 2D (top-down XZ) collision for the walking player
// -----------------------------------------------------------------------------
//  The player is a circle of radius r on the ground plane.  Solid objects are
//  axis-aligned boxes or circles.  After each move the player circle is pushed
//  out of every overlapping collider (minimum translation).
//  Walkable platforms (station floors) raise the ground height locally.
// =============================================================================
#pragma once
#include <vector>
#include "math/MathLib.h"

struct BoxCollider {
    float minX, minZ, maxX, maxZ;
    float height;            // colliders lower than the player's feet are ignored
    const bool* enabled;     // optional flag (doors); nullptr = always solid
};

struct CircleCollider {
    float x, z, radius;
    float height;
};

struct WalkPlatform {
    float minX, minZ, maxX, maxZ;
    float height;
};

class CollisionWorld {
public:
    void clear() { m_boxes.clear(); m_circles.clear(); m_platforms.clear(); }

    void addBox(float minX, float minZ, float maxX, float maxZ, float height = 10.0f, const bool* enabled = nullptr);
    void addBoxCentered(const vec3& center, float sizeX, float sizeZ, float height = 10.0f, const bool* enabled = nullptr);
    // Thin wall along a line segment (used for fences)
    void addWall(const vec3& a, const vec3& b, float thickness, float height = 3.0f);
    void addCircle(const vec3& center, float radius, float height = 10.0f);
    void addPlatform(float minX, float minZ, float maxX, float maxZ, float height);

    // Pushes the circle (position.xz, radius) out of all colliders.
    vec3 resolve(const vec3& position, float radius, float feetHeight, int iterations = 3) const;
    // Ground height at x,z (0 or the height of a walkable platform)
    float groundHeight(float x, float z) const;

    int colliderCount() const { return (int)(m_boxes.size() + m_circles.size()); }

private:
    std::vector<BoxCollider> m_boxes;
    std::vector<CircleCollider> m_circles;
    std::vector<WalkPlatform> m_platforms;
};
