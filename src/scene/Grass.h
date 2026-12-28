// =============================================================================
//  Grass.h  -  Blades of grass on the lawn around the camera
// -----------------------------------------------------------------------------
//  A few tiles of 4 m x 4 m full of blades are repeated around the camera. Where
//  they may grow is read from a small picture of the park seen from above (the
//  "ground map"), which is made at start-up from the geometry that lies on the
//  ground. The vertex shader (growBlade() in motion.glsl) looks into this map,
//  lets the blades get shorter and rarer with the distance and moves them in
//  the wind.
// =============================================================================
#pragma once
#include <vector>
#include "gfx/Mesh.h"
#include "scene/StaticBatch.h"

class Renderer;

class Grass {
public:
    ~Grass();
    // shade(x, z) = brightness of the lawn. Call it before the batches are uploaded.
    void build(const StaticBatch* const* batches, int batchCount, float (*shade)(float, float));
    void draw(Renderer& r) const;

private:
    void cover(const MeshBuilder& b);                 // marks everything that lies on the lawn

    static const int VARIANTS = 3;
    Mesh m_tiles[VARIANTS];
    std::vector<unsigned char> m_map;                 // two bytes per point: lawn (0 or 255), brightness
    GLuint m_texture = 0;
};
