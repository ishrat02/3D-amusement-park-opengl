#include "people/PlayerHands.h"
#include "gfx/Renderer.h"
#include "park/Popcorn.h"
#include "scene/Camera.h"

constexpr float PlayerHands::BITE;

void PlayerHands::init() {
    typedef PersonStyle P;
    const PersonStyle style = {rgb(204, 158, 128), rgb(60, 42, 32), rgb(74, 96, 124), rgb(58, 76, 108), rgb(40, 38, 40), P::Short, P::Trousers, 0.505f,
                               false, 0.30f, false, false, false, false, false, P::Knit, P::Denim};
    PersonShape all;
    buildPersonShape(all, style, 0, false);
    // keep the triangles that belong to the arms
    auto onArm = [&](unsigned int v) {
        const BoneWeights& w = all.weights[v];
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) if (w.bone[k] >= skeleton::UPPER_ARM_L && w.bone[k] <= skeleton::THUMB_R) sum += w.weight[k];
        return sum > 0.6f;
    };
    MeshBuilder arms;
    std::vector<BoneWeights> weights;
    std::vector<int> number(all.mesh.vertices.size(), -1);
    for (size_t i = 0; i < all.mesh.indices.size(); i += 3) {
        const unsigned int* t = &all.mesh.indices[i];
        if (!onArm(t[0]) || !onArm(t[1]) || !onArm(t[2])) continue;
        for (int k = 0; k < 3; ++k) {
            if (number[t[k]] < 0) {
                number[t[k]] = (int)arms.vertices.size();
                arms.vertices.push_back(all.mesh.vertices[t[k]]);
                weights.push_back(all.weights[t[k]]);
            }
            arms.indices.push_back((unsigned int)number[t[k]]);
        }
    }
    m_arms.upload(arms);
    m_arms.uploadBones(weights);
}

bool PlayerHands::update(float dt, float& fill, bool visible) {
    bool finished = false;
    const bool has = fill >= 0.0f;                           // an empty box is still in the hand
    m_shown = clampf(m_shown + (has && visible ? 2.4f : -2.8f) * dt, 0.0f, 1.0f);
    if (!visible || (fill <= 0.0f && m_snack.bite < 0.0f)) m_wanted = false;
    if (m_wanted && m_snack.bite < 0.0f && m_shown >= 1.0f) { m_snack.bite = 0.0f; m_wanted = false; }
    if (m_snack.bite >= 0.0f) {
        const float before = m_snack.bite;
        m_snack.bite += 1.7f * dt;
        if (before < BITE_AT_BOX && m_snack.bite >= BITE_AT_BOX && fill > 0.0f) {
            fill -= BITE;
            if (fill < 0.5f * BITE) { fill = 0.0f; finished = true; }
        }
        if (m_snack.bite > BITE_TIME) m_snack.bite = -1.0f;
    }
    if (fill >= 0.0f) m_fill = fill;
    m_snack.hold = 1.0f;
    Pose p;
    snackArms(p, m_snack, Snacking::Player);
    m_bones.set(p);
    return finished;
}

vec3 PlayerHands::boxPosition(const Camera& camera) const {
    return transformPoint(inverse(camera.viewMatrix()) * translate(0.0f, -PersonModel::HIP_TO_EYE, 0.09f), m_bones.box.translation());
}

void PlayerHands::draw(Renderer& r, const Camera& camera, const PopcornModel& popcorn, float walked, float amount) const {
    if (m_shown <= 0.0f || m_fill < 0.0f || r.isShadowPass()) return;
    const float low = 1.0f - smoothstep01(m_shown);
    const vec3 sway(0.006f * amount * std::sin(PI * walked), 0.008f * amount * std::cos(TWO_PI * walked) - 0.42f * low, 0.0f);
    const mat4 M = inverse(camera.viewMatrix()) * translate(sway + vec3(0.0f, -PersonModel::HIP_TO_EYE, 0.09f));
    r.drawSkinned(m_arms, M, m_bones.bone, skeleton::BONE_COUNT);
    popcorn.drawBox(r, M * m_bones.box * translate(0.0f, -Popcorn::GRIP_HEIGHT, 0.0f), m_fill, 0.5f);
    if (m_snack.bite > BITE_AT_BOX && m_snack.bite < BITE_AT_MOUTH + 0.05f) popcorn.drawPiece(r, transformPoint(M, m_bones.tips));
}
