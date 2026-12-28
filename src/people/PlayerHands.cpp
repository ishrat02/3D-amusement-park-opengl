#include "people/PlayerHands.h"
#include "gfx/Renderer.h"
#include "park/Popcorn.h"
#include "park/Soda.h"
#include "park/Teddy.h"
#include "scene/Camera.h"

constexpr float PlayerHands::BITE;
constexpr float PlayerHands::SIP;

namespace {
const float DROP = 0.42f;                                    // how far things sink when they are put away
const float BEAR_SIZE = 0.54f;
const vec3  BEAR_WAIST(0.205f, 0.425f, -0.560f);             // place of the bear in front of the player

// The right hand holds the bear at the waist, below its arm
void holdBear(Pose& p, float amount) {
    static Pose hold;
    static bool ready = false;
    if (!ready) {
        hold.shoulder[1] = 0.4f; hold.elbow[1] = 1.4f; hold.armTurn[1] = 0.2f;
        hold.fingers[1] = 0.55f; hold.thumb[1] = 0.55f;
        reachFor(hold, 1, skeleton::boxPoint(1, 0.058f), BEAR_WAIST, normalize(vec3(-1.0f, 0.0f, 0.15f)), 0.4f);
        ready = true;
    }
    p.shoulder[1] = lerpf(p.shoulder[1], hold.shoulder[1], amount);
    p.armSpread[1] = lerpf(p.armSpread[1], hold.armSpread[1], amount);
    p.elbow[1] = lerpf(p.elbow[1], hold.elbow[1], amount);
    p.armTurn[1] = lerpf(p.armTurn[1], hold.armTurn[1], amount);
    p.palm[1] = lerpf(p.palm[1], hold.palm[1], amount);
    p.fingers[1] = lerpf(p.fingers[1], hold.fingers[1], amount);
    p.thumb[1] = lerpf(p.thumb[1], hold.thumb[1], amount);
}
}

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

bool PlayerHands::update(float dt, float& fill, bool soda, bool visible, int teddy, bool showTeddy) {
    bool finished = false;
    if (fill >= 0.0f && m_snack.drink != soda) { m_snack.drink = soda; m_snack.bite = -1.0f; m_shown = 0.0f; m_wanted = false; }      // the other thing comes up
    const bool has = fill >= 0.0f;                           // an empty box is still in the hand
    m_shown = clampf(m_shown + (has && visible ? 2.4f : -2.8f) * dt, 0.0f, 1.0f);
    if (!visible || (fill <= 0.0f && m_snack.bite < 0.0f)) m_wanted = false;
    // the bear is tucked under the arm while the right hand takes popcorn; drinking needs the left hand only
    if (teddy >= 0 && teddy != m_bearColor) {
        MeshBuilder b;
        Teddy::build(b, mat4(), teddy, 0.008f);
        m_bearMesh.upload(b);
        m_bearColor = teddy;
    }
    const bool holdsBear = teddy >= 0 && showTeddy && (m_snack.drink || (m_snack.bite < 0.0f && !m_wanted));
    m_bear = clampf(m_bear + (holdsBear ? 2.4f : -4.0f) * dt, 0.0f, 1.0f);
    if (m_wanted && m_snack.bite < 0.0f && m_shown >= 1.0f && (m_bear <= 0.0f || m_snack.drink)) { m_snack.bite = 0.0f; m_wanted = false; }
    if (m_snack.bite >= 0.0f) {
        const float before = m_snack.bite;
        m_snack.bite += (m_snack.drink ? 1.3f : 1.7f) * dt;
        const float moment = m_snack.drink ? BITE_AT_MOUTH : BITE_AT_BOX, portion = m_snack.drink ? SIP : BITE;
        if (before < moment && m_snack.bite >= moment && fill > 0.0f) {
            fill -= portion;
            if (fill < 0.5f * portion) { fill = 0.0f; finished = true; }
        }
        if (m_snack.bite > BITE_TIME) m_snack.bite = -1.0f;
    }
    if (fill >= 0.0f) m_fill = fill;
    // what comes up alone rises with the whole figure; the second thing rises with its arm only
    const float up = smoothstep01(maxf(m_shown, m_bear));
    m_snack.hold = m_bear > 0.0f ? 1.0f - (up - smoothstep01(m_shown)) : 1.0f;
    Pose p;
    if (m_bear > 0.0f) holdBear(p, 1.0f - (up - smoothstep01(m_bear)));
    snackArms(p, m_snack, Snacking::Player);
    m_bones.set(p);
    return finished;
}

vec3 PlayerHands::boxPosition(const Camera& camera) const {
    return transformPoint(inverse(camera.viewMatrix()) * translate(0.0f, -PersonModel::HIP_TO_EYE, 0.09f), m_bones.box.translation());
}

void PlayerHands::draw(Renderer& r, const Camera& camera, const PopcornModel& popcorn, float walked, float amount) const {
    const bool box = m_shown > 0.0f && m_fill >= 0.0f;
    if ((!box && m_bear <= 0.0f) || r.isShadowPass()) return;
    const float up = smoothstep01(maxf(box ? m_shown : 0.0f, m_bear));
    const vec3 sway(0.006f * amount * std::sin(PI * walked), 0.008f * amount * std::cos(TWO_PI * walked) - DROP * (1.0f - up), 0.0f);
    const mat4 M = inverse(camera.viewMatrix()) * translate(sway + vec3(0.0f, -PersonModel::HIP_TO_EYE, 0.09f));
    r.drawSkinned(m_arms, M, m_bones.bone, skeleton::BONE_COUNT);
    if (m_bear > 0.0f) {
        const float sink = DROP * (up - smoothstep01(m_bear));
        r.draw(m_bearMesh, M * translate(BEAR_WAIST - vec3(0.0f, sink, 0.0f)) * rotateY(-0.35f) * rotateX(-0.22f) * scale(BEAR_SIZE) * translate(0.0f, -0.125f, 0.0f));
    }
    if (!box) return;
    if (m_snack.drink) { popcorn.drawCup(r, M * m_bones.cup * translate(0.0f, -Soda::GRIP_HEIGHT, 0.0f), 0.5f); return; }
    popcorn.drawBox(r, M * m_bones.box * translate(0.0f, -Popcorn::GRIP_HEIGHT, 0.0f), m_fill, 0.5f);
    if (m_snack.bite > BITE_AT_BOX && m_snack.bite < BITE_AT_MOUTH + 0.05f) popcorn.drawPiece(r, transformPoint(M, m_bones.tips));
}
