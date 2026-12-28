// =============================================================================
//  PlantShapes.h  -  Models of trees, conifers and bushes, grown by the program
// -----------------------------------------------------------------------------
//  Broadleaf trees grow with the "space colonization" method (Runions 2007):
//  the crown is filled with random points of light, every point pulls the
//  nearest twig towards it and disappears once a twig reaches it.  The result
//  is a skeleton of trunk, branches and twigs that share out the space like a
//  real tree.  The twigs then carry folded leaves; conifers carry needles.
//
//  Each plant is made in several levels of detail with the same skeleton:
//  the simpler ones have fewer but larger leaves, so the crown stays as dense.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"

const int PLANT_LODS = 3;             // near, middle, far

struct PlantModel {
    MeshBuilder lod[PLANT_LODS];
    MeshBuilder shadow;               // simplest version, only casts the shadow
};

struct TreeStyle {
    unsigned int seed;
    float height;                     // m
    float crownRadius;                // m
    float crownBase;                  // height of the lowest leaves (m)
    vec3  leafColor;
    vec3  barkColor;
    float leafSize;                   // m
    bool  birch;                      // white bark, drooping twigs
};

struct ConiferStyle {
    unsigned int seed;
    float height, radius;             // m
    vec3  needleColor;
};

struct BushStyle {
    unsigned int seed;
    float radius, height;             // m
    vec3  leafColor;
    float leafSize;
    int   blossoms;                   // number of flowers, 0 = none
    vec3  blossomColor;
};

namespace PlantShapes {

void growTree(const TreeStyle& style, PlantModel& out);
void growConifer(const ConiferStyle& style, PlantModel& out);
void growBush(const BushStyle& style, PlantModel& out);

// Folded leaf that starts at 'base' and points along 'dir'. 'up' = its upper side,
// 'light' = normal used for the lighting. detailed: rounder outline (4 instead of 2 triangles).
void leaf(MeshBuilder& b, const vec3& base, const vec3& dir, const vec3& up, float length, float width,
          const vec3& light, const vec3& color, float random, bool detailed);

}
