// =============================================================================
//  PathCurve.h  -  Closed 3D track curve parameterised by ARC LENGTH
// -----------------------------------------------------------------------------
//  1. The track is defined by control points P0..Pn-1 (closed loop).
//  2. A uniform Catmull-Rom spline passes through every control point:
//        P(t) = 0.5 * ( 2P1 + (-P0 + P2) t + (2P0 - 5P1 + 4P2 - P3) t^2
//                     + (-P0 + 3P1 - 3P2 + P3) t^3 ),   t in [0,1]
//  3. The spline is sampled densely and re-sampled at equal distances, so a
//     vehicle can be placed by its travelled distance s (metres) instead of t.
//  4. For every sample a local frame (forward, up, right) is stored:
//        forward T = dP/ds (tangent)
//        right   = normalize(T x worldUp),   up = right x T
//     rotated about T by a banking angle derived from the curve's horizontal
//     curvature  kappa:   bank = atan(kappa * v_design^2 / g)
//  The frame becomes the vehicle's model matrix (orientation along the track).
// =============================================================================
#pragma once
#include <vector>
#include "math/MathLib.h"

class PathCurve {
public:
    void buildFromCatmullRom(const std::vector<vec3>& controlPoints, float spacing = 0.25f);
    void buildFromPolyline(const std::vector<vec3>& points, float spacing = 0.25f);
    void computeBanking(float designSpeed, float maxBankDegrees, float gravity);

    float length() const { return m_length; }
    vec3  position(float s) const;
    std::vector<vec3> points(float spacing) const {
        std::vector<vec3> p;
        for (float s = 0.0f; s < m_length; s += spacing) p.push_back(position(s));
        return p;
    }
    vec3  tangent(float s) const;
    float bank(float s) const;
    void  frame(float s, vec3& pos, vec3& forward, vec3& up, vec3& right) const;
    mat4  transform(float s) const;               // right / up / -forward / position
    float controlPointDistance(int index) const;  // arc length at a control point
    // distance travelling forward from a to b along the closed loop
    float forwardDistance(float from, float to) const { return wrapf(to - from, m_length); }

private:
    void resample(const std::vector<vec3>& dense, const std::vector<int>& controlIndices, float spacing);

    std::vector<vec3>  m_points;     // uniformly spaced samples
    std::vector<vec3>  m_tangents;
    std::vector<float> m_bank;
    std::vector<float> m_controlS;
    float m_spacing = 0.25f;
    float m_length = 0.0f;
};
