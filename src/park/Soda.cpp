#include "park/Soda.h"
#include <cmath>
#include "rides/RideShapes.h"

namespace {
// Turns the profile (radius, height) around the Y axis. Points that shall have a sharp edge are given twice.
void lathe(MeshBuilder& b, const mat4& M, const std::vector<vec2>& profile, int sides, const std::vector<Material>& mats) {
    const mat3 N = normalMatrix(M);
    for (size_t i = 0; i + 1 < profile.size(); ++i) {
        const vec2 p = profile[i], q = profile[i + 1];
        const vec2 along(q.x - p.x, q.y - p.y);
        const float l = std::sqrt(along.x * along.x + along.y * along.y);
        const Material& mat = mats[i < mats.size() ? i : mats.size() - 1];
        unsigned int before = 0;
        for (int k = 0; k <= sides; ++k) {
            const float a = TWO_PI * k / sides, c = std::cos(a), s = std::sin(a);
            const vec3 n = normalize(N * vec3(c * along.y / l, -along.x / l, s * along.y / l));
            const unsigned int v = b.addVertex(transformPoint(M, vec3(c * p.x, p.y, s * p.x)), n, mat);
            b.addVertex(transformPoint(M, vec3(c * q.x, q.y, s * q.x)), n, mat);
            if (k > 0) { b.addTriangle(before, before + 1, v + 1); b.addTriangle(before, v + 1, v); }
            before = v;
        }
    }
}
}

namespace Soda {

void cup(MeshBuilder& b, const mat4& M, int detail) {
    const Material blue(rgb(24, 92, 176), 0.42f, 0.82f, 0.14f, 24.0f), white(rgb(248, 248, 244), 0.42f, 0.80f, 0.14f, 24.0f);
    const Material red(rgb(214, 34, 40), 0.42f, 0.80f, 0.14f, 24.0f), lid(rgb(240, 242, 246), 0.40f, 0.72f, 0.45f, 60.0f);
    const int sides = detail == 0 ? 32 : 14;
    auto radius = [](float y) { return lerpf(0.0290f, 0.0405f, y / HEIGHT); };
    const float bands[] = {0.004f, 0.052f, 0.060f, 0.098f, 0.106f, HEIGHT};      // blue, white, red, white, blue
    std::vector<vec2> outline(1, vec2(0.0f, 0.004f));
    std::vector<Material> mats;
    outline.push_back(vec2(radius(0.0f) - 0.002f, 0.004f)); mats.push_back(white);
    outline.push_back(vec2(radius(0.0f), 0.0f));            mats.push_back(white);
    const Material* colors[] = {&blue, &blue, &white, &red, &white, &blue};
    for (int i = 0; i < 6; ++i) { outline.push_back(vec2(radius(bands[i]), bands[i])); mats.push_back(*colors[i]); }
    lathe(b, M, outline, sides, mats);
    // lid: rim, step, flat top with a small raised ring around the straw
    std::vector<vec2> top;
    const float rim[][2] = {{0.0412f, 0.1445f}, {0.0432f, 0.1460f}, {0.0436f, 0.1500f}, {0.0420f, 0.1530f}, {0.0375f, 0.1535f}, {0.0360f, 0.1580f}, {0.0340f, 0.1590f},
                            {0.0320f, 0.1560f}, {0.0110f, 0.1560f}, {0.0095f, 0.1580f}, {0.0060f, 0.1580f}, {0.0f, 0.1575f}};
    for (const auto& p : rim) top.push_back(vec2(p[0], p[1]));
    lathe(b, M, top, sides, std::vector<Material>(1, lid));
    // straw: straight, then bent towards the mouth
    const std::vector<vec3> straw = {vec3(0.0f, 0.150f, 0.0f), vec3(0.0f, 0.196f, 0.0f), vec3(0.0f, STRAW_Y, STRAW_Z)};
    RideShapes::pipe(b, M, straw, 0.0034f, 0.012f, red);
}

} // namespace Soda
