// =============================================================================
//  Fireworks.h  -  Show in the night sky behind the park
// -----------------------------------------------------------------------------
//  A shell rises, then bursts into hundreds of sparks. The sparks are a static
//  mesh: the vertex shader (motion.glsl, MOVE_SPARK) computes their place from
//  the age of the burst, so one burst is one draw call without work for the CPU.
//  Motion with air resistance k:  p(t) = c + v0 (1 - e^(-kt)) / k + fall(t)
//  Sparks are drawn with additive blending and glow (bloom); every burst also
//  brightens the ground in its colour. The bang arrives later than the light.
// =============================================================================
#pragma once
#include <vector>
#include "gfx/Mesh.h"

class Renderer;

class Fireworks {
public:
    Fireworks();
    void start();                       // about 45 seconds
    void stop() { m_running = false; m_shells.clear(); m_bangs.clear(); }
    bool running() const { return m_running; }
    void update(float dt, const vec3& listener);
    void draw(Renderer& r) const;       // after everything else (transparent)
    vec3 flash() const;                 // light on the park
    // Bursts that are heard in this frame
    const std::vector<vec3>& heard() const { return m_heard; }

private:
    static const int KINDS = 5;
    struct Shell {
        vec3 from, to, color, color2;
        float time, rise;               // time < 0: still waiting; rise = seconds until the burst
        int   kind;
        bool  burst;
    };
    struct Bang { vec3 pos; float delay; };

    static float duration(int kind);
    Shell makeShell(float when, bool finale);

    Mesh m_sparks[KINDS], m_trail;
    std::vector<Shell> m_shells;
    std::vector<Bang>  m_bangs;
    std::vector<vec3>  m_heard;
    Random m_rng;
    bool m_running = false;
};
