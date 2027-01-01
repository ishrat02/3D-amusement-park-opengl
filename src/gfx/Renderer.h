// =============================================================================
//  Renderer.h  -  Owns the shader programs and runs the render passes
// -----------------------------------------------------------------------------
//  Frame structure:
//     1. Shadow pass : scene rendered with shadow.vert/frag into the ShadowMap
//     2. Sky         : full-screen procedural sky (sky.vert/frag)
//     3. Scene pass  : scene rendered with EITHER
//                         Gouraud program (gouraud.vert/frag)  - per-vertex lighting
//                      or Phong program   (phong.vert/frag)    - per-fragment lighting
//  The same draw() call is used by every object in both passes; it uploads the
//  object's MODEL matrix (and normal matrix) and issues the draw call.
// =============================================================================
#pragma once
#include "gfx/Shader.h"
#include "gfx/Mesh.h"
#include "gfx/ShadowMap.h"
#include "gfx/Lighting.h"

enum class ShadingMode { Gouraud, Phong };

class Renderer {
public:
    bool init();
    bool reloadShaders();
    bool recreateShadowMap();

    ShadingMode shadingMode = ShadingMode::Phong;
    float time = 0.0f;          // seconds; drives clouds, wind and water
    vec4  season = vec4(0.0f, 1.0f, 0.0f, 0.0f);     // share of spring, summer, autumn, winter
    const char* shadingModeName() const { return shadingMode == ShadingMode::Phong ? "PHONG" : "GOURAUD"; }

    // ---- pass control ----
    void beginShadowPass(const mat4& lightSpace, bool nearViewer = false);   // nearViewer: the small, sharp map
    int nearShadowSize() const { return m_nearShadowMap.size(); }
    void endShadowPass(int screenWidth, int screenHeight);
    // Depth map of the park seen from above: where snow can fall. Drawn once like a shadow map, finish with endShadowPass().
    void beginSkyMap();
    void drawSky(const mat4& view, const mat4& projection, const vec3& cameraPos,
                 const FrameLighting& lighting);
    void beginScenePass(const mat4& view, const mat4& projection, const vec3& cameraPos,
                        const FrameLighting& lighting);
    void endScenePass();

    // ---- drawing ----
    // highlight is added as an emissive colour (used to mark the selected cabin)
    void draw(const Mesh& mesh, const mat4& model, const vec3& highlight = vec3(0.0f));
    void drawPart(const Mesh& mesh, const mat4& model, unsigned int firstIndex, unsigned int indexCount);
    // Map of the lawn for the blades of grass (Grass.h); rect = smallest x, z and 1 / size
    // Light that the street lamps throw on the ground, seen from above. It replaces the lamps that are too far
    // away for the list of point lights.
    void createLampMap(const std::vector<PointLight>& lamps);
    void setGroundMap(GLuint texture, const vec4& rect);
    // The following objects collect snow and leaves (only things that do not move)
    void setSnow(bool on);
    // Colour factor of the following objects (plants of the same model differ a little)
    void setTint(const vec3& tint);
    // Mesh bent by a skeleton: bones = pairs of quaternions (rotation, dual part)
    void drawSkinned(const Mesh& mesh, const mat4& model, const vec4* bones, int boneCount, unsigned int firstIndex = 0, unsigned int indexCount = 0);
    // Between these calls pixels between the strands of hair are left out (shader variant CUTOUT).
    // It is a program of its own, because "discard" slows down everything drawn with a shader.
    void beginCutout();
    void endCutout();
    // Transparent surfaces: drawn after everything else, blended, no depth writing
    void beginTransparent();
    void endTransparent();
    // Sparks that shine by themselves: their light is added to the image
    void beginGlow();
    void endGlow();
    // Burst of sparks (surface type Spark), 'age' seconds after the explosion
    void drawSparks(const Mesh& mesh, const vec3& center, float age, const vec3& color);
    bool isShadowPass() const { return m_inShadowPass; }
    const vec3& cameraPosition() const { return m_cameraPos; }
    // Frustum culling test for the current scene pass (always true in shadow pass)
    bool isVisible(const vec3& boundsMin, const vec3& boundsMax) const;

    // ---- statistics (debug panel) ----
    int drawCalls = 0;
    int culledObjects = 0;
    unsigned int trianglesDrawn = 0;
    void resetStats() { drawCalls = 0; culledObjects = 0; trianglesDrawn = 0; }

    Shader& rayTraceShader() { return m_rayTrace; }
    GLuint emptyVAO() const { return m_emptyVAO; }

private:
    void uploadSky(Shader& s, const FrameLighting& L);
    void uploadLighting(Shader& s, const FrameLighting& L, const vec3& cameraPos);

    void startSceneShader(Shader& s, const mat4& view, const mat4& proj, const vec3& cameraPos, const FrameLighting& L);

    Shader m_phong, m_gouraud, m_phongCutout, m_gouraudCutout, m_shadow, m_sky, m_rayTrace;
    Shader* m_active = nullptr;
    ShadowMap m_shadowMap, m_nearShadowMap, m_skyMap;
    mat4 m_skyMatrix;
    GLuint m_emptyVAO = 0, m_lampMap = 0;
    vec4 m_lampRect;
    bool m_inShadowPass = false;
    Frustum m_frustum;
    vec3 m_cameraPos;
};
