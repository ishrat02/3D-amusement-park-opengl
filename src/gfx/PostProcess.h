// =============================================================================
//  PostProcess.h  -  Ambient occlusion and glow, computed from the finished image
// -----------------------------------------------------------------------------
//  1. The scene is rendered into an off-screen (multisampled) framebuffer. The
//     alpha channel stores how strongly a pixel shines by itself.
//  2. Resolve: the multisampled colour and depth are copied into textures.
//  3. AMBIENT OCCLUSION: corners and contact areas receive less ambient light.
//     It is estimated from the depth buffer (half resolution) and blurred.
//  4. GLOW (bloom): very bright light scatters in the eye and in a lens, so lamps
//     have a halo. glow = colour * alpha is downsampled to 1/2, 1/4 ... 1/64 size;
//     then every level is blurred and added to the next larger one. Using alpha
//     means that only lamps and signs glow - never a white wall in the sun.
//  5. Composite: scene * ambient visibility + glow -> window
//  With BLOOM = 0 and AMBIENT_OCCLUSION = 0 the scene is drawn to the window directly.
// =============================================================================
#pragma once
#include "gfx/GL.h"
#include "gfx/Shader.h"
#include "math/MathLib.h"

class PostProcess {
public:
    ~PostProcess() { destroy(); }
    bool loadShaders();

    // Binds the framebuffer for the scene. 'output' receives the final image (0 = window).
    void begin(int width, int height, GLuint output = 0);
    // Runs the passes and writes the result into 'output'. By day (night = 0) the
    // eye is adapted to the sunlight and the halos are much weaker.
    void end(GLuint emptyVAO, const mat4& projection, float nearPlane, float farPlane, float night);

private:
    static const int LEVELS = 6;

    // A texture that can be rendered to
    struct Target {
        GLuint fbo = 0, texture = 0;
        int width = 1, height = 1;
        bool create(int w, int h, GLint internalFormat, GLenum format, GLenum type);
        void destroy();
        void bind() const;           // render into it
    };

    bool create(int width, int height, int samples);
    void destroy();
    void occlusionPasses(const mat4& projection, float nearPlane, float farPlane);
    void glowPasses();

    Shader m_occlusion, m_occlusionBlur, m_down, m_up, m_composite;
    bool   m_shadersOk = false, m_active = false, m_failed = false;
    int    m_width = 0, m_height = 0, m_samples = -1;
    GLuint m_output = 0;
    GLuint m_sceneFbo = 0, m_sceneColor = 0, m_sceneDepth = 0;      // multisampled
    Target m_resolved;
    GLuint m_depthTexture = 0;       // depth of m_resolved
    Target m_ao[2];                  // ping-pong for the blur
    Target m_level[LEVELS];
};
