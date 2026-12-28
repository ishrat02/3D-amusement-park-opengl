// =============================================================================
//  Popcorn.h  -  Popped corn, the striped box and the machine that makes it
// -----------------------------------------------------------------------------
//  A popped kernel is a surface r(d) around its centre: the outline of five to eight
//  spheres grown together,
//        r(d) = smooth max_i ( d.c_i + sqrt( (d.c_i)^2 - |c_i|^2 + r_i^2 ) )
//  White where it has burst open, golden in the folds, with a brown piece of the hull.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"

class Renderer;

namespace Popcorn {
const float BOX_HEIGHT = 0.165f;          // height of a box; its origin is the middle of the bottom
const float GRIP_HEIGHT = 0.075f;         // where a hand holds it

// detail 0 = seen from close by .. 2 = far away
void kernel(MeshBuilder& b, const mat4& M, const vec3& center, float size, Random& rng, int detail);
void box(MeshBuilder& b, const mat4& M);
void filling(MeshBuilder& b, const mat4& M, int detail);       // heap of kernels at the top of the box
}

// Boxes that are carried around, and the corn jumping in the machine
class PopcornModel {
public:
    void build();
    // M = middle of the bottom, fill = 0 .. 1, dist = distance to the camera
    void drawBox(Renderer& r, const mat4& M, float fill, float dist) const;
    void drawCup(Renderer& r, const mat4& M, float dist) const;                  // soda, see Soda.h
    void drawPiece(Renderer& r, const vec3& p, float size = 1.0f) const;         // between two fingers
    // Kernels that burst in the kettle and fall onto the heap
    void drawPopping(Renderer& r, const mat4& kettle, float time) const;
private:
    static const int LEVELS = 3, SINGLES = 4;
    Mesh m_box, m_filling[LEVELS], m_single[SINGLES], m_cup[2];
};
