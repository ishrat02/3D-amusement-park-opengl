// =============================================================================
//  Soda.h  -  Paper cup with lid and bent straw
// -----------------------------------------------------------------------------
//  A solid of revolution (profile turned around the Y axis) plus a bent pipe.
//  Origin = middle of the bottom; the straw leans towards +Z.
// =============================================================================
#pragma once
#include "gfx/Mesh.h"

namespace Soda {
const float HEIGHT = 0.150f;
const float GRIP_HEIGHT = 0.072f;         // where a hand holds it
const float STRAW_Y = 0.232f, STRAW_Z = 0.058f;      // upper end of the straw
// detail 0 = in the hand, 1 = a few metres away
void cup(MeshBuilder& b, const mat4& M, int detail);
}
