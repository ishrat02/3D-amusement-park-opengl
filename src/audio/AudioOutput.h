// =============================================================================
//  AudioOutput.h  -  Plays the synthesiser through the sound card (Win32 waveOut)
// -----------------------------------------------------------------------------
//  A second thread keeps six short buffers filled. It needs the scene only for
//  a moment, so the main thread hands over a copy protected by a lock.
//  Without a sound card the program simply stays silent.
// =============================================================================
#pragma once
#include <memory>
#include "audio/SoundSynth.h"

class AudioOutput {
public:
    AudioOutput();
    ~AudioOutput();
    bool start();
    void stop();
    void setScene(const SoundScene& scene);

private:
    struct Impl;                         // keeps <windows.h> out of this header
    std::unique_ptr<Impl> m_impl;
};
