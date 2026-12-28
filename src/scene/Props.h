// =============================================================================
//  Props.h  -  Reusable procedural models (trees, benches, lamps, booths ...)
// -----------------------------------------------------------------------------
//  Each prop is modelled once in its own local space (front = +Z) and placed
//  with   M = T(position) * R_y(yaw) * (local part transforms)
//  so the same function creates every bench / lamp / tree in the park.
// =============================================================================
#pragma once
#include <string>
#include "gfx/Mesh.h"

namespace Props {

void flowerBed(MeshBuilder& b, const vec3& center, float sizeX, float sizeZ, Random& rng);
void bench(MeshBuilder& b, const vec3& pos, float yaw);
void trashBin(MeshBuilder& b, const vec3& pos);
// Returns the world position of the lamp (for its point light)
vec3 streetLight(MeshBuilder& b, const vec3& pos, float yaw);
// Floodlight on the ground that points at 'target'. Returns the middle of its glass.
vec3 floodlight(MeshBuilder& b, const vec3& pos, const vec3& target);
void fence(MeshBuilder& b, const vec3& from, const vec3& to, const vec3& color);
void queueBarrier(MeshBuilder& b, const vec3& from, const vec3& to);
// Ticket booth facing +Z rotated by yaw. Returns the world position in front of the window.
// 'name' and 'price' are written on the boards.
vec3 ticketBooth(MeshBuilder& b, const vec3& pos, float yaw, const vec3& roofColor, const std::string& name, const std::string& price);
// Sign board on two posts with extruded 3D text
void signBoard(MeshBuilder& b, const vec3& pos, float yaw, const char* text,
               const vec3& boardColor, const vec3& textColor, float boardHeight, float pixelSize);
// Row of glowing decorative bulbs between two points
void bulbString(MeshBuilder& b, const vec3& from, const vec3& to, int count, const vec3& color, float radius = 0.07f);
// Lamp of the light show. 'place' = where it sits in the figure, see ledColor() in shaders/surface.glsl
enum LedShow { LED_WHEEL = 1, LED_TRACK, LED_TOWER, LED_CANOPY };
void led(MeshBuilder& b, const vec3& pos, float size, LedShow show, float placeX, float placeY = 0.0f);
void gravestone(MeshBuilder& b, const vec3& pos, float yaw, Random& rng);
// Simple 3D text helper: centred text at world transform, pixel size in metres
// Cloth that waves in the wind (shaders/motion.glsl). M places the end of the pole at the
// origin, the cloth extends along +X from x0 to x1 and is vertical; offset = shift along Z.
void flag(MeshBuilder& b, const mat4& M, float x0, float x1, float y0, float y1, const Material& mat, float offset = 0.0f);
void text(MeshBuilder& b, const char* str, const mat4& M, float pixelSize, float depth, const Material& mat);

}
