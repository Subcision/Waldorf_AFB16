/*
 * kupfer_dsp.h - 16-Channel Hybrid Hardware AFB16 + ZDF Analog Twin DSP Engine
 *                Tuned Resonances, Per-Grain Analog Cloud, 8x8 Analog FM & 20x18 Pin Matrix
 */

#ifndef KUPFER_DSP_H
#define KUPFER_DSP_H

#include "kupfer_params.h"
#include "../../sdk/include/afbsdk.h"
#include <vector>
#include <mutex>

/* 2x-Oversampled Topology-Preserving Transform (TPT) Zero-Delay Feedback Ladder Filter
 * + Waldorf Quartic (+54 dB) Analog Overdrive VCA Twin (used when hardware is offline or A/B'd) */
struct KupferZdfChannel {
    double s[4]      = {0.0, 0.0, 0.0, 0.0};
    double dcX1      = 0.0;
    double dcY1      = 0.0;
    float  curPitch  = 69.0f;

    void reset();
    void processBlock(
        const float *in,
        float       *out,
        int          nFrames,
        double       sampleRate,
        float        targetPitch,
        float        resonance,
        float        drive,
        float        glideCoeff,
        bool         slope12dB
    );
};

/* Per-channel grain state for ENGINE_GRANULAR_CLOUD */
struct KupferGrain {
    bool   active        = false;
    double readPos       = 0.0;     /* Fractional sample index in 4-sec capture ring */
    double readStep      = 1.0;     /* Pitch playback ratio (negative for reverse grains) */
    int    ageSamples    = 0;
    int    lengthSamples = 2048;
    float  lockedPitch   = 69.0f;   /* Quantized analog filter pitch held for this grain */
    float  pan           = 0.0f;
};

/* Polyphonic MIDI Voice state */
struct KupferMidiVoice {
    bool    gate      = false;
    int     note      = 60;
    float   velocity  = 0.0f;
    double  oscPhase  = 0.0;
    double  subPhase  = 0.0;
    float   envLevel  = 0.0f;
    uint32_t age      = 0;
};

/* Delay buffer used for latency-aligned parallel/series/SVF dry subtraction & Dub Feedback */
struct KupferDelayLine {
    std::vector<float> buf;
    uint32_t writePos = 0;

    void resize(size_t maxSamples);
    void clear();
    inline void push(float x) {
        if (!buf.empty()) {
            buf[writePos] = x;
            if (++writePos >= buf.size()) writePos = 0;
        }
    }
    inline float read(int delaySamples) const {
        if (buf.empty()) return 0.0f;
        int sz = (int)buf.size();
        if (delaySamples < 0) delaySamples = 0;
        if (delaySamples >= sz) delaySamples = sz - 1;
        int idx = (int)writePos - 1 - delaySamples;
        while (idx < 0) idx += sz;
        return buf[(size_t)idx];
    }
    inline float readFrac(double delaySamples) const {
        if (buf.empty()) return 0.0f;
        int i0 = (int)delaySamples;
        float frac = (float)(delaySamples - (double)i0);
        float a = read(i0);
        float b = read(i0 + 1);
        return a + (b - a) * frac;
    }
};

class KupferDspEngine {
public:
    KupferDspEngine();
    ~KupferDspEngine();

    void prepare(double sampleRate, int maxBlockSize);
    void releaseHardware();
    void resetState();

    /* Parameter & Preset API */
    void  setParamNormalized(int id, float normVal);
    float getParamNormalized(int id) const;
    void  loadPreset(int presetIndex);

    /* Interactive 20x18 Pin Matrix API */
    KupferPinState getMatrixPin(int src, int dst) const;
    void           setMatrixPin(int src, int dst, KupferPinState state);
    void           cycleMatrixPin(int src, int dst);
    void           loadDefaultMatrixForMode(int mode);

    /* Real-time MIDI note/pitchbend events */
    void noteOn(int note, float velocity);
    void noteOff(int note);
    void setPitchBend(float semitones);
    void allNotesOff();

    /* Main stereo audio processing entry point */
    void process(
        const float *inL,
        const float *inR,
        float       *outL,
        float       *outR,
        int          numFrames,
        bool         isOfflineRender
    );

    int  getLatencySamples() const { return m_reportedLatencySamples; }
    void getVisualTelemetry(KupferVisualTelemetry &outSnap) const;

    /* State serialization for DAW project save/recall */
    void serializeState(std::vector<uint8_t> &outBytes) const;
    bool deserializeState(const uint8_t *data, size_t len);

private:
    void syncHardwareAllocation();
    float computeQuantizedPitch(int ch, float baseMidi, float spreadNorm, int scaleMode) const;
    float generateExciterSample(int voiceOrCh, float freqHz, int exciterType);

    double   m_sampleRate             = 48000.0;
    int      m_maxBlockSize           = 1024;
    int      m_afbClient              = AFB_ERR_INVALID_CLIENT;
    int      m_afbFilters[KUPFER_NUM_FILTERS];
    int      m_hwSinglePassLatency    = 0;
    int      m_reportedLatencySamples = 0;

    /* Atomic normalized parameter bank [0..63] */
    std::atomic<float> m_params[PARAM_COUNT];

    /* 20x18 Pin Matrix (protected for UI edits, lock-free byte reads in audio) */
    std::atomic<int8_t> m_pinMatrix[KUPFER_MATRIX_SRCS][KUPFER_MATRIX_DSTS];

    /* ZDF Analog Twin channels + per-channel feedback & alignment state */
    KupferZdfChannel m_zdf[KUPFER_NUM_FILTERS];
    float            m_prevFilterOut[KUPFER_NUM_FILTERS];
    KupferDelayLine  m_chDelay[KUPFER_NUM_FILTERS];
    KupferDelayLine  m_dryDelayL;
    KupferDelayLine  m_dryDelayR;

    /* 4-second Stereo Granular Capture Buffer & 16-Channel Grain Scheduler */
    std::vector<float> m_grainBufL;
    std::vector<float> m_grainBufR;
    uint32_t           m_grainWritePos  = 0;
    double             m_grainSpawnAcc  = 0.0;
    int                m_nextGrainCh    = 0;
    KupferGrain        m_grains[KUPFER_NUM_FILTERS];

    /* 16 MIDI Voices + FM Carrier phases + LFO + Pink noise RNG */
    KupferMidiVoice    m_voices[KUPFER_NUM_FILTERS];
    double             m_fmCarrierPhase[KUPFER_NUM_FILTERS];
    double             m_globalOscPhase[6];
    double             m_lfoPhase       = 0.0;
    float              m_transientEnv   = 0.0f;
    float              m_pitchBendSt    = 0.0f;
    uint32_t           m_voiceCounter   = 0;
    uint32_t           m_rngState       = 0x16111964u;
    float              m_pinkState[5]   = {0};

    /* Preallocated per-block scratch buffers (zero heap allocation on audio thread!) */
    std::vector<float> m_chInBuf[KUPFER_NUM_FILTERS];
    std::vector<float> m_chOutBuf[KUPFER_NUM_FILTERS];

    /* Shared UI telemetry */
    mutable std::mutex    m_telemetryMutex;
    KupferVisualTelemetry m_telemetry;
};

#endif /* KUPFER_DSP_H */
