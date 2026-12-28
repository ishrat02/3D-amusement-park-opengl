#include "gfx/Mesh.h"
#include "gfx/Font5x7.h"
#include <algorithm>
#include <cstring>

static_assert(sizeof(Vertex) == 72, "Vertex layout must be tightly packed (18 floats)");

// ============================================================ MeshBuilder ===

namespace {
// Pattern coordinates (metres) for materials that are laid out in object space.
vec3 objectCoords(const vec3& p, const vec3& n, SurfaceType type) {
    if (type != SurfaceType::Paving && type != SurfaceType::Planks && type != SurfaceType::Stone)
        return p;                                  // solid (3D) pattern
    // flat patterns: project along the dominant axis of the normal
    float ax = std::fabs(n.x), ay = std::fabs(n.y), az = std::fabs(n.z);
    if (ay >= ax && ay >= az) return vec3(p.x, p.z, 0.0f);
    if (ax >= az) return vec3(p.z, p.y, 0.0f);
    return vec3(p.x, p.y, 0.0f);
}

float unitHash(float v) { v = std::sin(v) * 43758.5453f; return v - std::floor(v); }
} // namespace

MeshBuilder::Xform::Xform(const mat4& m) : M(m), N(normalMatrix(m)), flip(determinant3(m) < 0.0f) {
    size = vec3(length(vec3(m.m[0], m.m[1], m.m[2])), length(vec3(m.m[4], m.m[5], m.m[6])),
                length(vec3(m.m[8], m.m[9], m.m[10])));
    grain = (size.x >= size.y && size.x >= size.z) ? 0 : (size.y >= size.z ? 1 : 2);
    float seed = m.m[12] * 12.9898f + m.m[13] * 78.233f + m.m[14] * 37.719f;
    offset = vec3(unitHash(seed), unitHash(seed + 1.7f), unitHash(seed + 4.1f)) * 10.0f;
}

int MeshBuilder::segmentsFor(float radius, int wanted) {
    if (wanted < 6 || radius <= ROUNDNESS) return wanted;
    // distance between arc and chord: r (1 - cos(pi / n))
    const int needed = (int)std::ceil(PI / std::acos(1.0f - ROUNDNESS / radius));
    return std::max(wanted, std::min(needed, 96));
}

unsigned int MeshBuilder::addVertex(const vec3& p, const vec3& n, const Material& mat) {
    return addVertex(p, n, mat, objectCoords(p, n, mat.surface));
}

unsigned int MeshBuilder::addVertex(const vec3& p, const vec3& n, const Material& mat, const vec3& q) {
    Vertex v;
    v.position = p;
    v.normal = normalize(n);
    v.color = vec4(mat.color, mat.emissive);
    v.material = vec4(mat.ka, mat.kd, mat.ks, mat.shininess);
    v.surface = vec4(q, (float)(int)mat.surface);
    vertices.push_back(v);
    return (unsigned int)(vertices.size() - 1);
}

void MeshBuilder::addTriangle(unsigned int a, unsigned int b, unsigned int c) {
    indices.push_back(a);
    indices.push_back(b);
    indices.push_back(c);
}

// Applies the model transform to one vertex: position by M, normal by the
// normal matrix (M^-1)^T.
unsigned int MeshBuilder::emit(const Xform& x, const vec3& p, const vec3& n, const Material& mat) {
    vec3 P = transformPoint(x.M, p), N = x.N * n;
    if (mat.surface != SurfaceType::Wood && mat.surface != SurfaceType::Bark &&
        mat.surface != SurfaceType::Metal && mat.surface != SurfaceType::Fabric)
        return addVertex(P, N, mat);
    // Pattern follows the primitive itself; x of the coordinates = grain direction.
    vec3 q = p * x.size;
    if (x.grain == 1) q = vec3(q.y, q.z, q.x);
    else if (x.grain == 2) q = vec3(q.z, q.x, q.y);
    return addVertex(P, N, mat, q + x.offset);
}

// Mirroring transforms (negative determinant) reverse the winding order.
void MeshBuilder::tri(const Xform& x, unsigned int a, unsigned int b, unsigned int c) {
    if (x.flip) addTriangle(a, c, b);
    else        addTriangle(a, b, c);
}

void MeshBuilder::addBox(const mat4& M, const Material& mat) {
    Xform x(M);
    // For every face: normal n and two tangent axes u, v with u x v = n
    const vec3 faces[6][3] = {
        {vec3( 1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1)},
        {vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 1, 0)},
        {vec3( 0, 1, 0), vec3(0, 0, 1), vec3(1, 0, 0)},
        {vec3( 0,-1, 0), vec3(1, 0, 0), vec3(0, 0, 1)},
        {vec3( 0, 0, 1), vec3(1, 0, 0), vec3(0, 1, 0)},
        {vec3( 0, 0,-1), vec3(0, 1, 0), vec3(1, 0, 0)},
    };
    for (int f = 0; f < 6; ++f) {
        vec3 n = faces[f][0], u = faces[f][1] * 0.5f, v = faces[f][2] * 0.5f;
        vec3 c = n * 0.5f;
        unsigned int i0 = emit(x, c - u - v, n, mat);
        unsigned int i1 = emit(x, c + u - v, n, mat);
        unsigned int i2 = emit(x, c + u + v, n, mat);
        unsigned int i3 = emit(x, c - u + v, n, mat);
        tri(x, i0, i1, i2);
        tri(x, i0, i2, i3);
    }
}

void MeshBuilder::addBlock(const vec3& center, const vec3& size, const Material& mat) {
    addBox(translate(center) * scale(size), mat);
}

void MeshBuilder::addCylinder(const mat4& M, const Material& mat, int seg, bool caps) {
    Xform x(M);
    seg = segmentsFor(0.5f * maxf(x.size.x, x.size.z), seg);
    unsigned int base = (unsigned int)vertices.size();
    for (int i = 0; i <= seg; ++i) {
        float a = TWO_PI * (float)i / (float)seg;
        vec3 n(std::cos(a), 0.0f, std::sin(a));
        emit(x, vec3(n.x * 0.5f, -0.5f, n.z * 0.5f), n, mat);   // bottom
        emit(x, vec3(n.x * 0.5f,  0.5f, n.z * 0.5f), n, mat);   // top
    }
    for (int i = 0; i < seg; ++i) {
        unsigned int b0 = base + i * 2, t0 = b0 + 1, b1 = b0 + 2, t1 = b0 + 3;
        tri(x, b0, t0, b1);
        tri(x, b1, t0, t1);
    }
    if (!caps) return;
    for (int side = 0; side < 2; ++side) {
        float y = side == 0 ? 0.5f : -0.5f;
        vec3 n(0.0f, side == 0 ? 1.0f : -1.0f, 0.0f);
        unsigned int center = emit(x, vec3(0.0f, y, 0.0f), n, mat);
        unsigned int ring = (unsigned int)vertices.size();
        for (int i = 0; i <= seg; ++i) {
            float a = TWO_PI * (float)i / (float)seg;
            emit(x, vec3(std::cos(a) * 0.5f, y, std::sin(a) * 0.5f), n, mat);
        }
        for (int i = 0; i < seg; ++i) {
            if (side == 0) tri(x, center, ring + i + 1, ring + i);
            else           tri(x, center, ring + i, ring + i + 1);
        }
    }
}

void MeshBuilder::addCone(const mat4& M, const Material& mat, int seg) {
    Xform x(M);
    seg = segmentsFor(0.5f * maxf(x.size.x, x.size.z), seg);
    unsigned int base = (unsigned int)vertices.size();
    for (int i = 0; i <= seg; ++i) {
        float a = TWO_PI * (float)i / (float)seg;
        float am = TWO_PI * ((float)i + 0.5f) / (float)seg;
        vec3 n = normalize(vec3(std::cos(a), 0.5f, std::sin(a)));
        vec3 nm = normalize(vec3(std::cos(am), 0.5f, std::sin(am)));
        emit(x, vec3(std::cos(a) * 0.5f, -0.5f, std::sin(a) * 0.5f), n, mat);
        emit(x, vec3(0.0f, 0.5f, 0.0f), nm, mat);   // apex (one per segment for smooth normals)
    }
    for (int i = 0; i < seg; ++i) {
        unsigned int b0 = base + i * 2, apex = b0 + 1, b1 = b0 + 2;
        tri(x, b0, apex, b1);
    }
    vec3 down(0.0f, -1.0f, 0.0f);
    unsigned int center = emit(x, vec3(0.0f, -0.5f, 0.0f), down, mat);
    unsigned int ring = (unsigned int)vertices.size();
    for (int i = 0; i <= seg; ++i) {
        float a = TWO_PI * (float)i / (float)seg;
        emit(x, vec3(std::cos(a) * 0.5f, -0.5f, std::sin(a) * 0.5f), down, mat);
    }
    for (int i = 0; i < seg; ++i) tri(x, center, ring + i, ring + i + 1);
}

void MeshBuilder::addSphere(const mat4& M, const Material& mat, int slices, int stacks) {
    Xform x(M);
    slices = segmentsFor(0.5f * maxf(x.size.x, x.size.z), slices);
    stacks = segmentsFor(0.5f * maxf(x.size.y, maxf(x.size.x, x.size.z)), 2 * stacks + 1) / 2;
    unsigned int base = (unsigned int)vertices.size();
    for (int i = 0; i <= stacks; ++i) {
        float phi = PI * (float)i / (float)stacks;         // 0 at top, PI at bottom
        for (int j = 0; j <= slices; ++j) {
            float theta = TWO_PI * (float)j / (float)slices;
            vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
            emit(x, n * 0.5f, n, mat);
        }
    }
    int row = slices + 1;
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < slices; ++j) {
            unsigned int v00 = base + i * row + j, v01 = v00 + 1;
            unsigned int v10 = v00 + row, v11 = v10 + 1;
            tri(x, v10, v00, v11);
            tri(x, v11, v00, v01);
        }
}

void MeshBuilder::addHemisphere(const mat4& M, const Material& mat, int slices, int stacks) {
    Xform x(M);
    slices = segmentsFor(0.5f * maxf(x.size.x, x.size.z), slices);
    stacks = segmentsFor(0.5f * maxf(x.size.y, maxf(x.size.x, x.size.z)), 4 * stacks + 3) / 4;
    unsigned int base = (unsigned int)vertices.size();
    for (int i = 0; i <= stacks; ++i) {
        float phi = 0.5f * PI * (float)i / (float)stacks;
        for (int j = 0; j <= slices; ++j) {
            float theta = TWO_PI * (float)j / (float)slices;
            vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
            emit(x, n * 0.5f, n, mat);
        }
    }
    int row = slices + 1;
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < slices; ++j) {
            unsigned int v00 = base + i * row + j, v01 = v00 + 1;
            unsigned int v10 = v00 + row, v11 = v10 + 1;
            tri(x, v10, v00, v11);
            tri(x, v11, v00, v01);
        }
}

void MeshBuilder::addTorus(const mat4& M, const Material& mat, float R, float r, int ringSeg, int tubeSeg) {
    Xform x(M);
    ringSeg = segmentsFor((R + r) * maxf(x.size.x, x.size.z), ringSeg);
    tubeSeg = segmentsFor(r * maxf(x.size.x, maxf(x.size.y, x.size.z)), tubeSeg);
    unsigned int base = (unsigned int)vertices.size();
    for (int i = 0; i <= ringSeg; ++i) {
        float u = TWO_PI * (float)i / (float)ringSeg;
        vec3 out(std::cos(u), 0.0f, std::sin(u));
        for (int j = 0; j <= tubeSeg; ++j) {
            float v = TWO_PI * (float)j / (float)tubeSeg;
            vec3 n = out * std::cos(v) + vec3(0.0f, std::sin(v), 0.0f);
            emit(x, out * R + n * r, n, mat);
        }
    }
    int row = tubeSeg + 1;
    for (int i = 0; i < ringSeg; ++i)
        for (int j = 0; j < tubeSeg; ++j) {
            unsigned int a = base + i * row + j, b = a + row, c = a + 1, d = b + 1;
            tri(x, a, c, b);
            tri(x, b, c, d);
        }
}

void MeshBuilder::addDisc(const mat4& M, const Material& mat, int seg) {
    Xform x(M);
    seg = segmentsFor(0.5f * maxf(x.size.x, x.size.z), seg);
    vec3 up(0.0f, 1.0f, 0.0f);
    unsigned int center = emit(x, vec3(0.0f), up, mat);
    unsigned int ring = (unsigned int)vertices.size();
    for (int i = 0; i <= seg; ++i) {
        float a = TWO_PI * (float)i / (float)seg;
        emit(x, vec3(std::cos(a) * 0.5f, 0.0f, std::sin(a) * 0.5f), up, mat);
    }
    for (int i = 0; i < seg; ++i) tri(x, center, ring + i + 1, ring + i);
}

void MeshBuilder::addPlaneGrid(const mat4& M, const Material& mat, int divX, int divZ) {
    Xform x(M);
    if (divX < 1) divX = 1;
    if (divZ < 1) divZ = 1;
    vec3 up(0.0f, 1.0f, 0.0f);
    unsigned int base = (unsigned int)vertices.size();
    for (int iz = 0; iz <= divZ; ++iz)
        for (int ix = 0; ix <= divX; ++ix)
            emit(x, vec3(-0.5f + (float)ix / divX, 0.0f, -0.5f + (float)iz / divZ), up, mat);
    int row = divX + 1;
    for (int iz = 0; iz < divZ; ++iz)
        for (int ix = 0; ix < divX; ++ix) {
            unsigned int p00 = base + iz * row + ix, p10 = p00 + 1;
            unsigned int p01 = p00 + row, p11 = p01 + 1;
            tri(x, p00, p01, p10);
            tri(x, p10, p01, p11);
        }
}

// Builds an orthonormal basis whose Y axis follows a->b, then places a unit
// cylinder with  M = T(midpoint) * [X Y Z] * S(2r, length, 2r).
void MeshBuilder::addTube(const vec3& a, const vec3& b, float radius, const Material& mat, int segments, bool caps) {
    vec3 axis = b - a;
    float len = length(axis);
    if (len < 1e-5f) return;
    vec3 Y = axis / len;
    vec3 ref = std::fabs(Y.y) < 0.95f ? vec3(0, 1, 0) : vec3(1, 0, 0);
    vec3 X = normalize(cross(Y, ref));
    vec3 Z = cross(X, Y);
    mat4 M;
    vec3 mid = (a + b) * 0.5f;
    M.m[0] = X.x * 2 * radius; M.m[1] = X.y * 2 * radius; M.m[2] = X.z * 2 * radius;
    M.m[4] = Y.x * len;        M.m[5] = Y.y * len;        M.m[6] = Y.z * len;
    M.m[8] = Z.x * 2 * radius; M.m[9] = Z.y * 2 * radius; M.m[10] = Z.z * 2 * radius;
    M.m[12] = mid.x; M.m[13] = mid.y; M.m[14] = mid.z;
    addCylinder(M, mat, segments, caps);
}

void MeshBuilder::addBeam(const vec3& a, const vec3& b, float width, float height, const Material& mat, const vec3& upHint) {
    vec3 axis = b - a;
    float len = length(axis);
    if (len < 1e-5f) return;
    vec3 Y = axis / len;
    vec3 hint = std::fabs(dot(normalize(upHint), Y)) > 0.98f ? vec3(1, 0, 0) : upHint;
    vec3 X = normalize(cross(Y, hint));
    vec3 Z = cross(X, Y);
    mat4 M;
    vec3 mid = (a + b) * 0.5f;
    M.m[0] = X.x * width;  M.m[1] = X.y * width;  M.m[2] = X.z * width;
    M.m[4] = Y.x * len;    M.m[5] = Y.y * len;    M.m[6] = Y.z * len;
    M.m[8] = Z.x * height; M.m[9] = Z.y * height; M.m[10] = Z.z * height;
    M.m[12] = mid.x; M.m[13] = mid.y; M.m[14] = mid.z;
    addBox(M, mat);
}

float MeshBuilder::textWidthUnits(const char* text) {
    int n = (int)std::strlen(text);
    return n > 0 ? (float)(n * 6 - 1) : 0.0f;
}

void MeshBuilder::addText(const char* text, const mat4& M, const Material& mat, float depth, bool centered) {
    float width = textWidthUnits(text);
    float ox = centered ? -width * 0.5f : 0.0f;
    float oy = centered ? -3.5f : 0.0f;
    for (int ci = 0; text[ci] != 0; ++ci) {
        const unsigned char* rows = fontGlyph(text[ci]);
        float cx = ox + (float)ci * 6.0f;
        for (int r = 0; r < 7; ++r) {
            unsigned char bits = rows[r];
            int col = 0;
            while (col < 5) {
                if (!(bits & (1 << (4 - col)))) { ++col; continue; }
                int start = col;
                while (col < 5 && (bits & (1 << (4 - col)))) ++col;
                float run = (float)(col - start);
                vec3 center(cx + (float)start + run * 0.5f, oy + 6.5f - (float)r, 0.0f);
                addBox(M * translate(center) * scale(run, 1.0f, depth), mat);
            }
        }
    }
}

void MeshBuilder::append(const MeshBuilder& other, const mat4& M) {
    Xform x(M);
    unsigned int base = (unsigned int)vertices.size();
    for (size_t i = 0; i < other.vertices.size(); ++i) {
        Vertex v = other.vertices[i];
        v.position = transformPoint(x.M, v.position);
        v.normal = normalize(x.N * v.normal);
        vertices.push_back(v);
    }
    for (size_t i = 0; i + 2 < other.indices.size(); i += 3)
        tri(x, base + other.indices[i], base + other.indices[i + 1], base + other.indices[i + 2]);
}

// ================================================================== Mesh ===

void Mesh::upload(const MeshBuilder& b) {
    release();
    if (b.empty()) return;

    m_min = vec3(1e30f);
    m_max = vec3(-1e30f);
    for (size_t i = 0; i < b.vertices.size(); ++i) {
        m_min = minv(m_min, b.vertices[i].position);
        m_max = maxv(m_max, b.vertices[i].position);
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ebo);
    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(b.vertices.size() * sizeof(Vertex)), &b.vertices[0], GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(b.indices.size() * sizeof(unsigned int)), &b.indices[0], GL_STATIC_DRAW);

    const GLsizei stride = (GLsizei)sizeof(Vertex);
    glEnableVertexAttribArray(0);   // position
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glEnableVertexAttribArray(1);   // normal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);   // colour + emissive
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(3);   // material (ka, kd, ks, shininess)
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(10 * sizeof(float)));
    glEnableVertexAttribArray(4);   // procedural pattern: coordinates + type
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(14 * sizeof(float)));

    glBindVertexArray(0);
    m_indexCount = (GLsizei)b.indices.size();
    m_vertexCount = (unsigned int)b.vertices.size();
}

void Mesh::uploadBones(const std::vector<BoneWeights>& w) {
    if (!m_vao || w.size() != m_vertexCount) return;
    glBindVertexArray(m_vao);
    glGenBuffers(1, &m_boneVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_boneVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(w.size() * sizeof(BoneWeights)), &w[0], GL_STATIC_DRAW);
    for (int i = 0; i < 2; ++i) {   // 5 = bone numbers, 6 = weights
        glEnableVertexAttribArray(5 + i);
        glVertexAttribPointer(5 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)sizeof(BoneWeights), (const void*)(i * 4 * sizeof(float)));
    }
    glBindVertexArray(0);
}

void Mesh::draw(unsigned int first, unsigned int count) const {
    if (!m_vao) return;
    glBindVertexArray(m_vao);
    glDrawElements(GL_TRIANGLES, count ? (GLsizei)count : m_indexCount, GL_UNSIGNED_INT, (const void*)(first * sizeof(unsigned int)));
}

void Mesh::release() {
    if (m_ebo) glDeleteBuffers(1, &m_ebo);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_boneVbo) glDeleteBuffers(1, &m_boneVbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_vao = m_vbo = m_ebo = m_boneVbo = 0;
    m_indexCount = 0;
    m_vertexCount = 0;
}
