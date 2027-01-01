#include "rides/Carousel.h"
#include "core/Config.h"
#include "core/Parallel.h"
#include "gfx/Renderer.h"
#include "rides/RideShapes.h"
#include "people/Person.h"
#include "scene/Collision.h"
#include "scene/Props.h"
#include "scene/StaticBatch.h"

using namespace Materials;
using namespace sculpting;

namespace {
const float RADIUS = 5.0f, DECK = 0.42f, CEILING = 3.62f;
const float OUTER_RING = 4.15f, INNER_RING = 2.65f;
const float HORSE_Y = 1.45f, HORSE_LIFT = 0.17f;      // middle of the barrel above the ground, stroke: the hooves (0.75 m lower) stay above the deck
const float SADDLE_TO_EYE = 0.98f;                    // from the middle of the horse to the eye of the rider
const float FENCE = 6.4f, POLE_Z = -0.29f;           // the pole runs through the withers, in front of the saddle

// ---- the horse: origin in the middle of the barrel, looks along -Z, in full gallop ----
float barrel(const vec3& p) {
    float d = ellipsoid(p, vec3(0, 0.00f, 0.04f), vec3(0.165f, 0.195f, 0.45f));
    d = smoothUnion(d, ellipsoid(p, vec3(0, 0.01f, -0.28f), vec3(0.150f, 0.205f, 0.21f)), 0.08f);
    return smoothUnion(d, ellipsoid(p, vec3(0, 0.05f, 0.35f), vec3(0.170f, 0.185f, 0.22f)), 0.08f);
}
float neck(const vec3& p) {
    float d = limb(p, vec3(0, 0.07f, -0.33f), vec3(0, 0.33f, -0.52f), 0.150f, 0.108f);
    return smoothUnion(d, limb(p, vec3(0, 0.33f, -0.52f), vec3(0, 0.55f, -0.62f), 0.108f, 0.080f), 0.05f);
}
float head(const vec3& p) {
    float d = limb(p, vec3(0, 0.56f, -0.65f), vec3(0, 0.36f, -0.90f), 0.083f, 0.050f);
    d = smoothUnion(d, sphere(p, vec3(0, 0.49f, -0.675f), 0.080f), 0.04f);                       // cheeks
    d = smoothUnion(d, ellipsoid(p, vec3(0, 0.335f, -0.925f), vec3(0.050f, 0.054f, 0.062f)), 0.03f);  // muzzle
    vec3 q(std::fabs(p.x), p.y, p.z);
    d = smoothUnion(d, sphere(q, vec3(0.050f, 0.535f, -0.735f), 0.026f), 0.025f);                // brow
    d = smoothUnion(d, limb(q, vec3(0.045f, 0.615f, -0.625f), vec3(0.058f, 0.735f, -0.635f), 0.026f, 0.006f), 0.015f);
    d = smoothCut(d, sphere(q, vec3(0.034f, 0.350f, -0.972f), 0.013f), 0.010f);                  // nostrils
    return smoothCut(d, roundBox(p, vec3(0, 0.303f, -0.955f), vec3(0.08f, 0.006f, 0.045f), 0.005f), 0.010f);
}
struct Leg { vec3 top, knee, fetlock, hoof; float thigh; };
const Leg LEGS[4] = {
    {vec3(-0.085f, -0.08f, -0.31f), vec3(-0.090f, -0.32f, -0.55f), vec3(-0.090f, -0.52f, -0.42f), vec3(-0.090f, -0.61f, -0.50f), 0.082f},
    {vec3(0.085f, -0.08f, -0.29f), vec3(0.090f, -0.25f, -0.60f), vec3(0.090f, -0.47f, -0.60f), vec3(0.090f, -0.53f, -0.70f), 0.082f},
    {vec3(-0.095f, 0.00f, 0.38f), vec3(-0.100f, -0.33f, 0.52f), vec3(-0.095f, -0.58f, 0.72f), vec3(-0.095f, -0.68f, 0.70f), 0.125f},
    {vec3(0.095f, 0.00f, 0.36f), vec3(0.100f, -0.34f, 0.36f), vec3(0.095f, -0.60f, 0.52f), vec3(0.095f, -0.70f, 0.49f), 0.125f}};

float legs(const vec3& p) {
    float d = 1e3f;
    for (int i = 0; i < 4; ++i) {
        const Leg& l = LEGS[i];
        float e = limb(p, l.top, l.knee, l.thigh, 0.050f);
        e = smoothUnion(e, limb(p, l.knee, l.fetlock, 0.043f, 0.030f), 0.030f);
        e = smoothUnion(e, limb(p, l.fetlock, l.hoof, 0.036f, 0.030f), 0.015f);
        d = minf(d, e);
    }
    return d;
}
float coat(const vec3& p) {
    float d = smoothUnion(barrel(p), neck(p), 0.09f);
    d = smoothUnion(d, head(p), 0.045f);
    return smoothUnion(d, legs(p), 0.055f);
}
float hooves(const vec3& p) {
    float d = 1e3f;
    for (int i = 0; i < 4; ++i) {
        const Leg& l = LEGS[i];
        vec3 dir = normalize(l.hoof - l.fetlock);
        d = minf(d, limb(p, l.hoof - dir * 0.010f, l.hoof + dir * 0.040f, 0.037f, 0.050f));
    }
    return d;
}
float hair(const vec3& p) {
    // mane: a comb along the back of the neck, flying backwards in waves; forelock; tail
    float wave = 0.010f * std::sin(38.0f * p.y + 26.0f * p.z), d = 1e3f;
    vec3 q(p.x + wave, p.y, p.z);
    const vec3 crest[5] = {vec3(0, 0.655f, -0.60f), vec3(0, 0.55f, -0.485f), vec3(0, 0.43f, -0.405f), vec3(0, 0.31f, -0.32f), vec3(0, 0.215f, -0.22f)};
    for (int i = 0; i < 4; ++i) d = smoothUnion(d, limb(q, crest[i], crest[i + 1], 0.040f, 0.040f), 0.02f);
    for (int i = 0; i < 5; ++i) {
        float side = i % 2 ? 1.0f : -1.0f;
        d = smoothUnion(d, limb(q, crest[i], crest[i] + vec3(side * 0.060f, -0.045f, 0.115f), 0.034f, 0.006f), 0.025f);
    }
    d = smoothUnion(d, limb(q, vec3(0, 0.655f, -0.64f), vec3(0.012f, 0.555f, -0.745f), 0.030f, 0.008f), 0.02f);
    vec3 t(p.x + 1.6f * wave, p.y, p.z);
    float tail = limb(t, vec3(0, 0.155f, 0.53f), vec3(0, 0.150f, 0.70f), 0.030f, 0.050f);
    tail = smoothUnion(tail, limb(t, vec3(0, 0.150f, 0.70f), vec3(0, -0.06f, 0.86f), 0.050f, 0.060f), 0.05f);
    tail = smoothUnion(tail, limb(t, vec3(0, -0.06f, 0.86f), vec3(0.02f, -0.36f, 0.90f), 0.060f, 0.010f), 0.05f);
    tail += 0.004f * std::sin(90.0f * p.x + 30.0f * p.y);
    return minf(d, tail);
}
float blanket(const vec3& p) {
    return smoothBoth(barrel(p) - 0.012f, roundBox(p, vec3(0, 0.16f, 0.05f), vec3(0.30f, 0.21f, 0.235f), 0.06f), 0.010f);
}
float blanketEdge(const vec3& p) {
    float area = roundBox(p, vec3(0, 0.16f, 0.05f), vec3(0.30f, 0.21f, 0.235f), 0.06f);
    return smoothBoth(barrel(p) - 0.018f, std::fabs(area + 0.010f) - 0.014f, 0.006f);
}
float saddle(const vec3& p) {
    float d = smoothBoth(barrel(p) - 0.032f, roundBox(p, vec3(0, 0.22f, 0.04f), vec3(0.30f, 0.16f, 0.150f), 0.07f), 0.020f);
    d = smoothUnion(d, ellipsoid(p, vec3(0, 0.235f, 0.185f), vec3(0.120f, 0.070f, 0.036f)), 0.040f);
    return smoothUnion(d, ellipsoid(p, vec3(0, 0.235f, -0.115f), vec3(0.060f, 0.070f, 0.034f)), 0.040f);
}
// Leather straps: a thin layer over the body, cut out by a slice
float straps(const vec3& p) {
    auto slice = [&](const vec3& c, const vec3& n, float half) { return std::fabs(dot(p - c, normalize(n))) - half; };
    float body = smoothUnion(barrel(p), neck(p), 0.09f), h = head(p);
    float d = smoothBoth(body - 0.012f, slice(vec3(0, 0.02f, -0.36f), vec3(0, 0.62f, 1.0f), 0.017f), 0.006f);          // chest
    if (p.z > -0.10f) d = 1e3f;
    d = minf(d, smoothBoth(barrel(p) - 0.013f, slice(vec3(0, 0, -0.02f), vec3(0, 0, 1), 0.016f), 0.006f));               // girth
    d = minf(d, smoothBoth(h - 0.008f, slice(vec3(0, 0.405f, -0.845f), vec3(0, -0.6f, -0.8f), 0.010f), 0.005f));         // nose
    return minf(d, smoothBoth(h - 0.008f, slice(vec3(0, 0.50f, -0.680f), vec3(0, 0.25f, 1.0f), 0.010f), 0.005f));        // cheeks
}

struct Coat { vec3 body, hair, saddle, blanket; };

void horse(MeshBuilder& b, const Coat& c, bool fine) {
    const float s = fine ? 1.0f : 2.1f;
    Material body = plastic(c.body), mane = Material(c.hair, 0.38f, 0.82f, 0.35f, 28.0f);
    body.ks = 0.45f;
    const Material leather(c.saddle, 0.35f, 0.80f, 0.45f, 40.0f), gilt = metal(gold());
    RideShapes::solid(b, Axis(-0.26f).to(0.26f, 0.019f * s), Axis(-0.78f).to(0.80f, 0.021f * s), Axis(-1.03f).to(0.86f, 0.022f * s), coat, body);
    RideShapes::solid(b, Axis(-0.16f).to(0.16f, 0.017f * s), Axis(-0.42f).to(0.73f, 0.018f * s), Axis(-0.82f).to(0.98f, 0.020f * s), hair, mane);
    RideShapes::solid(b, Axis(-0.17f).to(0.17f, 0.018f * s), Axis(-0.79f).to(-0.40f, 0.016f * s), Axis(-0.80f).to(0.80f, 0.018f * s), hooves, metal(rgb(150, 120, 60)));
    RideShapes::solid(b, Axis(-0.24f).to(0.24f, 0.016f * s), Axis(-0.10f).to(0.30f, 0.016f * s), Axis(-0.24f).to(0.34f, 0.018f * s), blanket, fabric(c.blanket));
    RideShapes::solid(b, Axis(-0.26f).to(0.26f, 0.017f * s), Axis(0.00f).to(0.36f, 0.016f * s), Axis(-0.22f).to(0.30f, 0.017f * s), saddle, leather);
    if (fine) {
        RideShapes::solid(b, Axis(-0.24f).to(0.24f, 0.013f), Axis(-0.10f).to(0.30f, 0.012f), Axis(-0.24f).to(0.34f, 0.012f), blanketEdge, gilt);
        RideShapes::solid(b, Axis(-0.24f).to(0.24f, 0.013f), Axis(-0.26f).to(0.62f, 0.012f), Axis(-0.97f).to(0.04f, 0.0115f), straps, painted(c.saddle));
    }
    // sole of a rider below the ball of the foot (the hips are SADDLE_TO_EYE - HIP_TO_EYE above the horse)
    mat4 bones[skeleton::BONE_COUNT];
    skeleton::boneMatrices(astridePose(), skeleton::HEAD_SIZE, bones);
    const vec3 foot = transformPoint(bones[skeleton::FOOT_R], vec3(0.0f, -skeleton::ANKLE - 0.004f, -0.085f)) + vec3(0.0f, SADDLE_TO_EYE - PersonModel::HIP_TO_EYE, 0.10f);
    for (int side = -1; side <= 1; side += 2) {
        const float x = (float)side;
        b.addSphere(translate(x * 0.0660f, 0.520f, -0.748f) * scale(0.034f, 0.040f, 0.044f), plastic(rgb(22, 16, 14)), 12, 8);
        b.addSphere(translate(x * 0.0800f, 0.528f, -0.758f) * scale(0.010f), emissive(rgb(255, 255, 255), 0.5f), 6, 4);
        b.addSphere(translate(x * 0.0660f, 0.405f, -0.845f) * scale(0.030f), gilt, 8, 6);                                // ring of the bit
        // reins and stirrups
        const vec3 rein[4] = {vec3(x * 0.066f, 0.405f, -0.845f), vec3(x * 0.120f, 0.36f, -0.62f), vec3(x * 0.135f, 0.30f, -0.36f), vec3(x * 0.030f, 0.305f, -0.115f)};
        for (int i = 0; i < 3; ++i) b.addTube(rein[i], rein[i + 1], 0.0075f, painted(c.saddle), 6, false);
        // stirrup: hangs exactly where the ball of the rider's foot is
        const vec3 tread = foot * vec3(x, 1.0f, 1.0f), top = tread + vec3(-0.044f * x, 0.095f, 0.0f), hang = vec3(x * 0.190f, 0.06f, -0.080f);       // the strap runs inside the leg
        b.addTube(hang, top, 0.009f, painted(c.saddle), 6, false);
        vec3 before = tread + vec3(-0.056f, 0.0f, 0.0f);
        for (int i = 1; i <= 12; ++i) {
            const float a = PI * i / 12.0f;
            const vec3 now = tread + vec3(-0.056f * std::cos(a), 0.130f * std::pow(std::sin(a), 0.7f), 0.0f);
            b.addTube(before, now, 0.0065f, gilt, 6, false);
            before = now;
        }
        b.addBox(translate(tread - vec3(0.0f, 0.005f, 0.0f)) * scale(0.118f, 0.010f, 0.042f), gilt);
    }
    b.addSphere(translate(0, -0.005f, -0.505f) * scale(0.075f, 0.075f, 0.035f), gilt, 12, 6);                            // rosette on the chest
    // twisted brass pole, runs through the deck and the ceiling
    const Material brass = metal(rgb(232, 190, 84));
    if (!fine) { b.addTube(vec3(0, -1.30f, POLE_Z), vec3(0, 2.72f, POLE_Z), 0.026f, brass, 12, true); return; }
    b.addTube(vec3(0, -1.30f, POLE_Z), vec3(0, 0.32f, POLE_Z), 0.025f, brass, 24, true);
    b.addTube(vec3(0, 2.40f, POLE_Z), vec3(0, 2.72f, POLE_Z), 0.025f, brass, 24, true);
    // the twisted part: radius r(a, y) with three ridges that climb around the pole
    const int AROUND = 36, RINGS = 260;
    auto surface = [](float a, float y) {
        const float ridge = 0.5f + 0.5f * std::cos(3.0f * a - 100.0f * y);
        const float r = 0.0235f + 0.0045f * std::sqrt(ridge);
        return vec3(r * std::cos(a), y, POLE_Z + r * std::sin(a));
    };
    const unsigned int start = (unsigned int)b.vertices.size();
    for (int j = 0; j <= RINGS; ++j)
        for (int i = 0; i <= AROUND; ++i) {
            const float a = TWO_PI * i / AROUND, y = lerpf(0.31f, 2.41f, (float)j / RINGS), h = 0.002f;
            const vec3 n = cross(surface(a, y + h) - surface(a, y - h), surface(a + h, y) - surface(a - h, y));
            b.addVertex(surface(a, y), normalize(n), brass);
        }
    for (int j = 0; j < RINGS; ++j)
        for (int i = 0; i < AROUND; ++i) {
            const unsigned int v = start + j * (AROUND + 1) + i, up = v + AROUND + 1;
            b.addTriangle(v, up, up + 1);
            b.addTriangle(v, up + 1, v + 1);
        }
}
}

Carousel::Carousel(const vec3& base, StaticBatch& batch, CollisionWorld& collision) : Ride("CAROUSEL", (int)cfg.priceCarousel) {
    m_base = base;
    center = base;
    boardingPoint = base + vec3(-FENCE - 0.4f, 0.0f, 0.0f);          // opening of the fence in the west
    exitPoint = base + vec3(-FENCE - 1.4f, 0.0f, 0.8f);
    buildStatic(batch, collision);
    buildPlatform();
    buildHorses();
}

void Carousel::buildStatic(StaticBatch& batch, CollisionWorld& col) {
    MeshBuilder& b = batch.at(m_base);
    const mat4 B = translate(m_base);
    std::vector<vec2> slab = {vec2(FENCE + 0.3f, 0.0f), vec2(FENCE + 0.3f, 0.10f), vec2(RADIUS + 0.55f, 0.11f), vec2(RADIUS + 0.55f, 0.26f),
                              vec2(RADIUS + 0.03f, 0.27f), vec2(RADIUS + 0.03f, 0.0f)};
    RideShapes::lathe(b, B, slab, concrete(rgb(196, 188, 176)), 72);
    b.addTorus(B * translate(0, 0.265f, 0), painted(rgb(170, 30, 48)), RADIUS + 0.54f, 0.035f, 72, 6);
    RideShapes::roundFence(b, col, m_base, FENCE, PI, rgb(170, 30, 48));
    col.addCircle(m_base, RADIUS + 0.5f, 4.0f);
}

void Carousel::buildPlatform() {
    MeshBuilder b;
    const Material cream = painted(rgb(250, 240, 214)), red = painted(rgb(176, 28, 48)), blue = painted(rgb(38, 78, 140)), gilt = metal(gold());
    // deck: boards, edge with a gold border
    b.addDisc(translate(0, DECK, 0) * scale(2.0f * RADIUS, 1.0f, 2.0f * RADIUS), planks(rgb(168, 118, 74)), 64);
    std::vector<vec2> edge = {vec2(RADIUS - 0.05f, 0.14f), vec2(RADIUS, 0.18f), vec2(RADIUS, DECK - 0.03f), vec2(RADIUS - 0.04f, DECK)};
    RideShapes::lathe(b, mat4(), edge, red, 64);
    b.addTorus(translate(0, DECK - 0.02f, 0), gilt, RADIUS, 0.028f, 72, 6);

    // drum in the middle: twelve sides with mirrors and pictures
    const int SIDES = 12;
    const float drum = 1.30f;
    for (int i = 0; i < SIDES; ++i) {
        const float a = TWO_PI * (i + 0.5f) / SIDES, flat = drum * std::cos(PI / SIDES), w = 2.0f * drum * std::sin(PI / SIDES);
        const mat4 M = rotateY(-a) * translate(flat, 0.0f, 0.0f);
        b.addBox(M * translate(-0.02f, 0.5f * (DECK + CEILING), 0) * scale(0.04f, CEILING - DECK, w), cream);
        b.addBox(M * translate(0.015f, 1.98f, 0) * scale(0.03f, 1.55f, 0.76f * w), gilt);
        b.addBox(M * translate(0.030f, 1.98f, 0) * scale(0.02f, 1.42f, 0.62f * w), Material(rgb(176, 200, 214), 0.42f, 0.42f, 1.3f, 160.0f));
        b.addBox(M * translate(0.015f, 0.82f, 0) * scale(0.04f, 0.50f, 0.76f * w), i % 2 ? red : blue);
        b.addSphere(M * translate(0.035f, 0.82f, 0) * scale(0.03f, 0.30f, 0.30f), gilt, 14, 8);
        b.addBox(M * translate(0.015f, 3.10f, 0) * scale(0.04f, 0.36f, 0.76f * w), i % 2 ? blue : red);
        const float e = TWO_PI * i / SIDES;
        b.addTube(vec3(std::cos(e) * drum, DECK, std::sin(e) * drum), vec3(std::cos(e) * drum, CEILING, std::sin(e) * drum), 0.045f, gilt, 8, false);
        b.addSphere(M * translate(0.05f, 2.84f, 0) * scale(0.10f), emissive(rgb(255, 226, 160), 2.2f), 8, 6);
    }
    // ceiling with radial beams and lamps
    b.addDisc(translate(0, CEILING, 0) * scale(2.0f * RADIUS + 0.3f), cream, 64);
    for (int i = 0; i < 16; ++i) {
        const float a = TWO_PI * i / 16.0f;
        const vec3 d(std::cos(a), 0.0f, std::sin(a));
        b.addBeam(d * drum + vec3(0, CEILING - 0.05f, 0), d * (RADIUS + 0.10f) + vec3(0, CEILING - 0.05f, 0), 0.07f, 0.09f, gilt);
        for (int k = 0; k < 5; ++k)
            b.addSphere(translate(d * (1.9f + 0.72f * k) + vec3(0, CEILING - 0.12f, 0)) * scale(0.085f), emissive(rgb(255, 226, 160), 2.2f), 8, 5);
    }
    RideShapes::fascia(b, RADIUS + 0.20f, CEILING - 0.08f, 0.72f, 20, rgb(176, 28, 48), rgb(250, 240, 214), rgb(255, 226, 150));
    // tent roof: hangs through a little like real cloth
    const Material stripes[2] = {fabric(rgb(190, 34, 52)), fabric(rgb(252, 244, 222))};
    std::vector<vec2> roof;
    for (int i = 0; i <= 14; ++i) {
        const float t = i / 14.0f;
        roof.push_back(vec2(lerpf(RADIUS + 0.22f, 0.22f, t), CEILING + 0.62f + 1.95f * (0.62f * t + 0.38f * t * t)));
    }
    RideShapes::lathe(b, mat4(), roof, stripes, 2, 40);
    const float top = CEILING + 2.57f;
    b.addCylinder(translate(0, top + 0.05f, 0) * scale(0.52f, 0.16f, 0.52f), gilt, 20, true);
    b.addSphere(translate(0, top + 0.32f, 0) * scale(0.46f), gilt, 18, 12);
    b.addTube(vec3(0, top + 0.5f, 0), vec3(0, top + 1.75f, 0), 0.025f, gilt, 8, true);
    Props::flag(b, translate(0, top + 1.45f, 0), 0.0f, 0.95f, -0.27f, 0.27f, fabric(rgb(38, 78, 140)));
    // two benches for those who do not want to ride a horse
    for (int i = 0; i < BENCHES; ++i) {
        const mat4 M = rotateY(-PI * i) * translate(INNER_RING, DECK, 0.0f);
        for (int side = -1; side <= 1; side += 2) {
            // sides shaped like a wave
            for (int k = 0; k < 8; ++k) {
                const float z = -0.52f + 0.14f * k, h = 0.62f + 0.34f * std::pow((float)k / 7.0f, 2.0f) + 0.05f * std::sin(k * 1.4f);
                b.addBox(M * translate(side * 0.60f, 0.5f * h, z) * scale(0.07f, h, 0.145f), i ? blue : red);
                b.addSphere(M * translate(side * 0.60f, h, z) * scale(0.11f, 0.07f, 0.17f), gilt, 10, 6);
            }
        }
        b.addBox(M * translate(0, 0.21f, 0.18f) * scale(1.14f, 0.42f, 0.46f), i ? blue : red);
        b.addBox(M * translate(0, 0.45f, 0.15f) * scale(1.12f, 0.07f, 0.48f), fabric(rgb(150, 26, 44)));
        b.addBox(M * translate(0, 0.74f, 0.44f) * rotateX(0.16f) * scale(1.12f, 0.62f, 0.09f), fabric(rgb(150, 26, 44)));
    }
    m_platform.upload(b);
}

void Carousel::buildHorses() {
    const Coat coats[COATS] = {
        {rgb(246, 242, 232), rgb(214, 196, 160), rgb(150, 30, 40), rgb(40, 84, 160)},     // white
        {rgb(44, 38, 38), rgb(26, 22, 24), rgb(160, 110, 40), rgb(170, 28, 46)},          // black
        {rgb(150, 84, 44), rgb(58, 34, 22), rgb(50, 70, 120), rgb(240, 214, 140)},        // chestnut
        {rgb(222, 178, 112), rgb(250, 240, 220), rgb(120, 40, 90), rgb(40, 130, 110)}};   // palomino
    MeshBuilder built[2 * COATS];
    parallelFor(2 * COATS, [&](int i) { horse(built[i], coats[i / 2], i % 2 == 0); });
    for (int i = 0; i < 2 * COATS; ++i) m_horses[i / 2][i % 2].upload(built[i]);
}

void Carousel::update(float dt) {
    controller.setDurations(7.0f, 8.0f, cfg.rideRunTime);
    controller.update(dt);
    m_omega = cfg.carouselRPM * TWO_PI / 60.0f * controller.power();
    m_phi = wrapf(m_phi + m_omega * dt, TWO_PI);
}

mat4 Carousel::horseMatrix(int i) const {
    const bool outer = i < OUTER;
    const int k = outer ? i : i - OUTER;
    // the inner ring has eight places, two of them (0 and 4) belong to the benches
    const float a = outer ? TWO_PI * k / OUTER : TWO_PI * (k + 1 + k / 3) / (INNER + BENCHES);
    const float beat = 4.0f * m_phi + TWO_PI * i / 3.0f;
    // Ry(-a) maps +X to the direction of the place; the horse then looks along the circle
    return translate(m_base) * rotateY(m_phi - a) * translate(outer ? OUTER_RING : INNER_RING, HORSE_Y + HORSE_LIFT * std::sin(beat), 0.0f)
         * rotateX(0.05f * std::cos(beat));
}

mat4 Carousel::benchMatrix(int i) const {
    return translate(m_base) * rotateY(m_phi - PI * i) * translate(INNER_RING, DECK, 0.0f);
}

mat4 Carousel::seatMatrix(int seat) const {
    if (seat < HORSES) return horseMatrix(seat) * translate(0.0f, SADDLE_TO_EYE, 0.05f);
    return benchMatrix(seat - HORSES) * translate(-0.27f, 1.24f, 0.10f);
}

std::vector<mat4> Carousel::companionSeats(int seat) const {
    std::vector<mat4> places;
    if (seat >= HORSES) places.push_back(translate(0.54f, 0.0f, 0.0f));
    return places;
}

void Carousel::draw(Renderer& r) const {
    if (!r.isVisible(m_base - vec3(6.0f, 0.0f, 6.0f), m_base + vec3(6.0f, 9.0f, 6.0f))) return;
    r.setSnow(true);                                           // on the roof
    r.draw(m_platform, translate(m_base) * rotateY(m_phi));
    r.setSnow(false);
    const bool close = !r.isShadowPass() && distance(r.cameraPosition(), m_base) < 24.0f;
    for (int i = 0; i < HORSES; ++i) r.draw(m_horses[(i < OUTER ? i : i + 1) % COATS][close ? 0 : 1], horseMatrix(i));
}

void Carousel::collectLights(std::vector<PointLight>& out, float night) const {
    const float on = maxf(night, 0.40f);                       // it is shady below the roof
    for (int i = 0; i < 2; ++i) {                              // left and right of the entrance, below the ceiling
        const float a = PI + (i ? 0.9f : -0.9f);
        out.push_back(PointLight(m_base + vec3(std::cos(a) * 4.6f, 3.0f, std::sin(a) * 4.6f), vec3(1.0f, 0.82f, 0.52f), 6.5f * on, 12.0f));
    }
}
