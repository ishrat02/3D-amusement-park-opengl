// =============================================================================
//  TextRenderer.h  -  2D overlay: pixel-font text and translucent panels
// -----------------------------------------------------------------------------
//  The 5x7 font is rasterised into a small texture atlas at start-up. Every
//  frame, quads (2 triangles per character / rectangle) are collected into a
//  dynamic vertex buffer and drawn with an ORTHOGRAPHIC projection that maps
//  pixel coordinates (0..width, 0..height) to clip space.
// =============================================================================
#pragma once
#include <string>
#include <vector>
#include "gfx/GL.h"
#include "gfx/Shader.h"
#include "math/MathLib.h"

class TextRenderer {
public:
    ~TextRenderer();
    bool init();
    void begin(int screenWidth, int screenHeight);
    void end();   // uploads and draws everything queued since begin()

    // scale = size multiplier of the 5x7 font (2 => 10x14 pixel glyphs)
    void text(float x, float y, const std::string& str, const vec4& color, float scale);
    void textShadowed(float x, float y, const std::string& str, const vec4& color, float scale);
    void rect(float x, float y, float w, float h, const vec4& color);
    float textWidth(const std::string& str, float scale) const;
    float lineHeight(float scale) const { return 10.0f * scale; }

private:
    void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const vec4& c);

    Shader m_shader;
    GLuint m_vao = 0, m_vbo = 0, m_texture = 0;
    std::vector<float> m_vertices;
    int m_width = 1, m_height = 1;
};
