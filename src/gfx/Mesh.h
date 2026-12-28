// =============================================================================
//  Mesh.h  -  Procedural geometry (MeshBuilder) and GPU meshes (Mesh)
// -----------------------------------------------------------------------------
//  Every object in the park is generated procedurally from a few primitives
//  (box, cylinder, cone, sphere, torus, disc, grid plane, tube, 3D text).
//  Each primitive is defined once in "unit" size and placed with a MODEL
//  MATRIX (translation * rotation * scale) - the transformation pipeline is
//  therefore used even while building the geometry.
// =============================================================================
#pragma once
#include <vector>
#include "gfx/GL.h"
#include "gfx/Material.h"
#include "math/MathLib.h"

// Interleaved vertex layout (72 bytes):
//   location 0: position   (vec3)
//   location 1: normal     (vec3)
//   location 2: color      (vec4)  rgb = albedo, a = emissive strength
//   location 3: material   (vec4)  x = k_a, y = k_d, z = k_s, w = shininess
//   location 4: surface    (vec4)  xyz = pattern coordinates in metres, w = SurfaceType
struct Vertex {
    vec3 position;
    vec3 normal;
    vec4 color;
    vec4 material;
    vec4 surface;
};

// Bones that move a vertex, for meshes with a skeleton (see motion.glsl).
struct BoneWeights {
    float bone[4], weight[4];
};

class MeshBuilder {
public:
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;

    void clear() { vertices.clear(); indices.clear(); }
    bool empty() const { return indices.empty(); }

    // ---- unit primitives, placed by the model matrix M ----
    // Round shapes get more segments than asked for if they are so big that their corners would
    // show (outline more than ROUNDNESS away from the true circle). Fewer than 6 segments are a
    // deliberate shape, e.g. the four-sided roof of a gate pillar.
    static constexpr float ROUNDNESS = 0.003f;                                // metres
    static int segmentsFor(float radius, int wanted);
    void addBox(const mat4& M, const Material& mat);                          // cube -0.5..0.5
    void addCylinder(const mat4& M, const Material& mat, int segments = 16, bool caps = true); // d=1, y -0.5..0.5
    void addCone(const mat4& M, const Material& mat, int segments = 16);      // base d=1 at y=-0.5, apex y=+0.5
    void addSphere(const mat4& M, const Material& mat, int slices = 16, int stacks = 10); // d=1
    void addHemisphere(const mat4& M, const Material& mat, int slices = 16, int stacks = 6); // top half, d=1
    void addTorus(const mat4& M, const Material& mat, float majorRadius, float minorRadius,
                  int ringSegments = 32, int tubeSegments = 8);                // in XZ plane around Y
    void addDisc(const mat4& M, const Material& mat, int segments = 24);      // d=1, y=0, faces +Y
    void addPlaneGrid(const mat4& M, const Material& mat, int divX, int divZ); // 1x1, y=0, faces +Y

    // ---- convenience helpers ----
    // Cylinder whose axis runs from a to b
    void addTube(const vec3& a, const vec3& b, float radius, const Material& mat, int segments = 8, bool caps = true);
    // Rectangular beam from a to b (width across, height roughly along upHint)
    void addBeam(const vec3& a, const vec3& b, float width, float height, const Material& mat,
                 const vec3& upHint = vec3(0, 1, 0));
    // Axis-aligned box given by centre and full size
    void addBlock(const vec3& center, const vec3& size, const Material& mat);
    // Extruded 3D text using the built-in 5x7 pixel font. One font pixel = 1 unit
    // in local space (glyph cell 6 x 7), text lies in the XY plane facing +Z.
    void addText(const char* text, const mat4& M, const Material& mat, float depth = 1.0f, bool centered = true);
    static float textWidthUnits(const char* text);

    // Append another builder, transformed by M (used for reusable "prefabs")
    void append(const MeshBuilder& other, const mat4& M);

    // Raw access for custom shapes (positions/normals already in final space).
    // Without explicit pattern coordinates they are derived from the position.
    unsigned int addVertex(const vec3& p, const vec3& n, const Material& mat);
    unsigned int addVertex(const vec3& p, const vec3& n, const Material& mat, const vec3& surfaceCoords);
    void addTriangle(unsigned int a, unsigned int b, unsigned int c);

private:
    struct Xform {
        mat4 M;
        mat3 N;
        bool flip;
        vec3 size;      // lengths of the primitive's axes in metres
        int  grain;     // longest axis: wood fibres and brushed metal run along it
        vec3 offset;    // different for every primitive, so no two boards look the same
        explicit Xform(const mat4& m);
    };
    unsigned int emit(const Xform& x, const vec3& p, const vec3& n, const Material& mat);
    void tri(const Xform& x, unsigned int a, unsigned int b, unsigned int c);
};

// A mesh uploaded to the GPU (VAO + VBO + EBO).
class Mesh {
public:
    Mesh() {}
    ~Mesh() { release(); }
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void upload(const MeshBuilder& builder);
    void uploadBones(const std::vector<BoneWeights>& weights);   // one per vertex, after upload()
    void draw(unsigned int firstIndex = 0, unsigned int indexCount = 0) const;    // count 0 = all
    void release();
    bool valid() const { return m_indexCount > 0; }
    unsigned int indexCount() const { return (unsigned int)m_indexCount; }
    unsigned int vertexCount() const { return m_vertexCount; }
    const vec3& boundsMin() const { return m_min; }
    const vec3& boundsMax() const { return m_max; }

private:
    GLuint m_vao = 0, m_vbo = 0, m_ebo = 0, m_boneVbo = 0;
    GLsizei m_indexCount = 0;
    unsigned int m_vertexCount = 0;
    vec3 m_min, m_max;
};
