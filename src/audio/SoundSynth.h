// =============================================================================
//  SoundSynth.h  -  All sounds of the park, computed sample by sample
// -----------------------------------------------------------------------------
//  No recordings are used. Every sound is built from three basic elements:
//    * oscillators : sin(phase) for tones (birds, crickets, whistle)
//    * noise       : random numbers for water, wind, rumbling and steps
//    * filters     : remove low or high frequencies, or keep a narrow band
//  and envelopes (volume over time), usually exp(-t / decay).
//
//  The main thread describes the situation in a SoundScene (which sources are
//  near, how fast the rides move); the audio thread calls render().
// =============================================================================
#pragma once
#include "math/MathLib.h"

// Volume in the left and right ear
struct Ears {
    float left = 0.0f, right = 0.0f;
};

struct SoundScene {
    float master = 0.0f;                 // 0 = silent (paused, muted)
    float wind = 0.0f;                   // breeze in the trees
    float rush = 0.0f;                   // air rushing past on a fast ride
    float birds = 0.0f, crickets = 0.0f; // day / night
    Ears  fountain;
    Ears  coaster, train, pirate;
    float coasterSpeed = 0.0f;           // m/s
    float trainSpeed = 0.0f;             // m/s
    bool  coasterClimbs = false;         // chain lift: clicking of the safety catch
    unsigned int steps = 0;              // counts the player's footsteps
    bool  stepOnStone = true;
    unsigned int whistles = 0;           // counts the departures of the train
    unsigned int bangs = 0;              // counts the fireworks heard
    Ears  bang;                          // volume of the last one
    unsigned int clanks = 0;             // counts impacts of balls and cans
    float clank = 0.0f;                  // strength of the last one, 0..1
    unsigned int bumps = 0;              // counts collisions of the bumper cars
    Ears  bump;                          // volume of the last one
    unsigned int chimes = 0;             // counts successful interactions (ticket bought, ...)
};

class SoundSynth {
public:
    static const int RATE = 44100;       // samples per second
    void render(short* stereo, int frames, const SoundScene& target);

private:
    // First-order low-pass filter: y += a (x - y)
    struct LowPass {
        float y = 0.0f;
        float run(float x, float a) { y += a * (x - y); return y; }
    };
    // State-variable filter, keeps the band around one frequency
    struct BandPass {
        float low = 0.0f, band = 0.0f;
        float run(float x, float f, float damping) {
            low += f * band;
            float high = x - low - damping * band;
            band += f * high;
            return band;
        }
    };
    struct Bird  { float time = 1e9f, length = 0.1f, gap = 0.05f, from = 3000, to = 4000, pan = 0.5f, volume = 0, phase = 0; int notes = 0; };

    struct Bang { float time = 1e9f; Ears volume; LowPass low, low2, sub; float crackle = 0; };

    float noise();                       // white noise, -1 .. 1
    float random() { return 0.5f + 0.5f * noise(); }
    void  startBird(Bird& b);

    unsigned int m_seed = 2463534242u;
    SoundScene m_now;                    // smoothed values, follow the target without clicks
    bool m_first = true;
    float m_time = 0.0f;

    Bird  m_birds[3];
    LowPass m_windLow, m_windLow2, m_windGust, m_rushLow, m_rushLow2, m_waterLow, m_waterLow2, m_waterHigh, m_subsonic, m_rumble, m_rumble2, m_stepLow, m_stepLow2, m_stepHigh, m_trainRumble;
    BandPass m_roar, m_whoosh, m_chuff, m_catchBand;
    float m_dropPhase = 0, m_dropStep = 0, m_dropVolume = 0;
    float m_cricket[2] = {0, 0};
    float m_jointDistance = 0, m_jointVolume = 0, m_catchTime = 0, m_catchVolume = 0;
    float m_chuffDistance = 0, m_chuffVolume = 0;
    float m_stepTime = 1e9f, m_whistleTime = 1e9f, m_chimeTime = 1e9f;
    float m_stepVolume = 1.0f, m_whistlePhase[3] = {0, 0, 0}, m_chimePhase[2] = {0, 0};
    Bang  m_bang[6];
    float m_clankTime = 1e9f, m_clankVolume = 0, m_clankPitch = 1, m_clankPhase[3] = {0, 0, 0};
    float m_bumpTime = 1e9f;
    Ears  m_bumpVolume;
    LowPass m_bumpLow, m_bumpLow2, m_bumpSub;
    unsigned int m_bangs = 0, m_clanks = 0, m_bumps = 0;
    unsigned int m_steps = 0, m_whistles = 0, m_chimes = 0;
};
