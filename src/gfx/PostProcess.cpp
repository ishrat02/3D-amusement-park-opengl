#include "gfx/PostProcess.h"
#include <cstdio>
#include "core/Config.h"

namespace {
void drawFullScreen() { glDrawArrays(GL_TRIANGLES, 0, 3); }

void bindTexture(int unit, GLuint texture) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, texture);
}

void textureParameters(GLint filter) {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
} // namespace

// ----------------------------------------------------------- framebuffers ----
bool PostProcess::Target::create(int w, int h, GLint internalFormat, GLenum format, GLenum type) {
    width = w;
    height = h;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, w, h, 0, format, type, nullptr);
    textureParameters(GL_LINEAR);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void PostProcess::Target::destroy() {
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (texture) glDeleteTextures(1, &texture);
    fbo = texture = 0;
}

void PostProcess::Target::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);
}

bool PostProcess::loadShaders() {
    m_failed = false;                    // F5 also gives a refused framebuffer a new chance
    m_shadersOk = m_occlusion.load("shaders/fullscreen.vert", "shaders/ssao.frag");
    m_shadersOk &= m_occlusionBlur.load("shaders/fullscreen.vert", "shaders/ssao_blur.frag");
    m_shadersOk &= m_down.load("shaders/fullscreen.vert", "shaders/bloom_down.frag");
    m_shadersOk &= m_up.load("shaders/fullscreen.vert", "shaders/bloom_up.frag");
    m_shadersOk &= m_composite.load("shaders/fullscreen.vert", "shaders/post_composite.frag");
    if (!m_shadersOk) std::printf("[post] shaders failed to load - glow and ambient occlusion are switched off\n");
    return m_shadersOk;
}

void PostProcess::destroy() {
    if (m_sceneFbo) glDeleteFramebuffers(1, &m_sceneFbo);
    if (m_sceneColor) glDeleteRenderbuffers(1, &m_sceneColor);
    if (m_sceneDepth) glDeleteRenderbuffers(1, &m_sceneDepth);
    if (m_depthTexture) glDeleteTextures(1, &m_depthTexture);
    m_sceneFbo = m_sceneColor = m_sceneDepth = m_depthTexture = 0;
    m_resolved.destroy();
    for (int i = 0; i < 2; ++i) m_ao[i].destroy();
    for (int i = 0; i < LEVELS; ++i) m_level[i].destroy();
    m_width = m_height = 0;
}

bool PostProcess::create(int w, int h, int samples) {
    destroy();
    glActiveTexture(GL_TEXTURE0);

    // scene: colour + depth renderbuffers; fewer samples if the GPU refuses the count
    bool ok = false;
    for (int s = samples > 1 ? samples : 0; !ok; s /= 2) {
        if (m_sceneFbo) glDeleteFramebuffers(1, &m_sceneFbo);
        if (m_sceneColor) glDeleteRenderbuffers(1, &m_sceneColor);
        if (m_sceneDepth) glDeleteRenderbuffers(1, &m_sceneDepth);
        glGenRenderbuffers(1, &m_sceneColor);
        glBindRenderbuffer(GL_RENDERBUFFER, m_sceneColor);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_RGBA8, w, h);
        glGenRenderbuffers(1, &m_sceneDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, m_sceneDepth);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_DEPTH_COMPONENT24, w, h);
        glGenFramebuffers(1, &m_sceneFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, m_sceneFbo);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_sceneColor);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_sceneDepth);
        ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        if (s == 0) break;
    }

    // resolved colour + depth (the depth format must equal the multisampled one)
    ok = ok && m_resolved.create(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE);
    if (ok) {
        glGenTextures(1, &m_depthTexture);
        glBindTexture(GL_TEXTURE_2D, m_depthTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        textureParameters(GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTexture, 0);
        ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    int lw = maxi(w / 2, 1), lh = maxi(h / 2, 1);
    for (int i = 0; i < 2; ++i) ok = ok && m_ao[i].create(lw, lh, GL_RG16F, GL_RG, GL_FLOAT);
    for (int i = 0; i < LEVELS; ++i) {
        ok = ok && m_level[i].create(lw, lh, GL_RGBA16F, GL_RGBA, GL_FLOAT);
        lw = maxi(lw / 2, 1);
        lh = maxi(lh / 2, 1);
    }
    if (!ok) {
        std::printf("[post] framebuffer incomplete - glow and ambient occlusion are switched off\n");
        destroy();
        return false;
    }
    m_width = w;
    m_height = h;
    m_samples = samples;
    return true;
}

// ------------------------------------------------------------------ frame ----
void PostProcess::begin(int w, int h, GLuint output) {
    m_output = output;
    int samples = (int)cfg.msaaSamples;
    m_active = (cfg.bloom > 0.0f || cfg.ambientOcclusion > 0.0f) && m_shadersOk && !m_failed;
    if (m_active && (w != m_width || h != m_height || samples != m_samples) && !create(w, h, samples)) {
        m_failed = true;                 // do not try again every frame
        m_active = false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, m_active ? m_sceneFbo : m_output);
    glViewport(0, 0, w, h);
}

void PostProcess::end(GLuint emptyVAO, const mat4& projection, float nearPlane, float farPlane, float night) {
    if (!m_active) return;
    bool glow = cfg.bloom > 0.0f, occlusion = cfg.ambientOcclusion > 0.0f;

    // ---- resolve the multisampled scene ----
    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_sceneFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_resolved.fbo);
    glBlitFramebuffer(0, 0, m_width, m_height, 0, 0, m_width, m_height,
                      GL_COLOR_BUFFER_BIT | (occlusion ? GL_DEPTH_BUFFER_BIT : 0), GL_NEAREST);

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glBindVertexArray(emptyVAO);
    if (occlusion) occlusionPasses(projection, nearPlane, farPlane);
    if (glow) glowPasses();

    // ---- scene * ambient visibility + glow ----
    glBindFramebuffer(GL_FRAMEBUFFER, m_output);
    glViewport(0, 0, m_width, m_height);
    m_composite.use();
    m_composite.setInt("uScene", 0);
    m_composite.setInt("uGlow", 1);
    m_composite.setInt("uOcclusion", 2);
    m_composite.setFloat("uGlowStrength", glow ? cfg.bloom * lerpf(0.25f, 1.0f, night) : 0.0f);
    m_composite.setFloat("uOcclusionStrength", occlusion ? minf(cfg.ambientOcclusion, 1.5f) : 0.0f);
    bindTexture(2, m_ao[0].texture);
    bindTexture(1, m_level[0].texture);
    bindTexture(0, m_resolved.texture);
    drawFullScreen();

    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void PostProcess::occlusionPasses(const mat4& projection, float nearPlane, float farPlane) {
    m_ao[0].bind();
    m_occlusion.use();
    m_occlusion.setInt("uDepth", 0);
    m_occlusion.setVec2("uTexel", 1.0f / m_width, 1.0f / m_height);
    m_occlusion.setVec2("uProjScale", projection.m[0], projection.m[5]);
    m_occlusion.setVec2("uDepthRange", nearPlane, farPlane);
    bindTexture(0, m_depthTexture);
    drawFullScreen();

    m_occlusionBlur.use();
    m_occlusionBlur.setInt("uSource", 0);
    for (int pass = 0; pass < 2; ++pass) {          // along x, then along y
        const Target& source = m_ao[pass];
        m_ao[1 - pass].bind();
        m_occlusionBlur.setVec2("uStep", pass == 0 ? 1.0f / source.width : 0.0f, pass == 0 ? 0.0f : 1.0f / source.height);
        bindTexture(0, source.texture);
        drawFullScreen();
    }
}

void PostProcess::glowPasses() {
    // ---- downsample: scene -> 1/2 -> 1/4 ... ----
    m_down.use();
    m_down.setInt("uSource", 0);
    for (int i = 0; i < LEVELS; ++i) {
        const Target& source = i == 0 ? m_resolved : m_level[i - 1];
        m_level[i].bind();
        m_down.setInt("uExtract", i == 0 ? 1 : 0);
        m_down.setVec2("uTexel", 1.0f / source.width, 1.0f / source.height);
        bindTexture(0, source.texture);
        drawFullScreen();
    }
    // ---- upsample: add every level to the next larger one ----
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    m_up.use();
    m_up.setInt("uSource", 0);
    for (int i = LEVELS - 1; i > 0; --i) {
        m_level[i - 1].bind();
        m_up.setVec2("uTexel", 1.0f / m_level[i].width, 1.0f / m_level[i].height);
        bindTexture(0, m_level[i].texture);
        drawFullScreen();
    }
    glDisable(GL_BLEND);
}
