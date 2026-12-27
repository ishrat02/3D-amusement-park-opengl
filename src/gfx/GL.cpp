#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "gfx/GL.h"
#include <windows.h>
#include <cstdio>

#define GL_DEFINE_FN(ret, name, params) PFN_##name##_T name = nullptr;
namespace glfn { GL_FUNCTION_LIST(GL_DEFINE_FN) }
#undef GL_DEFINE_FN

// wglGetProcAddress only returns extension / GL>1.1 functions; the GL 1.1 core
// functions must be taken from opengl32.dll directly.
static void* getGLProc(const char* name) {
    void* p = (void*)wglGetProcAddress(name);
    if (p == nullptr || p == (void*)0x1 || p == (void*)0x2 || p == (void*)0x3 || p == (void*)-1) {
        static HMODULE module = LoadLibraryA("opengl32.dll");
        p = module ? (void*)GetProcAddress(module, name) : nullptr;
    }
    return p;
}

bool loadOpenGLFunctions() {
    int missing = 0;
#define GL_LOAD_FN(ret, name, params) \
    glfn::name = (PFN_##name##_T)getGLProc(#name); \
    if (!glfn::name) { std::printf("[gl] missing function %s\n", #name); ++missing; }
    GL_FUNCTION_LIST(GL_LOAD_FN)
#undef GL_LOAD_FN
    return missing == 0;
}
