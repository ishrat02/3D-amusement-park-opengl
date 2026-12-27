#include "ui/TextRenderer.h"
#include "gfx/Font5x7.h"

namespace {
const int CELL_W = 6, CELL_H = 8;          // glyph cell inside the atlas (5x7 + padding)
const int ATLAS_COLS = 16, ATLAS_ROWS = 6; // characters 32..127
const int ATLAS_W = CELL_W * ATLAS_COLS, ATLAS_H = CELL_H * ATLAS_ROWS;
}

TextRenderer::~TextRenderer() {
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    if (m_texture) glDeleteTextures(1, &m_texture);
}

bool TextRenderer::init() {
    if (!m_shader.load("shaders/ui.vert", "shaders/ui.frag")) return false;

    // ---- build the font atlas texture ----
    std::vector<unsigned char> pixels(ATLAS_W * ATLAS_H, 0);
    for (int c = 32; c < 128; ++c) {
        int idx = c - 32;
        int cx = (idx % ATLAS_COLS) * CELL_W, cy = (idx / ATLAS_COLS) * CELL_H;
        if (c == 127) {   // solid block used for rectangles
            for (int y = 0; y < CELL_H; ++y)
                for (int x = 0; x < CELL_W; ++x) pixels[(cy + y) * ATLAS_W + cx + x] = 255;
            continue;
        }
        const unsigned char* rows = fontGlyph((char)c);
        for (int r = 0; r < 7; ++r)
            for (int col = 0; col < 5; ++col)
                if (rows[r] & (1 << (4 - col))) pixels[(cy + r) * ATLAS_W + cx + col] = 255;
    }
    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS_W, ATLAS_H, 0, GL_RED, GL_UNSIGNED_BYTE, &pixels[0]);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // ---- dynamic vertex buffer: x, y, u, v, r, g, b, a ----
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    const GLsizei stride = 8 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (const void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (const void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, (const void*)(4 * sizeof(float)));
    glBindVertexArray(0);
    return true;
}

void TextRenderer::begin(int w, int h) {
    m_width = w > 0 ? w : 1;
    m_height = h > 0 ? h : 1;
    m_vertices.clear();
}

void TextRenderer::quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const vec4& c) {
    const float v[6][4] = {{x0, y0, u0, v0}, {x1, y0, u1, v0}, {x1, y1, u1, v1},
                           {x0, y0, u0, v0}, {x1, y1, u1, v1}, {x0, y1, u0, v1}};
    for (int i = 0; i < 6; ++i) {
        m_vertices.push_back(v[i][0]); m_vertices.push_back(v[i][1]);
        m_vertices.push_back(v[i][2]); m_vertices.push_back(v[i][3]);
        m_vertices.push_back(c.x); m_vertices.push_back(c.y); m_vertices.push_back(c.z); m_vertices.push_back(c.w);
    }
}

void TextRenderer::rect(float x, float y, float w, float h, const vec4& color) {
    // sample the centre of the solid block glyph (character 127)
    int idx = 127 - 32;
    float u = ((idx % ATLAS_COLS) * CELL_W + 2.5f) / (float)ATLAS_W;
    float v = ((idx / ATLAS_COLS) * CELL_H + 3.5f) / (float)ATLAS_H;
    quad(x, y, x + w, y + h, u, v, u, v, color);
}

void TextRenderer::text(float x, float y, const std::string& str, const vec4& color, float scale) {
    float cx = x, cy = y;
    for (size_t i = 0; i < str.size(); ++i) {
        unsigned char c = (unsigned char)str[i];
        if (c == '\n') { cx = x; cy += lineHeight(scale); continue; }
        if (c < 32 || c >= 127) c = '?';
        if (c != ' ') {
            int idx = c - 32;
            float u0 = (float)((idx % ATLAS_COLS) * CELL_W) / ATLAS_W;
            float v0 = (float)((idx / ATLAS_COLS) * CELL_H) / ATLAS_H;
            float u1 = u0 + 5.0f / ATLAS_W, v1 = v0 + 7.0f / ATLAS_H;
            quad(cx, cy, cx + 5.0f * scale, cy + 7.0f * scale, u0, v0, u1, v1, color);
        }
        cx += 6.0f * scale;
    }
}

void TextRenderer::textShadowed(float x, float y, const std::string& str, const vec4& color, float scale) {
    text(x + scale * 0.75f, y + scale * 0.75f, str, vec4(0.0f, 0.0f, 0.0f, color.w * 0.75f), scale);
    text(x, y, str, color, scale);
}

float TextRenderer::textWidth(const std::string& str, float scale) const {
    size_t longest = 0, current = 0;
    for (size_t i = 0; i < str.size(); ++i) {
        if (str[i] == '\n') { current = 0; continue; }
        ++current;
        if (current > longest) longest = current;
    }
    return longest > 0 ? (longest * 6.0f - 1.0f) * scale : 0.0f;
}

void TextRenderer::end() {
    if (m_vertices.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_shader.use();
    // orthographic projection: pixel (0,0) = top-left corner of the window
    m_shader.setMat4("uProjection", ortho(0.0f, (float)m_width, (float)m_height, 0.0f, -1.0f, 1.0f));
    m_shader.setInt("uFont", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_texture);

    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m_vertices.size() * sizeof(float)), &m_vertices[0], GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(m_vertices.size() / 8));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    m_vertices.clear();
}
