#include "gfx/Renderer.h"
#include "core/Config.h"
#include <cstdio>
#include <string>

namespace {
const int NEAR_SHADOW_UNIT = 4; // texture unit of the small shadow map around the viewer
const int SKY_UNIT = 6;        // texture unit of the park seen from above
const int LAMP_UNIT = 5;       // texture unit of the light map of the street lamps
const int GROUND_UNIT = 3;      // texture unit of the ground map
// Uniform names of the light arrays, generated once: "uPointLights[3].position" ...
struct LightUniformNames {
    std::string pPos[MAX_POINT_LIGHTS], pCol[MAX_POINT_LIGHTS], pRad[MAX_POINT_LIGHTS];
    std::string sPos[MAX_SPOT_LIGHTS], sDir[MAX_SPOT_LIGHTS], sCol[MAX_SPOT_LIGHTS], sRad[MAX_SPOT_LIGHTS],
                sIn[MAX_SPOT_LIGHTS], sOut[MAX_SPOT_LIGHTS];
    LightUniformNames() {
        char buf[64];
        for (int i = 0; i < MAX_POINT_LIGHTS; ++i) {
            std::snprintf(buf, sizeof(buf), "uPointLights[%d].position", i);     pPos[i] = buf;
            std::snprintf(buf, sizeof(buf), "uPointLights[%d].color", i);        pCol[i] = buf;
            std::snprintf(buf, sizeof(buf), "uPointLights[%d].radius", i);       pRad[i] = buf;
        }
        for (int i = 0; i < MAX_SPOT_LIGHTS; ++i) {
            std::snprintf(buf, sizeof(buf), "uSpotLights[%d].position", i);  sPos[i] = buf;
            std::snprintf(buf, sizeof(buf), "uSpotLights[%d].direction", i); sDir[i] = buf;
            std::snprintf(buf, sizeof(buf), "uSpotLights[%d].color", i);     sCol[i] = buf;
            std::snprintf(buf, sizeof(buf), "uSpotLights[%d].radius", i);    sRad[i] = buf;
            std::snprintf(buf, sizeof(buf), "uSpotLights[%d].innerCos", i);  sIn[i] = buf;
            std::snprintf(buf, sizeof(buf), "uSpotLights[%d].outerCos", i);  sOut[i] = buf;
        }
    }
};
const LightUniformNames& names() {
    static LightUniformNames n;
    return n;
}
} // namespace

bool Renderer::init() {
    glGenVertexArrays(1, &m_emptyVAO);
    if (!reloadShaders()) return false;
    if (!recreateShadowMap()) return false;
    return true;
}

bool Renderer::reloadShaders() {
    bool ok = true;
    ok &= m_phong.load("shaders/phong.vert", "shaders/phong.frag");
    ok &= m_gouraud.load("shaders/gouraud.vert", "shaders/gouraud.frag");
    ok &= m_phongCutout.load("shaders/phong.vert", "shaders/phong.frag", "CUTOUT");
    ok &= m_gouraudCutout.load("shaders/gouraud.vert", "shaders/gouraud.frag", "CUTOUT");
    ok &= m_shadow.load("shaders/shadow.vert", "shaders/shadow.frag");
    ok &= m_sky.load("shaders/sky.vert", "shaders/sky.frag");
    ok &= m_rayTrace.load("shaders/raytrace.vert", "shaders/raytrace.frag");
    if (!ok) std::printf("[renderer] one or more shaders failed to load (see messages above)\n");
    return ok;
}

bool Renderer::recreateShadowMap() {
    int size = (int)cfg.shadowMapSize;
    if (size < 256) size = 256;
    if (size > 8192) size = 8192;
    return m_shadowMap.create(size) && m_nearShadowMap.create(size / 2);
}

// ------------------------------------------------------------- shadow pass --
void Renderer::beginShadowPass(const mat4& lightSpace, bool nearViewer) {
    (nearViewer ? m_nearShadowMap : m_shadowMap).bindForWriting();
    m_frustum.fromMatrix(lightSpace);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 4.0f);          // pushes depth slightly back -> less shadow acne
    m_active = &m_shadow;
    m_shadow.use();
    m_shadow.setMat4("uLightSpace", lightSpace);
    m_shadow.setFloat("uTime", time);
    m_shadow.setVec4("uSeason", season);
    m_shadow.setFloat("uWind", cfg.wind);
    m_inShadowPass = true;
}

void Renderer::beginSkyMap() {
    const float AREA = 90.0f, TOP = 110.0f;
    if (m_skyMap.size() == 0) m_skyMap.create(2048);
    m_skyMatrix = ortho(-AREA, AREA, -AREA, AREA, 1.0f, TOP + 3.0f) * lookAt(vec3(2.0f, TOP, 12.0f), vec3(2.0f, 0.0f, 12.0f), vec3(0, 0, -1));
    beginShadowPass(m_skyMatrix);
    m_skyMap.bindForWriting();
    glClear(GL_DEPTH_BUFFER_BIT);
}

void Renderer::endShadowPass(int w, int h) {
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    m_inShadowPass = false;
}

// --------------------------------------------------------------------- sky --
void Renderer::drawSky(const mat4& view, const mat4& proj, const vec3& camPos, const FrameLighting& L) {
    glDepthFunc(GL_LEQUAL);               // only pixels that no object has covered
    glDepthMask(GL_FALSE);
    m_sky.use();
    m_sky.setMat4("uInvViewProj", inverse(proj * view));
    m_sky.setVec3("uCameraPos", camPos);
    m_sky.setVec3("uSunDirection", L.sunDirection);
    m_sky.setVec3("uDiscColor", L.discColor);
    m_sky.setFloat("uMoon", L.moon);
    uploadSky(m_sky, L);
    m_sky.setFloat("uExposure", cfg.exposure);
    glBindVertexArray(m_emptyVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);     // one full-screen triangle
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    if (m_active) m_active->use();
}

// -------------------------------------------------------------- scene pass --
void Renderer::beginScenePass(const mat4& view, const mat4& proj, const vec3& camPos, const FrameLighting& L) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);   // many thin/open surfaces are visible from both sides

    m_shadowMap.bindTexture(0);
    m_nearShadowMap.bindTexture(NEAR_SHADOW_UNIT);
    if (m_skyMap.size() > 0) m_skyMap.bindTexture(SKY_UNIT);
    if (m_lampMap) { glActiveTexture(GL_TEXTURE0 + LAMP_UNIT); glBindTexture(GL_TEXTURE_2D, m_lampMap); }
    glActiveTexture(GL_TEXTURE0);
    const bool phong = shadingMode == ShadingMode::Phong;
    startSceneShader(phong ? m_phongCutout : m_gouraudCutout, view, proj, camPos, L);
    m_active = phong ? &m_phong : &m_gouraud;
    startSceneShader(*m_active, view, proj, camPos, L);
    m_frustum.fromMatrix(proj * view);
    m_cameraPos = camPos;
}

void Renderer::startSceneShader(Shader& s, const mat4& view, const mat4& proj, const vec3& camPos, const FrameLighting& L) {
    s.use();
    s.setMat4("uView", view);              // V
    s.setMat4("uProjection", proj);        // P
    uploadLighting(s, L, camPos);
    s.setInt("uShadowMap", 0);
    s.setInt("uNearShadowMap", NEAR_SHADOW_UNIT);
    s.setInt("uGround", GROUND_UNIT);
    s.setInt("uLampMap", LAMP_UNIT);
    s.setInt("uSkyMap", SKY_UNIT);
    s.setMat4("uSkyMatrix", m_skyMatrix);
    s.setVec4("uSeason", season);
    s.setFloat("uSnow", 0.0f);
    s.setVec4("uLampRect", m_lampRect);
    s.setVec4("uLampFade", vec4(L.lampCutoff, LIGHT_FADE_BAND, m_lampMap ? L.night : 0.0f, 0.0f));
    s.setVec3("uTint", vec3(1.0f));
}

void Renderer::setTint(const vec3& tint) {
    if (!m_inShadowPass) m_active->setVec3("uTint", tint);
}

void Renderer::setSnow(bool on) {
    if (!m_inShadowPass) m_active->setFloat("uSnow", on ? 1.0f : 0.0f);
}

void Renderer::beginCutout() {
    if (m_inShadowPass) return;
    m_active = shadingMode == ShadingMode::Phong ? &m_phongCutout : &m_gouraudCutout;
    m_active->use();
}

void Renderer::endCutout() {
    if (m_inShadowPass) return;
    m_active = shadingMode == ShadingMode::Phong ? &m_phong : &m_gouraud;
    m_active->use();
}

void Renderer::endScenePass() {
    glBindVertexArray(0);
}

// Uniforms of sky_common.glsl
void Renderer::uploadSky(Shader& s, const FrameLighting& L) {
    s.setVec3("uSkyZenith", L.skyZenith);
    s.setVec3("uSkyHorizon", L.skyHorizon);
    s.setVec3("uHaloColor", L.haloColor);
    s.setVec3("uDuskDirection", L.duskDirection);
    s.setFloat("uDusk", L.dusk);
    s.setFloat("uNight", L.night);
    s.setFloat("uClouds", L.clouds);
    s.setFloat("uTime", time);
}

void Renderer::uploadLighting(Shader& s, const FrameLighting& L, const vec3& camPos) {
    const LightUniformNames& n = names();
    s.setVec3("uViewPos", camPos);
    s.setVec3("uSunDirection", L.sunDirection);
    s.setVec3("uSunColor", L.sunColor);
    s.setVec3("uAmbientLight", L.ambient);

    int np = (int)L.pointLights.size();
    if (np > MAX_POINT_LIGHTS) np = MAX_POINT_LIGHTS;
    s.setInt("uNumPointLights", np);
    for (int i = 0; i < np; ++i) {
        const PointLight& p = L.pointLights[i];
        s.setVec3(n.pPos[i].c_str(), p.position);
        s.setVec3(n.pCol[i].c_str(), p.color * p.intensity);
        s.setFloat(n.pRad[i].c_str(), p.radius);
    }
    int ns = (int)L.spotLights.size();
    if (ns > MAX_SPOT_LIGHTS) ns = MAX_SPOT_LIGHTS;
    s.setInt("uNumSpotLights", ns);
    for (int i = 0; i < ns; ++i) {
        const SpotLight& sp = L.spotLights[i];
        s.setVec3(n.sPos[i].c_str(), sp.position);
        s.setVec3(n.sDir[i].c_str(), normalize(sp.direction));
        s.setVec3(n.sCol[i].c_str(), sp.color * sp.intensity);
        s.setFloat(n.sRad[i].c_str(), sp.radius);
        s.setFloat(n.sIn[i].c_str(), std::cos(radians(sp.innerAngleDeg)));
        s.setFloat(n.sOut[i].c_str(), std::cos(radians(sp.outerAngleDeg)));
    }

    s.setFloat("uSpecularScale", cfg.specularScale);
    s.setFloat("uShininessScale", cfg.shininessScale);
    s.setFloat("uSurfaceDetail", cfg.surfaceDetail);
    s.setFloat("uSurfaceBump", cfg.surfaceBump);
    s.setFloat("uWind", cfg.wind);
    uploadSky(s, L);                           // reflections in water and glass
    s.setVec3("uFogColor", L.fogColor);
    s.setFloat("uFogDensity", L.fogDensity * (1.0f - 0.45f * smoothstep(8.0f, 70.0f, m_cameraPos.y)));      // haze lies near the ground
    s.setFloat("uEmissiveScale", L.emissiveScale);
    s.setFloat("uExposure", cfg.exposure);
    s.setMat4("uLightSpace", L.lightSpace);
    s.setMat4("uNearLightSpace", L.nearLightSpace);
    s.setFloat("uNearShadowTexel", 1.0f / (float)m_nearShadowMap.size());
    s.setFloat("uShadowBias", cfg.shadowBias);
    s.setFloat("uShadowNormalOffset", cfg.shadowNormalOffset);
    s.setFloat("uShadowTexel", 1.0f / (float)m_shadowMap.size());
}

void Renderer::draw(const Mesh& mesh, const mat4& model, const vec3& highlight) {
    if (!mesh.valid() || !m_active) return;
    m_active->setMat4("uModel", model);                         // M
    if (!m_inShadowPass) {
        m_active->setMat3("uNormalMatrix", normalMatrix(model));  // (M^-1)^T
        m_active->setVec3("uHighlight", highlight);
    }
    mesh.draw();
    ++drawCalls;
    trianglesDrawn += mesh.indexCount() / 3;
}

void Renderer::drawPart(const Mesh& mesh, const mat4& model, unsigned int first, unsigned int count) {
    if (!mesh.valid() || !m_active || count == 0) return;
    m_active->setMat4("uModel", model);
    if (!m_inShadowPass) {
        m_active->setMat3("uNormalMatrix", normalMatrix(model));
        m_active->setVec3("uHighlight", vec3(0.0f));
    }
    mesh.draw(first, count);
    ++drawCalls;
    trianglesDrawn += count / 3;
}

void Renderer::createLampMap(const std::vector<PointLight>& lamps) {
    const float CELL = 0.4f;
    if (lamps.empty()) return;
    vec3 lo(1e9f), hi(-1e9f);
    for (size_t i = 0; i < lamps.size(); ++i) {
        lo = minv(lo, lamps[i].position - vec3(lamps[i].radius));
        hi = maxv(hi, lamps[i].position + vec3(lamps[i].radius));
    }
    const int W = (int)std::ceil((hi.x - lo.x) / CELL), H = (int)std::ceil((hi.z - lo.z) / CELL);
    std::vector<vec3> light(W * H, vec3(0.0f));
    for (size_t n = 0; n < lamps.size(); ++n) {
        const PointLight& l = lamps[n];
        const int reach = (int)std::ceil(l.radius / CELL), cx = (int)((l.position.x - lo.x) / CELL), cz = (int)((l.position.z - lo.z) / CELL);
        for (int z = maxi(0, cz - reach); z <= mini(H - 1, cz + reach); ++z)
            for (int x = maxi(0, cx - reach); x <= mini(W - 1, cx + reach); ++x) {
                const vec3 to = l.position - vec3(lo.x + (x + 0.5f) * CELL, 0.05f, lo.z + (z + 0.5f) * CELL);
                const float d = length(to), k = d / l.radius;
                if (k >= 1.0f) continue;
                const float window = 1.0f - k * k * k * k;                      // same formula as distanceAttenuation()
                light[z * W + x] += l.color * (l.intensity * (to.y / d) * window * window / (1.0f + 4.5f * k + 75.0f * k * k));
            }
    }
    m_lampRect = vec4(lo.x, lo.z, 1.0f / (W * CELL), 1.0f / (H * CELL));
    if (!m_lampMap) glGenTextures(1, &m_lampMap);
    glBindTexture(GL_TEXTURE_2D, m_lampMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, W, H, 0, GL_RGB, GL_FLOAT, &light[0].x);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void Renderer::setGroundMap(GLuint texture, const vec4& rect) {
    glActiveTexture(GL_TEXTURE0 + GROUND_UNIT);
    glBindTexture(GL_TEXTURE_2D, texture);
    glActiveTexture(GL_TEXTURE0);
    m_active->setVec4("uGroundRect", rect);
}

void Renderer::drawSkinned(const Mesh& mesh, const mat4& model, const vec4* bones, int boneCount, unsigned int firstIndex, unsigned int indexCount) {
    if (!mesh.valid() || !m_active) return;
    m_active->setMat4("uModel", model);
    if (!m_inShadowPass) {
        m_active->setMat3("uNormalMatrix", normalMatrix(model));
        m_active->setVec3("uHighlight", vec3(0.0f));
    }
    m_active->setInt("uSkinned", 1);
    glUniform4fv(m_active->location("uBones"), 2 * boneCount, &bones[0].x);
    mesh.draw(firstIndex, indexCount);
    m_active->setInt("uSkinned", 0);
    ++drawCalls;
    trianglesDrawn += (indexCount ? indexCount : mesh.indexCount()) / 3;
}

void Renderer::beginGlow() {
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
}

void Renderer::endGlow() {
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Renderer::drawSparks(const Mesh& mesh, const vec3& center, float age, const vec3& color) {
    if (m_inShadowPass || !m_active) return;
    m_active->setVec4("uBurst", vec4(center, age));
    setTint(color);
    draw(mesh, mat4());
    setTint(vec3(1.0f));
}

void Renderer::beginTransparent() {
    glEnable(GL_BLEND);
    // Colour: normal blending. Alpha of the image holds the glow mask (bloom), which
    // the water in front of a lamp only weakens.
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
}

void Renderer::endTransparent() {
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

bool Renderer::isVisible(const vec3& mn, const vec3& mx) const {
    return m_frustum.intersectsAABB(mn, mx);
}
