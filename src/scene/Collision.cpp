#include "scene/Collision.h"

void CollisionWorld::addBox(float minX, float minZ, float maxX, float maxZ, float height, const bool* enabled) {
    BoxCollider b;
    b.minX = minf(minX, maxX); b.maxX = maxf(minX, maxX);
    b.minZ = minf(minZ, maxZ); b.maxZ = maxf(minZ, maxZ);
    b.height = height;
    b.enabled = enabled;
    m_boxes.push_back(b);
}

void CollisionWorld::addBoxCentered(const vec3& c, float sx, float sz, float height, const bool* enabled) {
    addBox(c.x - sx * 0.5f, c.z - sz * 0.5f, c.x + sx * 0.5f, c.z + sz * 0.5f, c.y + height, enabled);
}

void CollisionWorld::addWall(const vec3& a, const vec3& b, float thickness, float height) {
    // Approximate the segment with small boxes (works for any direction)
    float len = horizontalDistance(a, b);
    int steps = (int)(len / 0.8f) + 1;
    for (int i = 0; i <= steps; ++i) {
        vec3 p = mix(a, b, (float)i / (float)steps);
        addBoxCentered(vec3(p.x, 0.0f, p.z), thickness + 0.5f, thickness + 0.5f, height);
    }
}

void CollisionWorld::addCircle(const vec3& c, float radius, float height) {
    CircleCollider cc;
    cc.x = c.x; cc.z = c.z; cc.radius = radius; cc.height = c.y + height;
    m_circles.push_back(cc);
}

void CollisionWorld::addPlatform(float minX, float minZ, float maxX, float maxZ, float height) {
    WalkPlatform p;
    p.minX = minf(minX, maxX); p.maxX = maxf(minX, maxX);
    p.minZ = minf(minZ, maxZ); p.maxZ = maxf(minZ, maxZ);
    p.height = height;
    m_platforms.push_back(p);
}

vec3 CollisionWorld::resolve(const vec3& position, float r, float feet, int iterations) const {
    vec3 p = position;
    for (int iteration = 0; iteration < iterations; ++iteration) {
        for (size_t i = 0; i < m_boxes.size(); ++i) {
            const BoxCollider& b = m_boxes[i];
            if (b.enabled && !*b.enabled) continue;
            if (b.height < feet + 0.3f) continue;          // low object: we are standing above it
            // closest point of the box to the circle centre
            float cx = clampf(p.x, b.minX, b.maxX);
            float cz = clampf(p.z, b.minZ, b.maxZ);
            float dx = p.x - cx, dz = p.z - cz;
            float d2 = dx * dx + dz * dz;
            if (d2 > r * r) continue;
            if (d2 > 1e-8f) {
                float d = std::sqrt(d2);
                p.x = cx + dx / d * r;
                p.z = cz + dz / d * r;
            } else {
                // centre inside the box: push out along the smallest overlap
                float left = p.x - b.minX, right = b.maxX - p.x;
                float back = p.z - b.minZ, front = b.maxZ - p.z;
                float m = minf(minf(left, right), minf(back, front));
                if (m == left) p.x = b.minX - r;
                else if (m == right) p.x = b.maxX + r;
                else if (m == back) p.z = b.minZ - r;
                else p.z = b.maxZ + r;
            }
        }
        for (size_t i = 0; i < m_circles.size(); ++i) {
            const CircleCollider& c = m_circles[i];
            if (c.height < feet + 0.3f) continue;
            float dx = p.x - c.x, dz = p.z - c.z;
            float minDist = r + c.radius;
            float d2 = dx * dx + dz * dz;
            if (d2 >= minDist * minDist) continue;
            float d = std::sqrt(d2);
            if (d < 1e-5f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
            p.x = c.x + dx / d * minDist;
            p.z = c.z + dz / d * minDist;
        }
    }
    return p;
}

float CollisionWorld::groundHeight(float x, float z) const {
    float h = 0.0f;
    for (size_t i = 0; i < m_platforms.size(); ++i) {
        const WalkPlatform& p = m_platforms[i];
        if (x >= p.minX && x <= p.maxX && z >= p.minZ && z <= p.maxZ) h = maxf(h, p.height);
    }
    return h;
}
