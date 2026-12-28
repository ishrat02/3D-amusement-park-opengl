#include "gfx/ShadowMap.h"
#include <cstdio>

ShadowMap::~ShadowMap() { destroy(); }

bool ShadowMap::create(int size) {
    destroy();
    m_size = size;

    glGenTextures(1, &m_depthTexture);
    glBindTexture(GL_TEXTURE_2D, m_depthTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[4] = {1.0f, 1.0f, 1.0f, 1.0f};   // outside the map = lit
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    // Hardware depth comparison: texture() on a sampler2DShadow returns the
    // (bilinearly filtered) result of  refDepth <= storedDepth.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);

    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTexture, 0);
    glDrawBuffer(GL_NONE);   // depth only - no colour output
    glReadBuffer(GL_NONE);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        std::printf("[shadow] framebuffer incomplete (0x%x)\n", status);
        return false;
    }
    std::printf("[shadow] shadow map %dx%d created\n", size, size);
    return true;
}

void ShadowMap::destroy() {
    if (m_fbo) glDeleteFramebuffers(1, &m_fbo);
    if (m_depthTexture) glDeleteTextures(1, &m_depthTexture);
    m_fbo = m_depthTexture = 0;
}

void ShadowMap::bindForWriting() const {
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glViewport(0, 0, m_size, m_size);
}

void ShadowMap::bindTexture(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, m_depthTexture);
}

mat4 ShadowMap::computeLightSpace(const vec3& sunDir, const vec3& center, float halfSize) {
    const float distanceToLight = 300.0f;
    vec3 eye = center + normalize(sunDir) * distanceToLight;
    vec3 up = std::fabs(sunDir.y) > 0.98f ? vec3(0, 0, 1) : vec3(0, 1, 0);
    mat4 lightView = lookAt(eye, center, up);
    mat4 lightProj = ortho(-halfSize, halfSize, -halfSize, halfSize, 1.0f, distanceToLight * 2.0f);
    return lightProj * lightView;
}

mat4 ShadowMap::computeNearLightSpace(const vec3& sunDir, const vec3& viewer, const vec3& forward, float halfSize, int mapSize) {
    mat4 M = computeLightSpace(sunDir, viewer + forward * (0.6f * halfSize), halfSize);
    // position of the world's origin in texels -> shift it to a whole number
    const float texels = 0.5f * (float)mapSize;
    for (int axis = 0; axis < 2; ++axis) {
        const float at = M.m[12 + axis] * texels;
        M.m[12 + axis] += (std::floor(at + 0.5f) - at) / texels;
    }
    return M;
}
