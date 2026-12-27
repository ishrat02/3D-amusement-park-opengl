// =============================================================================
//  Material.h  -  Surface material parameters used by the Phong lighting model
// -----------------------------------------------------------------------------
//      I = k_a * I_a  +  k_d * I_l * max(N.L, 0)  +  k_s * I_l * max(R.V, 0)^n
//
//  color      base colour (albedo, sRGB) - multiplies the ambient & diffuse terms
//  ka         ambient coefficient   k_a
//  kd         diffuse coefficient   k_d
//  ks         specular coefficient  k_s
//  shininess  specular exponent     n   (large n = small, sharp highlight)
//  emissive   self-illumination (bulbs, neon signs); stronger at night
//
//  Materials are baked into the vertex data (attributes 2 and 3), so a single
//  draw call can contain many different materials.
// =============================================================================
#pragma once
#include "math/MathLib.h"
#include "core/Config.h"

struct Material {
    vec3  color;
    float ka, kd, ks, shininess, emissive;

    Material() : color(1.0f), ka(0.35f), kd(0.85f), ks(0.2f), shininess(16.0f), emissive(0.0f) {}
    Material(const vec3& c, float a, float d, float s, float n, float e = 0.0f)
        : color(c), ka(a), kd(d), ks(s), shininess(n), emissive(e) {}
};

namespace Materials {
//                                                     ka     kd     ks     shininess                  emissive
inline Material metal(const vec3& c)    { return Material(c, 0.30f, 0.55f, 0.95f, cfg.metalShininess); }
inline Material painted(const vec3& c)  { return Material(c, 0.35f, 0.85f, 0.40f, cfg.paintShininess); }
inline Material plastic(const vec3& c)  { return Material(c, 0.35f, 0.80f, 0.60f, cfg.plasticShininess); }
inline Material wood(const vec3& c)     { return Material(c, 0.35f, 0.85f, 0.08f, cfg.woodShininess); }
inline Material concrete(const vec3& c) { return Material(c, 0.40f, 0.85f, 0.05f, cfg.concreteShininess); }
inline Material grass(const vec3& c)    { return Material(c, 0.42f, 0.90f, 0.03f, cfg.grassShininess); }
inline Material foliage(const vec3& c)  { return Material(c, 0.42f, 0.90f, 0.08f, 8.0f); }
inline Material fabric(const vec3& c)   { return Material(c, 0.38f, 0.90f, 0.04f, 6.0f); }
inline Material glass(const vec3& c)    { return Material(c, 0.20f, 0.30f, 1.40f, cfg.glassShininess); }
inline Material water(const vec3& c)    { return Material(c, 0.30f, 0.50f, 1.20f, 140.0f); }
inline Material emissive(const vec3& c, float strength = 1.0f) { return Material(c, 0.40f, 0.60f, 0.30f, 32.0f, strength); }

// Frequently used colours
inline vec3 white()     { return rgb(240, 240, 235); }
inline vec3 offWhite()  { return rgb(225, 218, 200); }
inline vec3 red()       { return rgb(205, 35, 40); }
inline vec3 darkRed()   { return rgb(130, 22, 28); }
inline vec3 yellow()    { return rgb(245, 200, 40); }
inline vec3 gold()      { return rgb(212, 165, 55); }
inline vec3 blue()      { return rgb(40, 95, 200); }
inline vec3 skyBlue()   { return rgb(90, 170, 225); }
inline vec3 green()     { return rgb(45, 150, 70); }
inline vec3 darkGreen() { return rgb(30, 80, 45); }
inline vec3 orange()    { return rgb(240, 120, 30); }
inline vec3 purple()    { return rgb(110, 50, 150); }
inline vec3 steel()     { return rgb(170, 175, 182); }
inline vec3 darkSteel() { return rgb(70, 74, 80); }
inline vec3 black()     { return rgb(28, 28, 30); }
inline vec3 woodBrown() { return rgb(130, 85, 50); }
inline vec3 darkWood()  { return rgb(80, 50, 30); }
inline vec3 concreteGray() { return rgb(165, 162, 155); }
}
