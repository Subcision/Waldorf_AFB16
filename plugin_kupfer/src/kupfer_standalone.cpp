/*
 * kupfer_standalone.cpp - Standalone Windows Audio + MIDI Workstation Host
 *                         for Waldorf AFB16 "KUPFER" (`AFB16_Kupfer_Standalone.exe`)
 *
 * Opens the full 1180x740 60 FPS Direct2D hardware UI immediately, streams real-time
 * 48 kHz stereo audio via WinMM `waveOut`, and auto-connects to the first available
 * Windows MIDI Input controller (`midiInOpen`).
 */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <atomic>
#include <vector>
#include <algorithm>
#include <cmath>

#include "kupfer_dsp.h"
#include "kupfer_gui.h"

#pragma comment(lib, "winmm.lib")

HINSTANCE g_kupferModuleInstance = NULL;

static constexpr int kSampleRate  = 48000;
static constexpr int kBlockFrames = 256;
static constexpr int kNumBuffers  = 4;

static void CALLBACK midiInCallback(
    HMIDIIN, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR)
{
    auto *dsp = reinterpret_cast<KupferDspEngine *>(dwInstance);
    if (!dsp || wMsg != MIM_DATA) return;

    uint8_t status = (uint8_t)(dwParam1 & 0xFF) & 0xF0;
    uint8_t d1     = (uint8_t)((dwParam1 >> 8)  & 0x7F);
    uint8_t d2     = (uint8_t)((dwParam1 >> 16) & 0x7F);

    if (status == 0x90 && d2 > 0) {
        dsp->noteOn(d1, (float)d2 / 127.0f);
    } else if (status == 0x80 || (status == 0x90 && d2 == 0)) {
        dsp->noteOff(d1);
    } else if (status == 0xE0) {
        int bend = ((int)d2 << 7) | (int)d1;
        dsp->setPitchBend(((float)(bend - 8192) / 8192.0f) * 2.0f);
    }
}

struct AudioPump {
    KupferDspEngine  *dsp        = nullptr;
    HWAVEOUT          hWaveOut   = NULL;
    HANDLE            hEvent     = NULL;
    HANDLE            hThread    = NULL;
    std::atomic<bool> running{false};
    WAVEHDR           hdrs[kNumBuffers]{};
    std::vector<int16_t> pcmBufs[kNumBuffers];

    static DWORD WINAPI threadProc(LPVOID param) {
        auto *self = static_cast<AudioPump *>(param);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

        std::vector<float> zeroIn(kBlockFrames, 0.0f);
        std::vector<float> outL(kBlockFrames, 0.0f);
        std::vector<float> outR(kBlockFrames, 0.0f);

        while (self->running.load()) {
            for (int b = 0; b < kNumBuffers && self->running.load(); ++b) {
                if (self->hdrs[b].dwFlags & WHDR_DONE) {
                    self->dsp->process(zeroIn.data(), zeroIn.data(),
                                       outL.data(), outR.data(), kBlockFrames, false);
                    int16_t *dst = self->pcmBufs[b].data();
                    for (int i = 0; i < kBlockFrames; ++i) {
                        float l = std::clamp(outL[i], -1.0f, 1.0f);
                        float r = std::clamp(outR[i], -1.0f, 1.0f);
                        dst[i * 2 + 0] = (int16_t)(l * 32760.0f);
                        dst[i * 2 + 1] = (int16_t)(r * 32760.0f);
                    }
                    waveOutWrite(self->hWaveOut, &self->hdrs[b], sizeof(WAVEHDR));
                }
            }
            WaitForSingleObject(self->hEvent, 10);
        }
        return 0;
    }

    bool start(KupferDspEngine *engine) {
        dsp = engine;
        dsp->prepare((double)kSampleRate, kBlockFrames);

        WAVEFORMATEX wfx{};
        wfx.wFormatTag      = WAVE_FORMAT_PCM;
        wfx.nChannels       = 2;
        wfx.nSamplesPerSec  = kSampleRate;
        wfx.wBitsPerSample  = 16;
        wfx.nBlockAlign     = 4;
        wfx.nAvgBytesPerSec = kSampleRate * 4;

        hEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
        if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, (DWORD_PTR)hEvent, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            CloseHandle(hEvent);
            hEvent = NULL;
            return false;
        }

        for (int b = 0; b < kNumBuffers; ++b) {
            pcmBufs[b].assign(kBlockFrames * 2, 0);
            hdrs[b].lpData         = reinterpret_cast<LPSTR>(pcmBufs[b].data());
            hdrs[b].dwBufferLength = kBlockFrames * 4;
            waveOutPrepareHeader(hWaveOut, &hdrs[b], sizeof(WAVEHDR));
            hdrs[b].dwFlags |= WHDR_DONE;
        }

        running.store(true);
        hThread = CreateThread(NULL, 0, threadProc, this, 0, NULL);
        return true;
    }

    void stop() {
        running.store(false);
        if (hEvent) SetEvent(hEvent);
        if (hThread) {
            WaitForSingleObject(hThread, 1000);
            CloseHandle(hThread);
            hThread = NULL;
        }
        if (hWaveOut) {
            waveOutReset(hWaveOut);
            for (int b = 0; b < kNumBuffers; ++b) {
                waveOutUnprepareHeader(hWaveOut, &hdrs[b], sizeof(WAVEHDR));
            }
            waveOutClose(hWaveOut);
            hWaveOut = NULL;
        }
        if (hEvent) {
            CloseHandle(hEvent);
            hEvent = NULL;
        }
    }
};

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int)
{
    g_kupferModuleInstance = hInstance;

    KupferDspEngine engine;
    AudioPump       audio;
    HMIDIIN         hMidiIn = NULL;

    audio.start(&engine);
    if (midiInGetNumDevs() > 0) {
        if (midiInOpen(&hMidiIn, 0, (DWORD_PTR)midiInCallback, (DWORD_PTR)&engine, CALLBACK_FUNCTION) == MMSYSERR_NOERROR) {
            midiInStart(hMidiIn);
        }
    }

    KupferEditorGui gui(&engine);
    if (!gui.open(NULL)) {
        audio.stop();
        return 1;
    }

    MSG msg{};
    while (IsWindow(gui.getHwnd()) && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hMidiIn) {
        midiInStop(hMidiIn);
        midiInClose(hMidiIn);
    }
    audio.stop();
    engine.releaseHardware();
    return 0;
}
