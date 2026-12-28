#include "scene/StaticBatch.h"
#include "gfx/Renderer.h"
#include <algorithm>

constexpr float StaticBatch::CELL_SIZE;

MeshBuilder& StaticBatch::at(const vec3& p) {
    long long cx = (long long)std::floor(p.x / CELL_SIZE);
    long long cz = (long long)std::floor(p.z / CELL_SIZE);
    long long key = (cx + 1000) * 100000 + (cz + 1000);
    return m_builders[key];
}

void StaticBatch::upload() {
    m_meshes.clear();
    for (std::map<long long, MeshBuilder>::iterator it = m_builders.begin(); it != m_builders.end(); ++it) {
        if (it->second.empty()) continue;
        std::unique_ptr<Mesh> mesh(new Mesh());
        mesh->upload(it->second);
        m_meshes.push_back(std::move(mesh));
    }
    m_builders.clear();   // CPU copy no longer needed
}

void StaticBatch::draw(Renderer& r) const {
    static const mat4 identity;
    // nearest cells first: what they cover does not have to be shaded in the others
    std::vector<std::pair<float, const Mesh*> > visible;
    for (size_t i = 0; i < m_meshes.size(); ++i) {
        const Mesh& m = *m_meshes[i];
        if (!r.isVisible(m.boundsMin(), m.boundsMax())) { ++r.culledObjects; continue; }
        const vec3 eye = r.cameraPosition(), inside = maxv(m.boundsMin(), minv(m.boundsMax(), eye));
        visible.push_back(std::make_pair(distance(eye, inside) + 0.01f * distance(eye, (m.boundsMin() + m.boundsMax()) * 0.5f), &m));
    }
    std::sort(visible.begin(), visible.end());
    for (size_t i = 0; i < visible.size(); ++i) r.draw(*visible[i].second, identity);
}

unsigned int StaticBatch::vertexCount() const {
    unsigned int n = 0;
    for (size_t i = 0; i < m_meshes.size(); ++i) n += m_meshes[i]->vertexCount();
    return n;
}
