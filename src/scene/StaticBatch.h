// =============================================================================
//  StaticBatch.h  -  Static scenery merged into a few large meshes
// -----------------------------------------------------------------------------
//  Objects that never move (ground, paths, fences, trees, buildings, ride
//  supports...) are pre-transformed on the CPU and merged into one mesh per
//  40 m x 40 m grid cell.  This turns thousands of objects into ~30 draw
//  calls, and each cell's bounding box is tested against the view frustum so
//  cells behind the camera are skipped (frustum culling).
// =============================================================================
#pragma once
#include <map>
#include <memory>
#include <utility>
#include <vector>
#include "gfx/Mesh.h"

class Renderer;

class StaticBatch {
public:
    static constexpr float CELL_SIZE = 40.0f;

    // Builder for the grid cell containing 'position'
    MeshBuilder& at(const vec3& position);
    void upload();                 // creates the GPU meshes
    void draw(Renderer& r) const;  // draws visible cells
    int cellCount() const { return (int)m_meshes.size(); }
    unsigned int vertexCount() const;

private:
    std::map<long long, MeshBuilder> m_builders;
    std::vector<std::unique_ptr<Mesh> > m_meshes;
};
