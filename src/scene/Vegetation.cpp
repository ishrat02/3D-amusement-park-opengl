#include "scene/Vegetation.h"
#include <algorithm>
#include "core/Parallel.h"
#include "gfx/Renderer.h"

namespace {

// ---- the plant models ----
const TreeStyle TREES[] = {
    // seed height radius base   leaves               bark                 leaf   birch
    {11u, 5.6f, 2.05f, 1.75f, rgb(84, 122, 44),  rgb(104, 84, 64),   0.118f, false},   // round
    {29u, 6.4f, 1.90f, 1.90f, rgb(70, 112, 46),  rgb(92, 76, 60),    0.112f, false},   // tall oval
    {47u, 5.1f, 2.20f, 1.70f, rgb(100, 130, 48), rgb(116, 98, 78),   0.120f, false},   // wide
    {63u, 6.8f, 1.50f, 1.85f, rgb(118, 144, 58), rgb(214, 210, 200), 0.092f, true},    // birch
};
const ConiferStyle CONIFERS[] = {
    {5u, 6.4f, 1.55f, rgb(74, 112, 62)},
    {8u, 7.0f, 1.40f, rgb(82, 118, 84)},
};
const BushStyle BUSHES[] = {
    {3u, 0.62f, 0.82f, rgb(76, 116, 44), 0.078f, 0,  rgb(255, 255, 255)},
    {4u, 0.70f, 0.72f, rgb(96, 128, 50), 0.070f, 0,  rgb(255, 255, 255)},
    {6u, 0.64f, 0.86f, rgb(66, 106, 46), 0.074f, 80, rgb(236, 130, 170)},
    {9u, 0.66f, 0.78f, rgb(70, 110, 48), 0.074f, 80, rgb(246, 240, 228)},
};
template <class T, size_t N> int countOf(const T (&)[N]) { return (int)N; }
const int TREE_COUNT = countOf(TREES), CONIFER_COUNT = countOf(CONIFERS), BUSH_COUNT = countOf(BUSHES);
const int FIRST_CONIFER = TREE_COUNT, FIRST_BUSH = TREE_COUNT + CONIFER_COUNT;
const int MODEL_COUNT = FIRST_BUSH + BUSH_COUNT;

int pick(int count, Random& rng) { return (int)(rng.next01() * count) % count; }

}

void Vegetation::add(const vec3& pos, float size, int model, float variety, Random& rng) {
    Plant p;
    p.pos = pos;
    p.yaw = rng.range(0.0f, TWO_PI);
    p.size = size;
    p.model = model;
    float bright = rng.range(1.0f - variety, 1.0f + variety), warm = rng.range(-variety, variety);
    p.tint = vec3(bright * (1.0f + 0.8f * warm), bright, bright * (1.0f - 0.4f * warm));
    m_plants.push_back(p);
}

void Vegetation::addTree(const vec3& pos, float size, Random& rng)    { add(pos, size, pick(TREE_COUNT, rng), 0.12f, rng); }
void Vegetation::addConifer(const vec3& pos, float size, Random& rng) { add(pos, size, FIRST_CONIFER + pick(CONIFER_COUNT, rng), 0.10f, rng); }
void Vegetation::addBush(const vec3& pos, float size, Random& rng)    { add(pos, size, FIRST_BUSH + pick(BUSH_COUNT, rng), 0.08f, rng); }

void Vegetation::upload() {
    std::vector<PlantModel> shapes(MODEL_COUNT);
    parallelFor(MODEL_COUNT, [&shapes](int i) {
        if (i < FIRST_CONIFER) PlantShapes::growTree(TREES[i], shapes[i]);
        else if (i < FIRST_BUSH) PlantShapes::growConifer(CONIFERS[i - FIRST_CONIFER], shapes[i]);
        else PlantShapes::growBush(BUSHES[i - FIRST_BUSH], shapes[i]);
    });

    m_models.clear();
    for (int i = 0; i < MODEL_COUNT; ++i) {
        std::unique_ptr<Model> m(new Model());
        for (int k = 0; k < PLANT_LODS; ++k) m->lod[k].upload(shapes[i].lod[k]);
        // box that fits in every direction, with room for the wind
        vec3 lo = m->lod[0].boundsMin(), hi = m->lod[0].boundsMax();
        float r = 1.1f * maxf(maxf(-lo.x, hi.x), maxf(-lo.z, hi.z)) + 0.1f;
        r *= 1.2f;
        m->boundsMin = vec3(-r, 0.0f, -r);
        m->boundsMax = vec3(r, hi.y + 0.2f, r);
        m_models.push_back(std::move(m));
    }
    for (size_t i = 0; i < m_plants.size(); ++i) {
        const Plant& p = m_plants[i];
        m_shadows.at(p.pos).append(shapes[p.model].shadow, translate(p.pos) * rotateY(p.yaw) * scale(p.size));
    }
    m_shadows.upload();
}

void Vegetation::draw(Renderer& r) const {
    if (r.isShadowPass()) { m_shadows.draw(r); return; }

    // nearest plants first: they hide pixels of the others
    std::vector<std::pair<float, const Plant*> > visible;
    for (size_t i = 0; i < m_plants.size(); ++i) {
        const Plant& p = m_plants[i];
        const Model& m = *m_models[p.model];
        if (!r.isVisible(p.pos + m.boundsMin * p.size, p.pos + m.boundsMax * p.size)) { ++r.culledObjects; continue; }
        visible.push_back(std::make_pair(distance(p.pos + vec3(0.0f, 1.5f, 0.0f), r.cameraPosition()), &p));
    }
    std::sort(visible.begin(), visible.end());

    for (size_t i = 0; i < visible.size(); ++i) {
        const Plant& p = *visible[i].second;
        bool bush = p.model >= FIRST_BUSH;
        float d = visible[i].first / p.size;
        if (p.model < FIRST_CONIFER) d *= 1.0f - 0.8f * r.season.w;           // bare trees show their thin twigs
        int lod = d < (bush ? 6.0f : 8.0f) ? 0 : (d < (bush ? 16.0f : 26.0f) ? 1 : 2);
        r.setTint(p.tint);
        r.draw(m_models[p.model]->lod[lod], translate(p.pos) * rotateY(p.yaw) * scale(p.size));
    }
    r.setTint(vec3(1.0f));
}
