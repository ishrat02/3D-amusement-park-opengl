// =============================================================================
//  MathLib.h  -  Self-written 3D math library (vectors, matrices, transforms)
// -----------------------------------------------------------------------------
//  All transformation matrices used by the project are built HERE by hand so
//  that every step of the graphics pipeline can be explained:
//
//      translate()  rotateX/Y/Z()  rotate()  scale()   -> Model matrix  M
//      lookAt()                                        -> View matrix   V
//      perspective() / ortho()                         -> Projection    P
//
//      clip position = P * V * M * vertex
//
//  Matrices are stored COLUMN-MAJOR (same as OpenGL / GLSL):  m[col * 4 + row]
// =============================================================================
#pragma once
#include <cmath>
#include <stddef.h>   // global size_t

const float PI     = 3.14159265358979323846f;
const float TWO_PI = 2.0f * PI;

inline float radians(float deg) { return deg * (PI / 180.0f); }
inline float degrees(float rad) { return rad * (180.0f / PI); }
inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float saturate(float x) { return clampf(x, 0.0f, 1.0f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float signf(float x) { return x > 0.0f ? 1.0f : (x < 0.0f ? -1.0f : 0.0f); }
inline int mini(int a, int b) { return a < b ? a : b; }
inline int maxi(int a, int b) { return a > b ? a : b; }

// Wrap x into [0, m)
inline float wrapf(float x, float m) {
    float r = std::fmod(x, m);
    return r < 0.0f ? r + m : r;
}

// ---------------------------------------------------------------- easing ----
// Easing functions used by the animation system (all map [0,1] -> [0,1]).
inline float smoothstep01(float t) { t = saturate(t); return t * t * (3.0f - 2.0f * t); }
inline float smoothstep(float e0, float e1, float x) { return smoothstep01((x - e0) / (e1 - e0)); }
inline float easeInQuad(float t) { t = saturate(t); return t * t; }
inline float easeOutQuad(float t) { t = saturate(t); return 1.0f - (1.0f - t) * (1.0f - t); }
inline float easeInOutSine(float t) { t = saturate(t); return 0.5f - 0.5f * std::cos(PI * t); }

// Frame-rate independent exponential approach: value moves toward target.
inline float expApproach(float value, float target, float rate, float dt) {
    return target + (value - target) * std::exp(-rate * dt);
}

// ================================================================== vec2 ====
struct vec2 {
    float x, y;
    vec2() : x(0), y(0) {}
    vec2(float s) : x(s), y(s) {}
    vec2(float x_, float y_) : x(x_), y(y_) {}
};
inline vec2 operator+(const vec2& a, const vec2& b) { return vec2(a.x + b.x, a.y + b.y); }
inline vec2 operator-(const vec2& a, const vec2& b) { return vec2(a.x - b.x, a.y - b.y); }
inline vec2 operator*(const vec2& a, float s) { return vec2(a.x * s, a.y * s); }
inline float dot(const vec2& a, const vec2& b) { return a.x * b.x + a.y * b.y; }
inline float length(const vec2& a) { return std::sqrt(dot(a, a)); }

// ================================================================== vec3 ====
struct vec3 {
    float x, y, z;
    vec3() : x(0), y(0), z(0) {}
    vec3(float s) : x(s), y(s), z(s) {}
    vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    float&       operator[](int i)       { return (&x)[i]; }
    const float& operator[](int i) const { return (&x)[i]; }
    vec3& operator+=(const vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    vec3& operator-=(const vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
inline vec3 operator+(const vec3& a, const vec3& b) { return vec3(a.x + b.x, a.y + b.y, a.z + b.z); }
inline vec3 operator-(const vec3& a, const vec3& b) { return vec3(a.x - b.x, a.y - b.y, a.z - b.z); }
inline vec3 operator-(const vec3& a) { return vec3(-a.x, -a.y, -a.z); }
inline vec3 operator*(const vec3& a, const vec3& b) { return vec3(a.x * b.x, a.y * b.y, a.z * b.z); }
inline vec3 operator*(const vec3& a, float s) { return vec3(a.x * s, a.y * s, a.z * s); }
inline vec3 operator*(float s, const vec3& a) { return vec3(a.x * s, a.y * s, a.z * s); }
inline vec3 operator/(const vec3& a, float s) { return vec3(a.x / s, a.y / s, a.z / s); }

inline float dot(const vec3& a, const vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec3 cross(const vec3& a, const vec3& b) {
    return vec3(a.y * b.z - a.z * b.y,
                a.z * b.x - a.x * b.z,
                a.x * b.y - a.y * b.x);
}
inline float length(const vec3& a) { return std::sqrt(dot(a, a)); }
inline float distance(const vec3& a, const vec3& b) { return length(a - b); }
inline vec3 normalize(const vec3& a) {
    float len = length(a);
    return len > 1e-8f ? a / len : vec3(0.0f, 1.0f, 0.0f);
}
inline vec3 mix(const vec3& a, const vec3& b, float t) { return a + (b - a) * t; }
inline vec3 minv(const vec3& a, const vec3& b) { return vec3(minf(a.x, b.x), minf(a.y, b.y), minf(a.z, b.z)); }
inline vec3 maxv(const vec3& a, const vec3& b) { return vec3(maxf(a.x, b.x), maxf(a.y, b.y), maxf(a.z, b.z)); }
inline float horizontalDistance(const vec3& a, const vec3& b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}
// Colour helper: 0..255 sRGB integers -> 0..1 floats
inline vec3 rgb(int r, int g, int b) { return vec3(r / 255.0f, g / 255.0f, b / 255.0f); }

// ================================================================== vec4 ====
struct vec4 {
    float x, y, z, w;
    vec4() : x(0), y(0), z(0), w(0) {}
    vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    vec4(const vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}
    vec3 xyz() const { return vec3(x, y, z); }
    float&       operator[](int i)       { return (&x)[i]; }
    const float& operator[](int i) const { return (&x)[i]; }
};
inline float dot(const vec4& a, const vec4& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

// ================================================================== mat3 ====
// Used only for the NORMAL MATRIX (inverse-transpose of the model matrix 3x3).
struct mat3 {
    float m[9];
    mat3() { for (int i = 0; i < 9; ++i) m[i] = (i % 4 == 0) ? 1.0f : 0.0f; }
    const float* ptr() const { return m; }
};
inline vec3 operator*(const mat3& a, const vec3& v) {
    return vec3(a.m[0] * v.x + a.m[3] * v.y + a.m[6] * v.z,
                a.m[1] * v.x + a.m[4] * v.y + a.m[7] * v.z,
                a.m[2] * v.x + a.m[5] * v.y + a.m[8] * v.z);
}

// ================================================================== mat4 ====
struct mat4 {
    float m[16];
    mat4() { for (int i = 0; i < 16; ++i) m[i] = (i % 5 == 0) ? 1.0f : 0.0f; }   // identity
    float&       at(int col, int row)       { return m[col * 4 + row]; }
    const float& at(int col, int row) const { return m[col * 4 + row]; }
    vec3 column3(int c) const { return vec3(m[c * 4 + 0], m[c * 4 + 1], m[c * 4 + 2]); }
    vec3 translation() const { return column3(3); }
    const float* ptr() const { return m; }
};

// Matrix product  (a * b) : applies b first, then a.
inline mat4 operator*(const mat4& a, const mat4& b) {
    mat4 r;
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    return r;
}
inline vec4 operator*(const mat4& a, const vec4& v) {
    vec4 r;
    for (int row = 0; row < 4; ++row)
        r[row] = a.m[row] * v.x + a.m[4 + row] * v.y + a.m[8 + row] * v.z + a.m[12 + row] * v.w;
    return r;
}
// Transform a POINT (w = 1, so translation applies)
inline vec3 transformPoint(const mat4& a, const vec3& p) { return (a * vec4(p, 1.0f)).xyz(); }
// Transform a DIRECTION (w = 0, so translation is ignored)
inline vec3 transformVector(const mat4& a, const vec3& d) { return (a * vec4(d, 0.0f)).xyz(); }

// ---------------------------------------------------- TRANSLATION matrix ----
//  | 1 0 0 tx |
//  | 0 1 0 ty |
//  | 0 0 1 tz |
//  | 0 0 0 1  |
inline mat4 translate(const vec3& t) {
    mat4 r;
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}
inline mat4 translate(float x, float y, float z) { return translate(vec3(x, y, z)); }

// -------------------------------------------------------- SCALING matrix ----
//  | sx 0  0  0 |
//  | 0  sy 0  0 |
//  | 0  0  sz 0 |
//  | 0  0  0  1 |
inline mat4 scale(const vec3& s) {
    mat4 r;
    r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
    return r;
}
inline mat4 scale(float x, float y, float z) { return scale(vec3(x, y, z)); }
inline mat4 scale(float s) { return scale(vec3(s, s, s)); }

// ------------------------------------------------------- ROTATION matrices --
//  Rx(a) = | 1   0    0   |   Ry(a) = |  cos 0 sin |   Rz(a) = | cos -sin 0 |
//          | 0  cos -sin  |           |   0  1  0  |           | sin  cos 0 |
//          | 0  sin  cos  |           | -sin 0 cos |           |  0    0  1 |
inline mat4 rotateX(float a) {
    mat4 r; float c = std::cos(a), s = std::sin(a);
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
}
inline mat4 rotateY(float a) {
    mat4 r; float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
}
inline mat4 rotateZ(float a) {
    mat4 r; float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
    return r;
}
// Rotation about an arbitrary unit axis (Rodrigues' rotation formula)
inline mat4 rotate(float a, const vec3& axisIn) {
    vec3 ax = normalize(axisIn);
    float c = std::cos(a), s = std::sin(a), t = 1.0f - c;
    float x = ax.x, y = ax.y, z = ax.z;
    mat4 r;
    r.m[0] = t * x * x + c;     r.m[1] = t * x * y + s * z; r.m[2]  = t * x * z - s * y;
    r.m[4] = t * x * y - s * z; r.m[5] = t * y * y + c;     r.m[6]  = t * y * z + s * x;
    r.m[8] = t * x * z + s * y; r.m[9] = t * y * z - s * x; r.m[10] = t * z * z + c;
    return r;
}

// Build a matrix from an orthonormal frame. Local -Z = forward, +Y = up, +X = right.
inline mat4 frameMatrix(const vec3& origin, const vec3& right, const vec3& up, const vec3& forward) {
    mat4 r;
    r.m[0] = right.x;    r.m[1] = right.y;    r.m[2]  = right.z;
    r.m[4] = up.x;       r.m[5] = up.y;       r.m[6]  = up.z;
    r.m[8] = -forward.x; r.m[9] = -forward.y; r.m[10] = -forward.z;
    r.m[12] = origin.x;  r.m[13] = origin.y;  r.m[14] = origin.z;
    return r;
}

// ----------------------------------------------------------- VIEW matrix ----
// Camera at 'eye' looking at 'center'. Builds the camera basis (s, u, -f) and
// moves the world so that the camera sits at the origin looking down -Z.
inline mat4 lookAt(const vec3& eye, const vec3& center, const vec3& upHint) {
    vec3 f = normalize(center - eye);      // forward
    vec3 s = normalize(cross(f, upHint));  // right
    vec3 u = cross(s, f);                  // true up
    mat4 r;
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, eye);
    r.m[13] = -dot(u, eye);
    r.m[14] =  dot(f, eye);
    return r;
}

// ---------------------------------------------- PERSPECTIVE PROJECTION ----
//  f = 1 / tan(fovY / 2)
//  | f/aspect  0        0                   0              |
//  | 0         f        0                   0              |
//  | 0         0  (far+near)/(near-far)  2*far*near/(near-far) |
//  | 0         0       -1                   0              |
//  The -1 copies -z into w, producing the perspective divide (x/w, y/w).
inline mat4 perspective(float fovYRadians, float aspect, float nearPlane, float farPlane) {
    float f = 1.0f / std::tan(fovYRadians * 0.5f);
    mat4 r;
    r.m[0]  = f / aspect;
    r.m[5]  = f;
    r.m[10] = (farPlane + nearPlane) / (nearPlane - farPlane);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * farPlane * nearPlane) / (nearPlane - farPlane);
    r.m[15] = 0.0f;
    return r;
}

// ---------------------------------------------- ORTHOGRAPHIC PROJECTION ----
// Used for the sun's shadow map and for the 2D HUD.
inline mat4 ortho(float l, float r_, float b, float t, float n, float f) {
    mat4 r;
    r.m[0]  = 2.0f / (r_ - l);
    r.m[5]  = 2.0f / (t - b);
    r.m[10] = -2.0f / (f - n);
    r.m[12] = -(r_ + l) / (r_ - l);
    r.m[13] = -(t + b) / (t - b);
    r.m[14] = -(f + n) / (f - n);
    return r;
}

inline mat4 transpose(const mat4& a) {
    mat4 r;
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row) r.m[c * 4 + row] = a.m[row * 4 + c];
    return r;
}

// General 4x4 inverse (cofactor expansion).
inline mat4 inverse(const mat4& mat) {
    const float* m = mat.m;
    float inv[16];
    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];
    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    mat4 r;
    if (std::fabs(det) < 1e-12f) return r;
    float invDet = 1.0f / det;
    for (int i = 0; i < 16; ++i) r.m[i] = inv[i] * invDet;
    return r;
}

// Determinant of the upper-left 3x3 (sign tells us if a transform mirrors geometry)
inline float determinant3(const mat4& a) {
    vec3 c0 = a.column3(0), c1 = a.column3(1), c2 = a.column3(2);
    return dot(c0, cross(c1, c2));
}

// ----------------------------------------------------------- NORMAL MATRIX --
// Normals must be transformed by (M^-1)^T (upper 3x3) so they stay perpendicular
// to surfaces under non-uniform scaling.  For a 3x3 matrix with columns a,b,c:
//     (M^-1)^T = [ b x c , c x a , a x b ] / det(M)
inline mat3 normalMatrix(const mat4& model) {
    vec3 a = model.column3(0), b = model.column3(1), c = model.column3(2);
    vec3 r0 = cross(b, c), r1 = cross(c, a), r2 = cross(a, b);
    float det = dot(a, r0);
    float inv = (std::fabs(det) > 1e-12f) ? 1.0f / det : 1.0f;
    mat3 n;
    n.m[0] = r0.x * inv; n.m[1] = r0.y * inv; n.m[2] = r0.z * inv;
    n.m[3] = r1.x * inv; n.m[4] = r1.y * inv; n.m[5] = r1.z * inv;
    n.m[6] = r2.x * inv; n.m[7] = r2.y * inv; n.m[8] = r2.z * inv;
    return n;
}

// ================================================================ Frustum ===
// View-frustum planes extracted from a combined (P*V) matrix (Gribb/Hartmann).
// Used to skip drawing static scenery chunks that are outside the camera view.
struct Frustum {
    vec4 planes[6];
    void fromMatrix(const mat4& vp) {
        const float* m = vp.m;
        vec4 row0(m[0], m[4], m[8], m[12]);
        vec4 row1(m[1], m[5], m[9], m[13]);
        vec4 row2(m[2], m[6], m[10], m[14]);
        vec4 row3(m[3], m[7], m[11], m[15]);
        for (int i = 0; i < 4; ++i) {
            planes[0][i] = row3[i] + row0[i];   // left
            planes[1][i] = row3[i] - row0[i];   // right
            planes[2][i] = row3[i] + row1[i];   // bottom
            planes[3][i] = row3[i] - row1[i];   // top
            planes[4][i] = row3[i] + row2[i];   // near
            planes[5][i] = row3[i] - row2[i];   // far
        }
    }
    bool intersectsAABB(const vec3& mn, const vec3& mx) const {
        for (int i = 0; i < 6; ++i) {
            const vec4& p = planes[i];
            // "positive vertex": the box corner furthest along the plane normal
            vec3 pv(p.x >= 0 ? mx.x : mn.x, p.y >= 0 ? mx.y : mn.y, p.z >= 0 ? mx.z : mn.z);
            if (p.x * pv.x + p.y * pv.y + p.z * pv.z + p.w < 0.0f) return false;
        }
        return true;
    }
};

// Small deterministic random generator (so the park layout is identical every run)
struct Random {
    unsigned int state;
    explicit Random(unsigned int seed = 12345u) : state(seed) {}
    unsigned int nextUInt() { state = state * 1664525u + 1013904223u; return state; }
    float next01() { return (nextUInt() >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * next01(); }
};
