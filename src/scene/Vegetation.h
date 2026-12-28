// =============================================================================
//  Vegetation.h  -  All trees and bushes of the park
// -----------------------------------------------------------------------------
//  A few plant models (PlantShapes.h) are shared by hundreds of plants, which
//  differ in size, direction and shade of green.  Every frame each visible
//  plant is drawn in the level of detail that suits its distance.
//  For the shadow map all plants are merged into a few simple meshes.
// =============================================================================
#pragma once
#include <memory>
#include <vector>
#include "gfx/Mesh.h"
#include "scene/PlantShapes.h"
#include "scene/StaticBatch.h"

class Renderer;

class Vegetation {
public:
    // size 1 = 5 to 7 m high
    void addTree(const vec3& pos, float size, Random& rng);
    void addConifer(const vec3& pos, float size, Random& rng);
    void addBush(const vec3& pos, float size, Random& rng);

    void upload();                    // grows the models, call it after all plants were added
    void draw(Renderer& r) const;
    int count() const { return (int)m_plants.size(); }

private:
    struct Plant { vec3 pos; float yaw, size; int model; vec3 tint; };
    struct Model { Mesh lod[PLANT_LODS]; vec3 boundsMin, boundsMax; };

    void add(const vec3& pos, float size, int model, float variety, Random& rng);

    std::vector<Plant> m_plants;
    std::vector<std::unique_ptr<Model> > m_models;
    StaticBatch m_shadows;
};
