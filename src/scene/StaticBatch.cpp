#include "scene/StaticBatch.h"
#include "gfx/Renderer.h"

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
    for (size_t i = 0; i < m_meshes.size(); ++i) {
        const Mesh& m = *m_meshes[i];
        if (!r.isVisible(m.boundsMin(), m.boundsMax())) { ++r.culledObjects; continue; }
        r.draw(m, identity);
    }
}

unsigned int StaticBatch::vertexCount() const {
    unsigned int n = 0;
    for (size_t i = 0; i < m_meshes.size(); ++i) n += m_meshes[i]->vertexCount();
    return n;
}
