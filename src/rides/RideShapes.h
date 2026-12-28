// =============================================================================
//  RideShapes.h  -  Shapes used by several rides
// -----------------------------------------------------------------------------
//    lathe     : surface of revolution, a profile (radius, height) turned around Y
//    solid     : smooth solid given by a distance function (see people/Sculpt.h)
//    pipe      : round bar along several points with rounded corners
//    roundFence: fence around a ride with an opening for the visitors
//    fascia    : decorated ring below a roof with arches and light bulbs
// =============================================================================
#pragma once
#include <vector>
#include "gfx/Mesh.h"
#include "people/Sculpt.h"

class CollisionWorld;

namespace RideShapes {

// The profile runs from the bottom to the top on the outside of the body (and down again on
// the inside of a hollow body). Bends of more than 40 degrees stay sharp edges.
void lathe(MeshBuilder& b, const mat4& M, const std::vector<vec2>& profile, const Material& mat, int segments = 32);
// The same with a colour for every segment around the axis (stripes of tents and balloons)
void lathe(MeshBuilder& b, const mat4& M, const std::vector<vec2>& profile, const Material* mats, int matCount, int segments);

template <class Distance>
void solid(MeshBuilder& b, const sculpting::Axis& X, const sculpting::Axis& Y, const sculpting::Axis& Z, const Distance& d, const Material& mat) {
    sculpting::sculpt(X, Y, Z, d,
                      [&](const vec3& p, const vec3& n) { return b.addVertex(p, n, mat, p); },
                      [&](unsigned int i, unsigned int j, unsigned int k) { b.addTriangle(i, j, k); });
}

// Smooth bar through the points; 'bend' = distance from a corner where the curve begins
void pipe(MeshBuilder& b, const mat4& M, const std::vector<vec3>& points, float radius, float bend, const Material& mat);

// gateAngle: direction of the opening, 0 = +X, PI/2 = +Z
void roundFence(MeshBuilder& b, CollisionWorld& col, const vec3& center, float radius, float gateAngle, const vec3& color);

// Ring around the edge of a roof: panels in two colours with a wavy lower edge, gold borders, bulbs
void fascia(MeshBuilder& b, float radius, float y, float height, int panels, const vec3& colorA, const vec3& colorB, const vec3& bulbs);

}
