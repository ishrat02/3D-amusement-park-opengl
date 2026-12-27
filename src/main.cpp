// =============================================================================
//  3D AMUSEMENT PARK  -  Computer Graphics project
//  OpenGL 3.3 core, GLSL shaders, hand-written math / window / GL loader.
//  See README.md and docs/IMPLEMENTATION_NOTES.md
// =============================================================================
#include <cstdio>
#include "app/Application.h"

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // log immediately (also when redirected to a file)
    Application app;
    return app.run();
}
