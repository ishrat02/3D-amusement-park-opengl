// =============================================================================
//  Platform_Win32.cpp  -  Win32 window + WGL OpenGL 3.3 core context + input.
// =============================================================================
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WINVER
#define WINVER 0x0601
#endif
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/Platform.h"
#include "core/FileUtil.h"
#include "gfx/GL.h"

// ---- WGL extension constants (from wglext.h) ----
#define WGL_DRAW_TO_WINDOW_ARB            0x2001
#define WGL_ACCELERATION_ARB              0x2003
#define WGL_SUPPORT_OPENGL_ARB            0x2010
#define WGL_DOUBLE_BUFFER_ARB             0x2011
#define WGL_PIXEL_TYPE_ARB                0x2013
#define WGL_COLOR_BITS_ARB                0x2014
#define WGL_ALPHA_BITS_ARB                0x201B
#define WGL_DEPTH_BITS_ARB                0x2022
#define WGL_STENCIL_BITS_ARB              0x2023
#define WGL_FULL_ACCELERATION_ARB         0x2027
#define WGL_TYPE_RGBA_ARB                 0x202B
#define WGL_SAMPLE_BUFFERS_ARB            0x2041
#define WGL_SAMPLES_ARB                   0x2042
#define WGL_CONTEXT_MAJOR_VERSION_ARB     0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB     0x2092
#define WGL_CONTEXT_FLAGS_ARB             0x2094
#define WGL_CONTEXT_PROFILE_MASK_ARB      0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB  0x00000001

typedef BOOL  (WINAPI* WglChoosePixelFormatFn)(HDC, const int*, const FLOAT*, UINT, int*, UINT*);
typedef HGLRC (WINAPI* WglCreateContextAttribsFn)(HDC, HGLRC, const int*);
typedef BOOL  (WINAPI* WglSwapIntervalFn)(int);

static Platform* g_platform = nullptr;
static const char* WINDOW_CLASS = "AmusementParkWindowClass";

static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Platform* p = g_platform;
    if (!p) return DefWindowProcA(hwnd, msg, wParam, lParam);
    switch (msg) {
    case WM_CLOSE:
        p->onClose();
        return 0;
    case WM_SIZE:
        p->onResize((int)LOWORD(lParam), (int)HIWORD(lParam));
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        p->onKey((int)wParam, true, (lParam & (1 << 30)) != 0);
        if (msg == WM_SYSKEYDOWN && wParam == VK_F4) break;   // keep Alt+F4 working
        return 0;
    case WM_CHAR:
        p->onCharacter((unsigned int)wParam);
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        p->onKey((int)wParam, false, false);
        return 0;
    case WM_MOUSEWHEEL:
        p->onScroll((float)(short)HIWORD(wParam) / 120.0f);
        return 0;
    case WM_LBUTTONDOWN:
        p->onLeftButton(true);
        return 0;
    case WM_LBUTTONUP:
        p->onLeftButton(false);
        return 0;
    case WM_SETFOCUS:
        p->onFocus(true);
        return 0;
    case WM_KILLFOCUS:
        p->onFocus(false);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT && p->wantsHiddenCursor()) {
            SetCursor(NULL);
            return TRUE;
        }
        break;
    default:
        break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

bool Platform::create(int width, int height, const char* title, bool vsync, int msaaSamples) {
    g_platform = this;
    HINSTANCE instance = GetModuleHandleA(NULL);

    // Remember where the executable lives (used to find shaders / config.ini)
    char exePath[MAX_PATH] = {0};
    GetModuleFileNameA(NULL, exePath, MAX_PATH);
    std::string dir(exePath);
    size_t slash = dir.find_last_of("\\/");
    if (slash != std::string::npos) dir = dir.substr(0, slash);
    setExecutableDirectory(dir);

    // Ask Windows not to bitmap-stretch the window on high-DPI screens.
    typedef BOOL(WINAPI * SetDpiAwareFn)(void);
    HMODULE user32 = GetModuleHandleA("user32.dll");
    if (user32) {
        SetDpiAwareFn setDpiAware = (SetDpiAwareFn)GetProcAddress(user32, "SetProcessDPIAware");
        if (setDpiAware) setDpiAware();
    }

    WNDCLASSA wc;
    std::memset(&wc, 0, sizeof(wc));
    wc.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.lpszClassName = WINDOW_CLASS;
    if (!RegisterClassA(&wc)) {
        std::printf("[platform] RegisterClass failed\n");
        return false;
    }

    // ---- Step 1: temporary window + legacy context to obtain WGL extensions ----
    WglChoosePixelFormatFn wglChoosePixelFormat = nullptr;
    WglCreateContextAttribsFn wglCreateContextAttribs = nullptr;
    WglSwapIntervalFn wglSwapInterval = nullptr;
    {
        HWND dummy = CreateWindowA(WINDOW_CLASS, "dummy", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16,
                                   NULL, NULL, instance, NULL);
        HDC dc = GetDC(dummy);
        PIXELFORMATDESCRIPTOR pfd;
        std::memset(&pfd, 0, sizeof(pfd));
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        int fmt = ChoosePixelFormat(dc, &pfd);
        SetPixelFormat(dc, fmt, &pfd);
        HGLRC rc = wglCreateContext(dc);
        wglMakeCurrent(dc, rc);
        wglChoosePixelFormat = (WglChoosePixelFormatFn)wglGetProcAddress("wglChoosePixelFormatARB");
        wglCreateContextAttribs = (WglCreateContextAttribsFn)wglGetProcAddress("wglCreateContextAttribsARB");
        wglSwapInterval = (WglSwapIntervalFn)wglGetProcAddress("wglSwapIntervalEXT");
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(rc);
        ReleaseDC(dummy, dc);
        DestroyWindow(dummy);
    }

    // ---- Step 2: the real window ----
    DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
    RECT rect = {0, 0, width, height};
    AdjustWindowRect(&rect, style, FALSE);
    HWND hwnd = CreateWindowA(WINDOW_CLASS, title, style, CW_USEDEFAULT, CW_USEDEFAULT,
                              rect.right - rect.left, rect.bottom - rect.top,
                              NULL, NULL, instance, NULL);
    if (!hwnd) {
        std::printf("[platform] CreateWindow failed\n");
        return false;
    }
    HDC hdc = GetDC(hwnd);
    m_hwnd = hwnd;
    m_hdc = hdc;

    // ---- Step 3: pixel format (with MSAA if available) ----
    int pixelFormat = 0;
    if (wglChoosePixelFormat) {
        for (int samples = msaaSamples; samples >= 0 && pixelFormat == 0; samples = (samples > 1 ? samples / 2 : -1)) {
            int attribs[] = {
                WGL_DRAW_TO_WINDOW_ARB, 1,
                WGL_SUPPORT_OPENGL_ARB, 1,
                WGL_DOUBLE_BUFFER_ARB, 1,
                WGL_ACCELERATION_ARB, WGL_FULL_ACCELERATION_ARB,
                WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB,
                WGL_COLOR_BITS_ARB, 32,
                WGL_ALPHA_BITS_ARB, 8,
                WGL_DEPTH_BITS_ARB, 24,
                WGL_STENCIL_BITS_ARB, 8,
                WGL_SAMPLE_BUFFERS_ARB, samples > 1 ? 1 : 0,
                WGL_SAMPLES_ARB, samples > 1 ? samples : 0,
                0
            };
            UINT numFormats = 0;
            int found = 0;
            if (wglChoosePixelFormat(hdc, attribs, NULL, 1, &found, &numFormats) && numFormats > 0)
                pixelFormat = found;
        }
    }
    PIXELFORMATDESCRIPTOR pfd;
    std::memset(&pfd, 0, sizeof(pfd));
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    if (pixelFormat == 0) pixelFormat = ChoosePixelFormat(hdc, &pfd);
    DescribePixelFormat(hdc, pixelFormat, sizeof(pfd), &pfd);
    if (!SetPixelFormat(hdc, pixelFormat, &pfd)) {
        std::printf("[platform] SetPixelFormat failed\n");
        return false;
    }

    // ---- Step 4: OpenGL 3.3 core profile context ----
    HGLRC rc = NULL;
    if (wglCreateContextAttribs) {
        int ctxAttribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
            WGL_CONTEXT_MINOR_VERSION_ARB, 3,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0
        };
        rc = wglCreateContextAttribs(hdc, NULL, ctxAttribs);
    }
    if (!rc) {
        std::printf("[platform] could not create a 3.3 core context, trying legacy context\n");
        rc = wglCreateContext(hdc);
    }
    if (!rc || !wglMakeCurrent(hdc, rc)) {
        MessageBoxA(NULL, "Could not create an OpenGL context.\nOpenGL 3.3 is required.", "Error", MB_ICONERROR);
        return false;
    }
    m_hglrc = rc;

    if (!loadOpenGLFunctions()) {
        MessageBoxA(NULL, "Failed to load required OpenGL 3.3 functions.\nPlease update your graphics driver.",
                    "Error", MB_ICONERROR);
        return false;
    }
    if (wglSwapInterval) wglSwapInterval(vsync ? 1 : 0);

    std::printf("[gl] vendor   : %s\n", (const char*)glGetString(GL_VENDOR));
    std::printf("[gl] renderer : %s\n", (const char*)glGetString(GL_RENDERER));
    std::printf("[gl] version  : %s\n", (const char*)glGetString(GL_VERSION));

    RECT client;
    GetClientRect(hwnd, &client);
    m_width = client.right - client.left;
    m_height = client.bottom - client.top;

    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    m_timerFreq = freq.QuadPart;
    m_timerStart = now.QuadPart;

    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    return true;
}

void Platform::destroy() {
    setMouseCaptured(false);
    if (m_hglrc) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext((HGLRC)m_hglrc);
        m_hglrc = nullptr;
    }
    if (m_hwnd) {
        ReleaseDC((HWND)m_hwnd, (HDC)m_hdc);
        DestroyWindow((HWND)m_hwnd);
        m_hwnd = nullptr;
    }
    g_platform = nullptr;
}

bool Platform::pollEvents() {
    std::memset(m_pressed, 0, sizeof(m_pressed));
    m_typed.clear();
    m_scroll = 0;
    m_leftClicked = false;
    m_mouseDX = m_mouseDY = 0;

    MSG msg;
    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) m_quit = true;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    // Mouse-look: measure how far the cursor moved from the window centre,
    // then put it back to the centre (classic FPS mouse capture).
    if (m_captured && m_focused) {
        HWND hwnd = (HWND)m_hwnd;
        RECT rc;
        GetClientRect(hwnd, &rc);
        POINT center = {(rc.right - rc.left) / 2, (rc.bottom - rc.top) / 2};
        ClientToScreen(hwnd, &center);
        POINT cursor;
        GetCursorPos(&cursor);
        if (!m_skipMouseFrame) {
            m_mouseDX = (float)(cursor.x - center.x);
            m_mouseDY = (float)(cursor.y - center.y);
        }
        m_skipMouseFrame = false;
        SetCursorPos(center.x, center.y);
    }
    return !m_quit;
}

void Platform::swapBuffers() { SwapBuffers((HDC)m_hdc); }

bool Platform::keyDown(int key) const { return key >= 0 && key < 256 && m_keys[key]; }
bool Platform::keyPressed(int key) const { return key >= 0 && key < 256 && m_pressed[key]; }

void Platform::onKey(int vk, bool down, bool repeat) {
    if (vk < 0 || vk >= 256) return;
    if (down && !repeat) m_pressed[vk] = true;
    m_keys[vk] = down;
}

void Platform::onFocus(bool focused) {
    m_focused = focused;
    if (!focused) {
        std::memset(m_keys, 0, sizeof(m_keys));
        if (m_captured) {
            ClipCursor(NULL);
        }
    } else if (m_captured) {
        setMouseCaptured(true);
    }
}

void Platform::setMouseCaptured(bool captured) {
    HWND hwnd = (HWND)m_hwnd;
    m_captured = captured;
    if (!hwnd) return;
    if (captured) {
        RECT rc;
        GetClientRect(hwnd, &rc);
        POINT tl = {rc.left, rc.top}, br = {rc.right, rc.bottom};
        ClientToScreen(hwnd, &tl);
        ClientToScreen(hwnd, &br);
        RECT clip = {tl.x, tl.y, br.x, br.y};
        ClipCursor(&clip);
        SetCursor(NULL);
        m_skipMouseFrame = true;
    } else {
        ClipCursor(NULL);
        SetCursor(LoadCursor(NULL, IDC_ARROW));
    }
}

double Platform::timeSeconds() const {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - m_timerStart) / (double)m_timerFreq;
}

void Platform::setTitle(const char* title) { SetWindowTextA((HWND)m_hwnd, title); }

void Platform::toggleFullscreen() {
    HWND hwnd = (HWND)m_hwnd;
    if (!m_fullscreen) {
        RECT r;
        GetWindowRect(hwnd, &r);
        m_savedRect[0] = r.left; m_savedRect[1] = r.top;
        m_savedRect[2] = r.right; m_savedRect[3] = r.bottom;
        m_savedStyle = GetWindowLongA(hwnd, GWL_STYLE);
        MONITORINFO mi;
        mi.cbSize = sizeof(mi);
        GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongA(hwnd, GWL_STYLE, (m_savedStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        m_fullscreen = true;
    } else {
        SetWindowLongA(hwnd, GWL_STYLE, m_savedStyle);
        SetWindowPos(hwnd, NULL, m_savedRect[0], m_savedRect[1],
                     m_savedRect[2] - m_savedRect[0], m_savedRect[3] - m_savedRect[1],
                     SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOZORDER);
        m_fullscreen = false;
    }
    if (m_captured) setMouseCaptured(true);
}
