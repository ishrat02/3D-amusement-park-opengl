#include "anim/PathCurve.h"

// Uniform Catmull-Rom spline segment between P1 and P2
static vec3 catmullRom(const vec3& p0, const vec3& p1, const vec3& p2, const vec3& p3, float t) {
    float t2 = t * t, t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-1.0f * p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-1.0f * p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

void PathCurve::buildFromCatmullRom(const std::vector<vec3>& ctrl, float spacing) {
    const int n = (int)ctrl.size();
    const int stepsPerSegment = 64;
    std::vector<vec3> dense;
    std::vector<int> controlIndices;
    for (int i = 0; i < n; ++i) {
        const vec3& p0 = ctrl[(i - 1 + n) % n];
        const vec3& p1 = ctrl[i];
        const vec3& p2 = ctrl[(i + 1) % n];
        const vec3& p3 = ctrl[(i + 2) % n];
        controlIndices.push_back((int)dense.size());
        for (int k = 0; k < stepsPerSegment; ++k)
            dense.push_back(catmullRom(p0, p1, p2, p3, (float)k / (float)stepsPerSegment));
    }
    resample(dense, controlIndices, spacing);
}

void PathCurve::buildFromPolyline(const std::vector<vec3>& points, float spacing) {
    std::vector<int> controlIndices;
    for (int i = 0; i < (int)points.size(); ++i) controlIndices.push_back(i);
    resample(points, controlIndices, spacing);
}

// Re-samples a closed polyline at equal arc-length intervals.
void PathCurve::resample(const std::vector<vec3>& dense, const std::vector<int>& controlIndices, float spacing) {
    const int n = (int)dense.size();
    std::vector<float> cumulative(n + 1, 0.0f);
    for (int i = 0; i < n; ++i)
        cumulative[i + 1] = cumulative[i] + distance(dense[i], dense[(i + 1) % n]);
    m_length = cumulative[n];

    int count = (int)(m_length / spacing + 0.5f);
    if (count < 4) count = 4;
    m_spacing = m_length / (float)count;

    m_points.resize(count);
    int j = 0;
    for (int k = 0; k < count; ++k) {
        float target = k * m_spacing;
        while (j < n - 1 && cumulative[j + 1] < target) ++j;
        float segLen = cumulative[j + 1] - cumulative[j];
        float t = segLen > 1e-6f ? (target - cumulative[j]) / segLen : 0.0f;
        m_points[k] = mix(dense[j], dense[(j + 1) % n], t);
    }

    m_tangents.resize(count);
    for (int k = 0; k < count; ++k)
        m_tangents[k] = normalize(m_points[(k + 1) % count] - m_points[(k - 1 + count) % count]);

    m_bank.assign(count, 0.0f);
    m_controlS.clear();
    for (size_t i = 0; i < controlIndices.size(); ++i) m_controlS.push_back(cumulative[controlIndices[i]]);
}

// bank = atan(kappa * v^2 / g): the track tilts so that the resulting force on
// the riders points "down" into the seat in a curve driven at designSpeed.
void PathCurve::computeBanking(float designSpeed, float maxBankDeg, float gravity) {
    const int count = (int)m_points.size();
    std::vector<float> raw(count, 0.0f);
    for (int k = 0; k < count; ++k) {
        vec3 tp = m_tangents[(k - 1 + count) % count];
        vec3 tn = m_tangents[(k + 1) % count];
        vec3 hp = normalize(vec3(tp.x, 0.0f, tp.z));
        vec3 hn = normalize(vec3(tn.x, 0.0f, tn.z));
        float crossY = hp.z * hn.x - hp.x * hn.z;              // > 0 for a left turn
        float kappa = std::asin(clampf(crossY, -1.0f, 1.0f)) / (2.0f * m_spacing);
        float b = std::atan(kappa * designSpeed * designSpeed / gravity);
        raw[k] = clampf(b, -radians(maxBankDeg), radians(maxBankDeg));
    }
    // smooth the banking so the rails twist gradually
    const int window = 12;
    for (int pass = 0; pass < 4; ++pass) {
        std::vector<float> smooth(count, 0.0f);
        for (int k = 0; k < count; ++k) {
            float sum = 0.0f;
            for (int w = -window; w <= window; ++w) sum += raw[(k + w + count) % count];
            smooth[k] = sum / (float)(2 * window + 1);
        }
        raw.swap(smooth);
    }
    m_bank = raw;
}

vec3 PathCurve::position(float s) const {
    const int count = (int)m_points.size();
    float f = wrapf(s, m_length) / m_spacing;
    int i = (int)f;
    float t = f - (float)i;
    i %= count;
    return mix(m_points[i], m_points[(i + 1) % count], t);
}

vec3 PathCurve::tangent(float s) const {
    const int count = (int)m_points.size();
    float f = wrapf(s, m_length) / m_spacing;
    int i = (int)f;
    float t = f - (float)i;
    i %= count;
    return normalize(mix(m_tangents[i], m_tangents[(i + 1) % count], t));
}

float PathCurve::bank(float s) const {
    const int count = (int)m_points.size();
    float f = wrapf(s, m_length) / m_spacing;
    int i = (int)f;
    float t = f - (float)i;
    i %= count;
    return lerpf(m_bank[i], m_bank[(i + 1) % count], t);
}

void PathCurve::frame(float s, vec3& pos, vec3& forward, vec3& up, vec3& right) const {
    pos = position(s);
    forward = tangent(s);
    vec3 right0 = normalize(cross(forward, vec3(0.0f, 1.0f, 0.0f)));
    vec3 up0 = cross(right0, forward);
    float b = bank(s);
    float c = std::cos(b), sn = std::sin(b);
    right = right0 * c + up0 * sn;     // rotate the frame about the tangent
    up = up0 * c - right0 * sn;
}

mat4 PathCurve::transform(float s) const {
    vec3 p, f, u, r;
    frame(s, p, f, u, r);
    return frameMatrix(p, r, u, f);
}

float PathCurve::controlPointDistance(int index) const {
    if (m_controlS.empty()) return 0.0f;
    int n = (int)m_controlS.size();
    return m_controlS[((index % n) + n) % n];
}
