// =============================================================================
//  Platform.h  -  Window, OpenGL context, keyboard/mouse input and timing.
//  Implemented directly on Win32 + WGL (Platform_Win32.cpp), so the project has
//  no third-party dependencies at all.
// =============================================================================
#pragma once
#include <string>

// Virtual-key codes (same values as the Win32 VK_* constants)
namespace Key {
enum : int {
    LeftMouse = 0x01, Backspace = 0x08, Tab = 0x09, Enter = 0x0D, Shift = 0x10, Control = 0x11, Alt = 0x12,
    Escape = 0x1B, Space = 0x20, PageUp = 0x21, PageDown = 0x22,
    Left = 0x25, Up = 0x26, Right = 0x27, Down = 0x28,
    F1 = 0x70, F2 = 0x71, F3 = 0x72, F4 = 0x73, F5 = 0x74, F6 = 0x75,
    F7 = 0x76, F8 = 0x77, F9 = 0x78, F10 = 0x79, F11 = 0x7A, F12 = 0x7B,
    Plus = 0xBB, Minus = 0xBD, LeftBracket = 0xDB, RightBracket = 0xDD,
    NumAdd = 0x6B, NumSubtract = 0x6D
};
}

class Platform {
public:
    bool create(int width, int height, const char* title, bool vsync, int msaaSamples);
    void destroy();

    // Call once per frame: clears per-frame input state, pumps the OS message
    // queue and computes mouse deltas. Returns false when the window closes.
    bool pollEvents();
    void swapBuffers();

    // ---- keyboard ----
    bool keyDown(int key) const;      // held this frame
    bool keyPressed(int key) const;   // went down this frame

    // Characters typed since the last frame (letters, digits, punctuation; 8 = backspace)
    const std::string& typedText() const { return m_typed; }

    // ---- mouse ----
    float mouseDeltaX() const { return m_mouseDX; }
    float mouseDeltaY() const { return m_mouseDY; }
    float scrollDelta() const { return m_scroll; }
    bool  leftClicked() const { return m_leftClicked; }
    void  setMouseCaptured(bool captured);
    bool  isMouseCaptured() const { return m_captured; }

    int  width() const { return m_width; }
    int  height() const { return m_height; }
    bool hasFocus() const { return m_focused; }
    double timeSeconds() const;

    void toggleFullscreen();
    void setTitle(const char* title);
    void requestQuit() { m_quit = true; }

    // ---- internal (called from the window procedure) ----
    void onKey(int vk, bool down, bool repeat);
    void onCharacter(unsigned int c) { if (c == 8 || (c >= 32 && c < 127)) m_typed += (char)c; }
    void onResize(int w, int h) { if (w > 0 && h > 0) { m_width = w; m_height = h; } }
    void onScroll(float d) { m_scroll += d; }
    void onLeftButton(bool down) { if (down) m_leftClicked = true; m_keys[Key::LeftMouse] = down; }
    void onFocus(bool focused);
    void onClose() { m_quit = true; }
    bool wantsHiddenCursor() const { return m_captured; }

private:
    void* m_hwnd = nullptr;
    void* m_hdc = nullptr;
    void* m_hglrc = nullptr;
    int   m_width = 0, m_height = 0;
    bool  m_quit = false;
    bool  m_focused = true;
    bool  m_captured = false;
    bool  m_skipMouseFrame = false;
    bool  m_fullscreen = false;
    int   m_savedRect[4] = {0, 0, 0, 0};
    long  m_savedStyle = 0;
    bool  m_keys[256] = {};
    bool  m_pressed[256] = {};
    std::string m_typed;
    float m_mouseDX = 0, m_mouseDY = 0, m_scroll = 0;
    bool  m_leftClicked = false;
    long long m_timerFreq = 1, m_timerStart = 0;
};
