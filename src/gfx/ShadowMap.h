// =============================================================================
//  ShadowMap.h  -  Depth texture rendered from the sun's point of view
// -----------------------------------------------------------------------------
//  Pass 1: render the scene depth from the light into this texture.
//  Pass 2: for each pixel, transform its world position into light space and
//          compare its depth with the stored depth:
//              currentDepth - bias > closestDepth   =>  pixel is in shadow
// =============================================================================
#pragma once
#include "gfx/GL.h"
#include "math/MathLib.h"

class ShadowMap {
public:
    ~ShadowMap();
    bool create(int size);
    void destroy();
    void bindForWriting() const;    // binds the FBO + sets viewport
    void bindTexture(int unit) const;
    int size() const { return m_size; }

    // Orthographic light "camera" that covers the whole park.
    static mat4 computeLightSpace(const vec3& sunDirection, const vec3& center, float halfSize);
    // Small box in front of the viewer. It moves in whole texels, so the edges of the shadows do not crawl.
    static mat4 computeNearLightSpace(const vec3& sunDirection, const vec3& viewer, const vec3& forward, float halfSize, int mapSize);

private:
    GLuint m_fbo = 0, m_depthTexture = 0;
    int m_size = 0;
};
