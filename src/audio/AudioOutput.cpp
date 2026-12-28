#include "audio/AudioOutput.h"
#include <cstdio>
#include <cstring>
#include <windows.h>
#include <mmsystem.h>

struct AudioOutput::Impl {
    static const int BUFFERS = 6;
    static const int FRAMES = 1024;      // 23 ms per buffer

    HWAVEOUT device = nullptr;
    HANDLE wake = nullptr, thread = nullptr;
    volatile LONG running = 0;
    CRITICAL_SECTION lock;
    SoundScene scene;
    SoundSynth synth;
    WAVEHDR headers[BUFFERS];
    short samples[BUFFERS][FRAMES * 2];

    void fill(WAVEHDR& h) {
        SoundScene copy;
        EnterCriticalSection(&lock);
        copy = scene;
        LeaveCriticalSection(&lock);
        synth.render((short*)h.lpData, FRAMES, copy);
        h.dwFlags &= ~WHDR_DONE;
        waveOutWrite(device, &h, sizeof(h));
    }

    static DWORD WINAPI run(LPVOID self) {
        Impl& a = *(Impl*)self;
        for (int i = 0; i < BUFFERS; ++i) a.fill(a.headers[i]);
        while (InterlockedCompareExchange(&a.running, 0, 0)) {
            WaitForSingleObject(a.wake, 100);          // signalled when a buffer has been played
            for (int i = 0; i < BUFFERS; ++i)
                if (a.headers[i].dwFlags & WHDR_DONE) a.fill(a.headers[i]);
        }
        return 0;
    }
};

AudioOutput::AudioOutput() : m_impl(new Impl) { InitializeCriticalSection(&m_impl->lock); }

AudioOutput::~AudioOutput() {
    stop();
    DeleteCriticalSection(&m_impl->lock);
}

bool AudioOutput::start() {
    Impl& a = *m_impl;
    if (a.device) return true;
    WAVEFORMATEX format;
    std::memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = SoundSynth::RATE;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = SoundSynth::RATE * 4;

    a.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (waveOutOpen(&a.device, WAVE_MAPPER, &format, (DWORD_PTR)a.wake, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        std::printf("[audio] no sound device - the park stays silent\n");
        a.device = nullptr;
        CloseHandle(a.wake);
        a.wake = nullptr;
        return false;
    }
    for (int i = 0; i < Impl::BUFFERS; ++i) {
        std::memset(&a.headers[i], 0, sizeof(WAVEHDR));
        a.headers[i].lpData = (LPSTR)a.samples[i];
        a.headers[i].dwBufferLength = sizeof(a.samples[i]);
        waveOutPrepareHeader(a.device, &a.headers[i], sizeof(WAVEHDR));
    }
    InterlockedExchange(&a.running, 1);
    a.thread = CreateThread(nullptr, 0, Impl::run, &a, 0, nullptr);
    if (!a.thread) {
        stop();
        return false;
    }
    SetThreadPriority(a.thread, THREAD_PRIORITY_ABOVE_NORMAL);
    std::printf("[audio] sound output started (%d Hz stereo)\n", SoundSynth::RATE);
    return true;
}

void AudioOutput::stop() {
    Impl& a = *m_impl;
    if (!a.device) return;
    InterlockedExchange(&a.running, 0);
    if (a.thread) {
        SetEvent(a.wake);
        WaitForSingleObject(a.thread, INFINITE);
        CloseHandle(a.thread);
        a.thread = nullptr;
    }
    waveOutReset(a.device);              // returns all buffers
    for (int i = 0; i < Impl::BUFFERS; ++i) waveOutUnprepareHeader(a.device, &a.headers[i], sizeof(WAVEHDR));
    waveOutClose(a.device);
    a.device = nullptr;
    CloseHandle(a.wake);
    a.wake = nullptr;
}

void AudioOutput::setScene(const SoundScene& scene) {
    EnterCriticalSection(&m_impl->lock);
    m_impl->scene = scene;
    LeaveCriticalSection(&m_impl->lock);
}
