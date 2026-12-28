// =============================================================================
//  Teddy.h  -  The prize of the can toss: a plush bear, sitting, looking along +Z
// -----------------------------------------------------------------------------
//  One smooth solid made from a distance function (people/Sculpt.h). The colour of the
//  fur (dark on the outside, pale on muzzle, belly, ears and soles) belongs to the place.
//  Origin = middle of the seat, height 0.51 m.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"

namespace Teddy {
const int COLORS = 6;
const char* colorName(int color);
// step = size of the grid cells in metres: 0.008 for a bear in the hand, 0.014 for a shelf
void build(MeshBuilder& b, const mat4& M, int color, float step);
}
