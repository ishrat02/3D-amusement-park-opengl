#include "park/Teddy.h"
#include "people/Sculpt.h"

using namespace Materials;
using namespace sculpting;

namespace {
struct Fur { const char* name; vec3 color; };
const Fur FURS[Teddy::COLORS] = {{"brown", rgb(150, 95, 55)}, {"honey", rgb(205, 150, 95)}, {"pink", rgb(235, 150, 175)},
                                 {"blue", rgb(120, 160, 215)}, {"cream", rgb(240, 225, 200)}, {"dark brown", rgb(110, 75, 50)}};

const vec3 MUZZLE(0.0f, 0.348f, 0.098f), MUZZLE_R(0.050f, 0.039f, 0.040f);

float bear(const vec3& at) {
    const vec3 p(std::fabs(at.x), at.y, at.z);               // both halves are alike
    const float body = ellipsoid(p, vec3(0, 0.155f, 0), vec3(0.116f, 0.150f, 0.106f));
    float head = ellipsoid(p, vec3(0, 0.378f, 0.010f), vec3(0.114f, 0.100f, 0.100f));
    head = smoothUnion(head, ellipsoid(p, MUZZLE, MUZZLE_R), 0.022f);
    float ear = ellipsoid(p, vec3(0.088f, 0.463f, -0.004f), vec3(0.045f, 0.045f, 0.024f));
    ear = smoothCut(ear, sphere(p, vec3(0.090f, 0.466f, 0.048f), 0.042f), 0.012f);
    head = smoothUnion(head, ear, 0.014f);
    float d = smoothUnion(body, head, 0.030f);
    // arms stretched out: "hug me!"
    d = smoothUnion(d, limb(p, vec3(0.088f, 0.245f, 0.010f), vec3(0.140f, 0.222f, 0.120f), 0.036f, 0.041f), 0.022f);
    float leg = limb(p, vec3(0.068f, 0.054f, 0.030f), vec3(0.108f, 0.052f, 0.165f), 0.052f, 0.044f);
    leg = smoothUnion(leg, ellipsoid(p, vec3(0.114f, 0.066f, 0.187f), vec3(0.047f, 0.062f, 0.034f)), 0.020f);
    return smoothUnion(d, leg, 0.022f);
}

// 0 = fur of the main colour .. 1 = pale plush
float paleness(const vec3& at, const vec3& n) {
    const vec3 p(std::fabs(at.x), at.y, at.z);
    auto inside = [&](const vec3& c, const vec3& r) { return smoothstep(0.004f, -0.004f, ellipsoid(p, c, r)); };
    float pale = inside(MUZZLE + vec3(0, 0, 0.012f), MUZZLE_R * 1.06f);
    pale = maxf(pale, inside(vec3(0, 0.150f, 0.100f), vec3(0.070f, 0.092f, 0.060f)));
    if (n.z > 0.3f) {
        pale = maxf(pale, inside(vec3(0.090f, 0.466f, 0.010f), vec3(0.028f, 0.028f, 0.030f)));      // ears
        pale = maxf(pale, inside(vec3(0.115f, 0.066f, 0.215f), vec3(0.031f, 0.043f, 0.030f)));      // soles
    }
    return pale;
}
}

const char* Teddy::colorName(int color) { return FURS[color % COLORS].name; }

void Teddy::build(MeshBuilder& b, const mat4& M, int color, float step) {
    const vec3 fur = FURS[color % COLORS].color, pale = mix(fur, vec3(1.0f, 0.95f, 0.85f), 0.65f);
    Material plush(fur, 0.40f, 0.90f, 0.03f, 8.0f, 0.0f, SurfaceType::Plush);
    sculpt(Axis(-0.20f).to(0.20f, step), Axis(-0.02f).to(0.53f, step), Axis(-0.13f).to(0.24f, step), bear,
           [&](const vec3& p, const vec3& n) {
               plush.color = mix(fur, pale, paleness(p, n));
               return b.addVertex(transformPoint(M, p), normalize(transformVector(M, n)), plush, p);
           },
           [&](unsigned int i, unsigned int j, unsigned int k) { b.addTriangle(i, j, k); });

    const Material glass(rgb(18, 14, 14), 0.30f, 0.60f, 0.90f, 90.0f), thread = fabric(rgb(45, 30, 28));
    b.addSphere(M * translate(0, 0.366f, 0.137f) * scale(0.034f, 0.024f, 0.022f), glass, 14, 8);
    b.addTube(transformPoint(M, vec3(0, 0.360f, 0.141f)), transformPoint(M, vec3(0, 0.341f, 0.1395f)), 0.0018f, thread, 6, true);
    for (int s = -1; s <= 1; s += 2) {
        b.addSphere(M * translate(s * 0.044f, 0.400f, 0.100f) * scale(0.024f, 0.026f, 0.020f), glass, 14, 8);
        const vec3 smile[4] = {vec3(0, 0.341f, 0.1395f), vec3(s * 0.010f, 0.334f, 0.1375f), vec3(s * 0.021f, 0.333f, 0.1330f), vec3(s * 0.030f, 0.339f, 0.1270f)};
        for (int i = 0; i < 3; ++i) b.addTube(transformPoint(M, smile[i]), transformPoint(M, smile[i + 1]), 0.0018f, thread, 6, true);
    }
    // ribbon with a bow below the chin
    const Material ribbon = fabric(color % COLORS == 2 ? rgb(90, 70, 170) : rgb(200, 30, 45));
    b.addTorus(M * translate(0, 0.283f, 0.004f) * rotateX(0.12f) * scale(1.0f, 1.6f, 0.94f), ribbon, 0.084f, 0.010f, 28, 8);
    for (int s = -1; s <= 1; s += 2) {
        b.addSphere(M * translate(s * 0.030f, 0.276f, 0.100f) * rotateZ(s * 0.22f) * scale(0.058f, 0.040f, 0.022f), ribbon, 16, 8);
        b.addSphere(M * translate(s * 0.018f, 0.246f, 0.103f) * rotateZ(s * 0.45f) * scale(0.022f, 0.056f, 0.010f), ribbon, 12, 8);
    }
    b.addSphere(M * translate(0, 0.274f, 0.107f) * scale(0.024f, 0.026f, 0.022f), ribbon, 12, 8);
}
