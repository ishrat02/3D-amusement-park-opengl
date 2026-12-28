// =============================================================================
//  Sculpt.h  -  Smooth solids: signed distance functions turned into a mesh
// -----------------------------------------------------------------------------
//  A body is described by a function d(p): negative inside, zero on the surface,
//  positive outside. Simple shapes are melted together with smoothUnion(), which
//  gives soft transitions (shoulders, cheeks, fingers) that primitives placed next
//  to each other can never have.
//
//  sculpt() samples d on a grid and builds the surface with the SURFACE NETS method:
//  one vertex in every cell that is crossed by the surface (mean of the edge
//  crossings), one quad for every grid edge with a change of sign. The vertices are
//  then moved exactly onto the surface, and the normal is the gradient of d.
// =============================================================================
#pragma once
#include <cmath>
#include <vector>
#include "gfx/Mesh.h"

namespace sculpting {

// ---- distance functions -------------------------------------------------------
inline float sphere(const vec3& p, const vec3& c, float r) { return length(p - c) - r; }

inline float ellipsoid(const vec3& p, const vec3& c, const vec3& r) {
    vec3 q = p - c;
    float k0 = length(vec3(q.x / r.x, q.y / r.y, q.z / r.z));
    float k1 = length(vec3(q.x / (r.x * r.x), q.y / (r.y * r.y), q.z / (r.z * r.z)));
    return k1 < 1e-6f ? -minf(r.x, minf(r.y, r.z)) : k0 * (k0 - 1.0f) / k1;
}

// Segment a-b with radius ra at a and rb at b
inline float limb(const vec3& p, const vec3& a, const vec3& b, float ra, float rb) {
    vec3 pa = p - a, ba = b - a;
    float h = saturate(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h) - (ra + (rb - ra) * h);
}

inline float roundBox(const vec3& p, const vec3& c, const vec3& half, float r) {
    vec3 q(std::fabs(p.x - c.x) - half.x + r, std::fabs(p.y - c.y) - half.y + r, std::fabs(p.z - c.z) - half.z + r);
    vec3 o(maxf(q.x, 0.0f), maxf(q.y, 0.0f), maxf(q.z, 0.0f));
    return length(o) + minf(maxf(q.x, maxf(q.y, q.z)), 0.0f) - r;
}

// Union with a soft transition about k wide / cut out of a solid with a soft edge
inline float smoothUnion(float a, float b, float k) {
    float h = maxf(k - std::fabs(a - b), 0.0f) / k;
    return minf(a, b) - h * h * k * 0.25f;
}
inline float smoothCut(float a, float hole, float k) { return -smoothUnion(-a, hole, k); }
// Part of a that lies inside b, with a rounded edge
inline float smoothBoth(float a, float b, float k) { return -smoothUnion(-a, -b, k); }

// ---- grid ---------------------------------------------------------------------
// Coordinates of the grid planes along one axis; fine where detail is needed.
struct Axis {
    std::vector<float> at;
    explicit Axis(float start) { at.push_back(start); }
    Axis& to(float end, float step) {
        float from = at.back();
        int n = maxi(1, (int)std::ceil((end - from) / step - 0.01f));
        for (int i = 1; i <= n; ++i) at.push_back(from + (end - from) * (float)i / (float)n);
        return *this;
    }
};

// Calls emitVertex(position, normal) -> index and emitTriangle(a, b, c).
template <class Distance, class EmitVertex, class EmitTriangle>
void sculpt(const Axis& X, const Axis& Y, const Axis& Z, const Distance& d, EmitVertex emitVertex, EmitTriangle emitTriangle) {
    const int nx = (int)X.at.size(), ny = (int)Y.at.size(), nz = (int)Z.at.size(), BLOCK = 6;
    std::vector<float> value(nx * ny * nz);
    auto id = [&](int i, int j, int k) { return (k * ny + j) * nx + i; };
    // Blocks far from the surface are filled with one sample: saves most of the work.
    for (int k0 = 0; k0 < nz; k0 += BLOCK)
        for (int j0 = 0; j0 < ny; j0 += BLOCK)
            for (int i0 = 0; i0 < nx; i0 += BLOCK) {
                int i1 = mini(i0 + BLOCK, nx) - 1, j1 = mini(j0 + BLOCK, ny) - 1, k1 = mini(k0 + BLOCK, nz) - 1;
                vec3 lo(X.at[i0], Y.at[j0], Z.at[k0]), hi(X.at[i1], Y.at[j1], Z.at[k1]);
                float middle = d((lo + hi) * 0.5f);
                bool far = std::fabs(middle) > length(hi - lo) * 0.5f * 1.4f + 0.006f;
                for (int k = k0; k <= k1; ++k)
                    for (int j = j0; j <= j1; ++j)
                        for (int i = i0; i <= i1; ++i)
                            value[id(i, j, k)] = far ? middle : d(vec3(X.at[i], Y.at[j], Z.at[k]));
            }

    std::vector<int> vertex(nx * ny * nz, -1);
    for (int k = 0; k + 1 < nz; ++k)
        for (int j = 0; j + 1 < ny; ++j)
            for (int i = 0; i + 1 < nx; ++i) {
                float v[8];
                int inside = 0;
                for (int c = 0; c < 8; ++c) {
                    v[c] = value[id(i + (c & 1), j + ((c >> 1) & 1), k + (c >> 2))];
                    if (v[c] < 0.0f) ++inside;
                }
                if (inside == 0 || inside == 8) continue;
                vec3 sum(0.0f), lo(X.at[i], Y.at[j], Z.at[k]), hi(X.at[i + 1], Y.at[j + 1], Z.at[k + 1]);
                int crossings = 0;
                for (int c = 0; c < 8; ++c)
                    for (int axis = 0; axis < 3; ++axis) {
                        int e = c | (1 << axis);
                        if (e == c || (v[c] < 0.0f) == (v[e] < 0.0f)) continue;
                        float t = v[c] / (v[c] - v[e]);
                        vec3 a((c & 1) ? hi.x : lo.x, (c & 2) ? hi.y : lo.y, (c & 4) ? hi.z : lo.z);
                        vec3 b((e & 1) ? hi.x : lo.x, (e & 2) ? hi.y : lo.y, (e & 4) ? hi.z : lo.z);
                        sum += mix(a, b, t);
                        ++crossings;
                    }
                vec3 p = sum * (1.0f / crossings);
                // move the vertex onto the surface: slope from the corner values, Newton step
                vec3 g((v[1] + v[3] + v[5] + v[7] - v[0] - v[2] - v[4] - v[6]) / (4.0f * (hi.x - lo.x)),
                       (v[2] + v[3] + v[6] + v[7] - v[0] - v[1] - v[4] - v[5]) / (4.0f * (hi.y - lo.y)),
                       (v[4] + v[5] + v[6] + v[7] - v[0] - v[1] - v[2] - v[3]) / (4.0f * (hi.z - lo.z)));
                p = maxv(lo, minv(hi, p - g * (d(p) / maxf(dot(g, g), 0.25f))));
                // normal = gradient of d, from four samples at the corners of a tetrahedron
                const float h = 0.0010f;
                float a = d(p + vec3(h, -h, -h)), b = d(p + vec3(-h, -h, h)), c = d(p + vec3(-h, h, -h)), e = d(p + vec3(h, h, h));
                vec3 n = normalize(vec3(a - b - c + e, c + e - a - b, b + e - a - c));
                vertex[id(i, j, k)] = (int)emitVertex(p, n);
            }

    for (int k = 0; k + 1 < nz; ++k)
        for (int j = 0; j + 1 < ny; ++j)
            for (int i = 0; i + 1 < nx; ++i) {
                bool in = value[id(i, j, k)] < 0.0f;
                for (int axis = 0; axis < 3; ++axis) {
                    int di = axis == 0, dj = axis == 1, dk = axis == 2;
                    if ((!di && i == 0) || (!dj && j == 0) || (!dk && k == 0)) continue;      // no cell on the other side
                    if (in == (value[id(i + di, j + dj, k + dk)] < 0.0f)) continue;
                    // the four cells around this grid edge
                    int ui = axis == 2, uj = axis == 0, uk = axis == 1;      // u = next axis, v = the one after
                    int vi = axis == 1, vj = axis == 2, vk = axis == 0;
                    int a = vertex[id(i - ui - vi, j - uj - vj, k - uk - vk)], b = vertex[id(i - vi, j - vj, k - vk)];
                    int c = vertex[id(i, j, k)], e = vertex[id(i - ui, j - uj, k - uk)];
                    if (a < 0 || b < 0 || c < 0 || e < 0) continue;
                    if (in) { emitTriangle(a, b, c); emitTriangle(a, c, e); }
                    else    { emitTriangle(a, c, b); emitTriangle(a, e, c); }
                }
            }
}

} // namespace sculpting
