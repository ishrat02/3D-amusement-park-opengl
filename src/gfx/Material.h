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
//  surface    procedural pattern drawn by shaders/surface.glsl (grain, joints, ...)
//
//  Materials are baked into the vertex data (attributes 2 to 4), so a single
//  draw call can contain many different materials.
// =============================================================================
#pragma once
#include "math/MathLib.h"
#include "core/Config.h"

// Numbers must match the SURF_* constants in shaders/surface.glsl.
enum class SurfaceType {
    Plain = 0, Grass, Concrete, Paving, Wood, Planks, Bark, Metal, Paint, Foliage, Fabric,
    Asphalt, Granular, Stone, Water, Glass, Flag, Droplet, Waterfall, Foam, Stream,
    Skin, Hair, Cloth, Leaf, Branch, Spark, Blade, Led, Plush, Flake
};

struct Material {
    vec3  color;
    float ka, kd, ks, shininess, emissive;
    SurfaceType surface;

    Material() : color(1.0f), ka(0.35f), kd(0.85f), ks(0.2f), shininess(16.0f), emissive(0.0f), surface(SurfaceType::Plain) {}
    Material(const vec3& c, float a, float d, float s, float n, float e = 0.0f,
             SurfaceType t = SurfaceType::Plain)
        : color(c), ka(a), kd(d), ks(s), shininess(n), emissive(e), surface(t) {}
};

namespace Materials {
//                                                     ka     kd     ks     shininess                  emissive
inline Material metal(const vec3& c)    { return Material(c, 0.30f, 0.55f, 0.95f, cfg.metalShininess, 0.0f, SurfaceType::Metal); }
inline Material painted(const vec3& c)  { return Material(c, 0.35f, 0.85f, 0.40f, cfg.paintShininess, 0.0f, SurfaceType::Paint); }
inline Material plastic(const vec3& c)  { return Material(c, 0.35f, 0.80f, 0.60f, cfg.plasticShininess); }
inline Material wood(const vec3& c)     { return Material(c, 0.35f, 0.85f, 0.08f, cfg.woodShininess, 0.0f, SurfaceType::Wood); }
inline Material concrete(const vec3& c) { return Material(c, 0.40f, 0.85f, 0.05f, cfg.concreteShininess, 0.0f, SurfaceType::Concrete); }
inline Material grass(const vec3& c)    { return Material(c, 0.42f, 0.90f, 0.03f, cfg.grassShininess, 0.0f, SurfaceType::Grass); }
inline Material foliage(const vec3& c)  { return Material(c, 0.42f, 0.90f, 0.08f, 8.0f, 0.0f, SurfaceType::Foliage); }
inline Material leaf(const vec3& c)     { return Material(c, 0.46f, 0.80f, 0.05f, 18.0f, 0.0f, SurfaceType::Leaf); }
inline Material fabric(const vec3& c)   { return Material(c, 0.38f, 0.90f, 0.04f, 6.0f, 0.0f, SurfaceType::Fabric); }
inline Material glass(const vec3& c)    { return Material(c, 0.20f, 0.30f, 1.40f, cfg.glassShininess, 0.0f, SurfaceType::Glass); }
inline Material water(const vec3& c)    { return Material(c, 0.30f, 0.50f, 1.20f, 140.0f, 0.0f, SurfaceType::Water); }
inline Material emissive(const vec3& c, float strength = 1.0f) { return Material(c, 0.40f, 0.60f, 0.30f, 32.0f, strength); }

// Variants that share the lighting parameters of a base material but have another pattern
inline Material withSurface(Material m, SurfaceType t) { m.surface = t; return m; }
inline Material planks(const vec3& c)   { return withSurface(wood(c), SurfaceType::Planks); }       // floor boards, hulls
inline Material bark(const vec3& c)     { return withSurface(wood(c), SurfaceType::Bark); }
inline Material branch(const vec3& c)   { return withSurface(wood(c), SurfaceType::Branch); }   // bark that sways with the leaves
inline Material paving(const vec3& c)   { return withSurface(concrete(c), SurfaceType::Paving); }   // slabs with joints
inline Material stone(const vec3& c)    { return withSurface(concrete(c), SurfaceType::Stone); }    // stone blocks
inline Material asphalt(const vec3& c)  { return withSurface(concrete(c), SurfaceType::Asphalt); }
inline Material granular(const vec3& c) { return withSurface(concrete(c), SurfaceType::Granular); } // soil, gravel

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
