#include "scene/Grass.h"
#include "core/Config.h"
#include "gfx/Renderer.h"

namespace {
const float TILE = 4.0f;
const int   BLADES = 15000;                             // per tile
const float RANGE = 26.0f;                              // the same number as in motion.glsl
// ground map
const float CELL = 0.10f, MIN_X = -62.0f, MIN_Z = -80.0f;
const int   COLUMNS = 1290, ROWS = 1400;

// Share of the blades that is drawn at a distance, see growBlade()
float density(float d) { return 1.0f / (1.0f + d * d / 24.0f); }

void growTile(MeshBuilder& b, unsigned int seed) {
    Random rng(seed);
    const Material green(rgb(88, 122, 58), 0.42f, 0.90f, 0.05f, 14.0f, 0.0f, SurfaceType::Blade);
    // Blades stand in tufts. Their order is random, so any first part of the
    // index list is a thinner lawn of the same kind.
    const int TUFTS = BLADES / 6;
    std::vector<vec3> tuft(TUFTS);
    for (int i = 0; i < TUFTS; ++i) tuft[i] = vec3(rng.range(-0.5f, 0.5f) * TILE, rng.range(0.80f, 1.20f), rng.range(-0.5f, 0.5f) * TILE);
    for (int i = 0; i < BLADES; ++i) {
        const vec3& t = tuft[(int)(rng.next01() * TUFTS) % TUFTS];
        const float a = rng.range(0.0f, TWO_PI), away = 0.075f * std::sqrt(rng.next01());
        const vec3 root(t.x + away * std::cos(a), 0.0f, t.z + away * std::sin(a));
        const float turn = a + rng.range(-0.9f, 0.9f), h = t.y * rng.range(0.040f, 0.078f), w = rng.range(0.0040f, 0.0066f);
        const vec3 lean(std::cos(turn), 0.0f, std::sin(turn)), side(-lean.z, 0.0f, lean.x);
        const float bend = h * rng.range(0.15f, 0.75f);
        const float order = (i + 0.5f) / BLADES;
        Material m = green;                              // some blades are dry, some fresh
        const float dry = rng.next01() < 0.10f ? rng.range(0.4f, 1.0f) : 0.0f;
        m.color = green.color * rng.range(0.86f, 1.16f) + vec3(0.20f, 0.09f, 0.04f) * dry;
        // cross-section at the root, at 55 % of the height and the tip
        const float height[3] = {0.0f, 0.60f, 1.0f}, forward[3] = {0.0f, 0.32f, 1.0f}, width[3] = {1.0f, 0.85f, 0.0f};
        unsigned int v = 0;
        for (int k = 0; k < 3; ++k) {
            const vec3 middle = root + lean * (bend * forward[k]) + vec3(0.0f, h * height[k], 0.0f);
            const vec3 n = normalize(vec3(0.0f, 1.0f, 0.0f) + lean * (0.25f + 0.25f * height[k]));
            const vec3 coords(root.x, root.z, order);
            if (k == 2) { b.addVertex(middle, n, m, coords); break; }
            const unsigned int first = b.addVertex(middle - side * (w * width[k]), n + side * -0.35f, m, coords);
            b.addVertex(middle + side * (w * width[k]), n + side * 0.35f, m, coords);
            if (k == 0) v = first;
        }
        b.addTriangle(v, v + 1, v + 3);
        b.addTriangle(v, v + 3, v + 2);
        b.addTriangle(v + 2, v + 3, v + 4);
    }
}
}

Grass::~Grass() {
    if (m_texture) glDeleteTextures(1, &m_texture);
}

void Grass::cover(const MeshBuilder& b) {
    for (size_t i = 0; i + 2 < b.indices.size(); i += 3) {
        const Vertex &A = b.vertices[b.indices[i]], &B = b.vertices[b.indices[i + 1]], &C = b.vertices[b.indices[i + 2]];
        if ((int)A.surface.w == (int)SurfaceType::Grass) continue;
        const vec3 p[3] = {A.position, B.position, C.position};
        const float low = minf(p[0].y, minf(p[1].y, p[2].y));
        if (low > 0.13f || maxf(p[0].y, maxf(p[1].y, p[2].y)) < 0.0f) continue;
        const float reach = 0.6f * CELL;
        const int x0 = (int)std::floor((minf(p[0].x, minf(p[1].x, p[2].x)) - reach - MIN_X) / CELL), x1 = (int)std::floor((maxf(p[0].x, maxf(p[1].x, p[2].x)) + reach - MIN_X) / CELL);
        const int z0 = (int)std::floor((minf(p[0].z, minf(p[1].z, p[2].z)) - reach - MIN_Z) / CELL), z1 = (int)std::floor((maxf(p[0].z, maxf(p[1].z, p[2].z)) + reach - MIN_Z) / CELL);
        for (int z = z0 < 0 ? 0 : z0; z <= z1 && z < ROWS; ++z)
            for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < COLUMNS; ++x) {
                const float px = MIN_X + (x + 0.5f) * CELL, pz = MIN_Z + (z + 0.5f) * CELL;
                int left = 0, right = 0;
                bool near = false;
                for (int k = 0; k < 3; ++k) {
                    const vec3 &s = p[k], &e = p[(k + 1) % 3];
                    const float ex = e.x - s.x, ez = e.z - s.z, qx = px - s.x, qz = pz - s.z;
                    (ex * qz - ez * qx >= 0.0f ? left : right)++;
                    const float t = clampf((qx * ex + qz * ez) / maxf(ex * ex + ez * ez, 1e-9f), 0.0f, 1.0f);
                    const float dx = qx - t * ex, dz = qz - t * ez;
                    near = near || dx * dx + dz * dz < reach * reach;
                }
                if (near || left == 3 || right == 3) m_map[2 * (z * COLUMNS + x)] = 0;
            }
    }
}

void Grass::build(const StaticBatch* const* batches, int batchCount, float (*shade)(float, float)) {
    if (cfg.grassBlades <= 0.0f) return;
    m_map.assign(2 * COLUMNS * ROWS, 0);
    for (int z = 1; z < ROWS - 1; ++z)                   // no grass on the border of the map
        for (int x = 1; x < COLUMNS - 1; ++x) {
            m_map[2 * (z * COLUMNS + x)] = 255;
            m_map[2 * (z * COLUMNS + x) + 1] = (unsigned char)(127.0f * shade(MIN_X + (x + 0.5f) * CELL, MIN_Z + (z + 0.5f) * CELL));
        }
    for (int i = 0; i < batchCount; ++i) batches[i]->forEach([this](const MeshBuilder& b) { cover(b); });

    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, COLUMNS, ROWS, 0, GL_RG, GL_UNSIGNED_BYTE, &m_map[0]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    for (int i = 0; i < VARIANTS; ++i) {
        MeshBuilder b;
        growTile(b, 500u + i);
        m_tiles[i].upload(b);
    }
}

void Grass::draw(Renderer& r) const {
    if (!m_texture || r.isShadowPass()) return;
    const vec3 eye = r.cameraPosition();
    if (eye.y > RANGE) return;
    r.setGroundMap(m_texture, vec4(MIN_X, MIN_Z, 1.0f / (COLUMNS * CELL), 1.0f / (ROWS * CELL)));
    const int cx = (int)std::floor(eye.x / TILE), cz = (int)std::floor(eye.z / TILE), n = (int)std::ceil(RANGE / TILE);
    for (int z = cz - n; z <= cz + n; ++z)
        for (int x = cx - n; x <= cx + n; ++x) {
            const vec3 c((x + 0.5f) * TILE, 0.0f, (z + 0.5f) * TILE), half(0.5f * TILE + 0.1f, 0.0f, 0.5f * TILE + 0.1f);
            const float dx = maxf(0.0f, std::fabs(eye.x - c.x) - half.x), dz = maxf(0.0f, std::fabs(eye.z - c.z) - half.z);
            const float d = std::sqrt(dx * dx + eye.y * eye.y + dz * dz);
            if (d > RANGE || !r.isVisible(c - half, c + half + vec3(0.0f, 0.12f, 0.0f))) continue;
            const int blades = (int)(BLADES * saturate(cfg.grassBlades) * minf(1.0f, density(d) + 0.12f));
            // variant and direction depend on the place only
            const unsigned int h = (unsigned int)(x * 73856093) ^ (unsigned int)(z * 19349663);
            r.drawPart(m_tiles[(h >> 3) % VARIANTS], translate(c) * rotateY(0.5f * PI * ((h >> 6) & 3)), 0, 9 * blades);
        }
}
