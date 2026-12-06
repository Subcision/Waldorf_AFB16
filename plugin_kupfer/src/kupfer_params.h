/*
 * kupfer_params.h - Parameter Definitions, Routing Matrix, Presets & Shared UI Telemetry
 *                   for Waldorf AFB16 "KUPFER" (16-Channel Analog Matrix / Resonator / Granular / FM)
 */

#ifndef KUPFER_PARAMS_H
#define KUPFER_PARAMS_H

#include <stdint.h>
#include <atomic>

#define KUPFER_NUM_FILTERS          16
#define KUPFER_MATRIX_SRCS          20  /* 0:InL, 1:InR, 2:Exciter, 3:Granular/FM, 4..19:Filter 1..16 Out */
#define KUPFER_MATRIX_DSTS          18  /* 0..15:Filter 1..16 In, 16:Master Out L, 17:Master Out R */
#define KUPFER_SCOPE_SAMPLES        512
#define KUPFER_GRAIN_BUF_SECONDS    4
#define KUPFER_MAX_SAMPLE_RATE      192000

/* Primary 16-Filter Architecture Modes */
enum KupferEngineMode {
    ENGINE_PARALLEL_RESONATOR = 0,  /* 16-Band Parallel Spectral / Harmonic / Formant Resonator */
    ENGINE_POLY16_SYNTH       = 1,  /* 16-Voice MIDI Polyphonic Tuned Analog Filter Synth */
    ENGINE_SERIES_CASCADE     = 2,  /* Multi-Pole Series Cascade (2x8 48dB, 4x4 96dB, 1x16 384dB!) */
    ENGINE_GRANULAR_CLOUD     = 3,  /* 16-Channel Per-Grain Analog Filter & Overdrive Cloud */
    ENGINE_HYBRID_FM_8X8      = 4,  /* 8 Analog Self-Osc VCOs -> Thru-Zero FM -> 8 Analog Filters */
    ENGINE_DIFF_SVF_MORPH     = 5,  /* Differential Analog LP / BP / HP / Notch Morph (Dry - LP) */
    ENGINE_FEEDBACK_COMB_NET  = 6,  /* 16-Tap Tuned Analog Feedback Delay / Karplus Matrix */
    ENGINE_FREE_PIN_MATRIX    = 7,  /* Arbitrary 20x18 Attenuverter / Phase-Invert Pin Matrix */
    ENGINE_MODE_COUNT         = 8
};

/* Tuned Resonance Pitch / Harmonic Quantization Modes */
enum KupferScaleMode {
    SCALE_FREE_UNQUANTIZED    = 0,  /* Continuous exponential spread */
    SCALE_12TET_CHROMATIC     = 1,  /* Exact 12-TET semitones */
    SCALE_HARMONIC_SERIES     = 2,  /* Natural overtone series: 1f, 2f, 3f .. 16f */
    SCALE_ODD_HARMONICS       = 3,  /* Clarinet/Hollow overtones: 1f, 3f, 5f .. 31f */
    SCALE_MAJ9_CHORD          = 4,  /* Lush Major 9th / Lydian voicing across 16 filters */
    SCALE_MIN11_CHORD         = 5,  /* Deep Minor 11th voicing across 16 filters */
    SCALE_FIFTHS_STACK        = 6,  /* Stacked pure 3:2 fifths & octaves */
    SCALE_JUST_INTONATION     = 7,  /* 5-limit Ptolemaic Just Intonation */
    SCALE_VOWEL_FORMANTS      = 8,  /* Morphable Vocal Formant clusters (A / E / I / O / U) */
    SCALE_BOHLEN_PIERCE       = 9,  /* 13-step tritave (3:1) macro-harmonic scale */
    SCALE_MODE_COUNT          = 10
};

/* Internal Exciter / Oscillator Source (allows playing KUPFER with zero audio input!) */
enum KupferExciterType {
    EXCITER_OFF               = 0,
    EXCITER_PPG_WAVETABLE     = 1,  /* Scanning 8-wave PPG-tribute harmonic wavetable */
    EXCITER_SAW_PULSE_SUB     = 2,  /* Rich analog-style Saw + Pulse + Sub */
    EXCITER_PINK_DUST_IMPULSE = 3,  /* Pink noise + stochastic modal pinging impulses */
    EXCITER_CHORD_DRONE       = 4,  /* Lush 6-oscillator detuned shimmer drone */
    EXCITER_TYPE_COUNT        = 5
};

/* Automatable VST3 / VST2 Parameter IDs (Normalized 0.0 .. 1.0 at host boundary) */
enum KupferParamId {
    PARAM_ENGINE_MODE         = 0,  /* KupferEngineMode (0..7) */
    PARAM_HARDWARE_MODE       = 1,  /* 0: Auto Hardware AFB16, 1: Force ZDF Analog Twin (A/B Compare) */
    PARAM_MASTER_CUTOFF       = 2,  /* Global Cutoff / Root Pitch (MIDI 16 .. 124 / 20 Hz .. 18 kHz) */
    PARAM_SPREAD_INTERVAL     = 3,  /* Per-filter frequency spread / formant morph (-1.0 .. +1.0) */
    PARAM_MASTER_RESONANCE    = 4,  /* Global Resonance (0.0 .. 1.0; >0.82 self-oscillates!) */
    PARAM_MASTER_DRIVE        = 5,  /* Global Analog VCA Overdrive (0.0 .. 1.0 -> 0 .. +54 dB) */
    PARAM_FILTER_SLOPE        = 6,  /* 0: All 24dB, 0.5: Alternating 24/12dB, 1.0: All 12dB */
    PARAM_CUTOFF_GLIDE        = 7,  /* Analog CV Slew / Portamento (0.0 .. 0.98) */

    /* Tuned Resonance & Differential SVF Morph */
    PARAM_SCALE_MODE          = 8,  /* KupferScaleMode (0..9) */
    PARAM_ROOT_NOTE           = 9,  /* Root pitch class C..B + Fine Tune */
    PARAM_KEYTRACK_AMOUNT     = 10, /* MIDI Note Keytracking (0% .. 100%) */
    PARAM_SVF_MORPH           = 11, /* Continuous LP -> BP -> HP -> Notch differential morph */

    /* Granular Cloud Engine */
    PARAM_GRAIN_DENSITY       = 12, /* Grain spawn rate (1 .. 80 grains/sec across 16 filters) */
    PARAM_GRAIN_SIZE          = 13, /* Grain duration (5 ms .. 450 ms) */
    PARAM_GRAIN_PITCH         = 14, /* Grain playback transposition (-24 .. +24 semitones) */
    PARAM_GRAIN_POSITION      = 15, /* Scrub position in 4-sec capture buffer (0.0 .. 1.0) */
    PARAM_GRAIN_SPRAY         = 16, /* Random time/cutoff/pan scatter (0.0 .. 1.0) */
    PARAM_GRAIN_FREEZE        = 17, /* 0: Live Rolling Capture, 1: Frozen Audio Cloud */

    /* Hybrid Audio-Rate & CV FM Engine */
    PARAM_FM_AMOUNT           = 18, /* Thru-Zero Audio FM + 1kHz Cutoff CV FM depth */
    PARAM_FM_RATIO            = 19, /* Modulator:Carrier harmonic ratio (0.25x .. 8.0x) */
    PARAM_FM_FEEDBACK         = 20, /* Cross-filter feedback / comb regeneration (-1.0 .. +1.0) */

    /* Internal Exciter + LFO / Envelope Modulation */
    PARAM_EXCITER_TYPE        = 21, /* KupferExciterType (0..4) */
    PARAM_EXCITER_LEVEL       = 22, /* Internal synth/exciter mix level */
    PARAM_MOD_LFO_RATE        = 23, /* Poly-phase 16-channel LFO swirl rate (0.02 .. 25 Hz) */
    PARAM_MOD_LFO_DEPTH       = 24, /* Poly-phase LFO -> Cutoff swirl depth */
    PARAM_ENV_ATTACK          = 25, /* MIDI / Transient Envelope Attack */
    PARAM_ENV_DECAY           = 26, /* MIDI / Transient Envelope Decay/Release */
    PARAM_ENV_AMOUNT          = 27, /* Envelope -> Cutoff modulation depth (-1.0 .. +1.0) */

    /* Output Stage */
    PARAM_STEREO_WIDTH        = 28, /* 16-Channel stereo pan spread (Mono .. Ultra-Wide) */
    PARAM_DRY_WET             = 29, /* Latency-compensated Dry/Wet mix (0% .. 100%) */
    PARAM_OUTPUT_GAIN         = 30, /* Final master trim (-24 .. +12 dB) */
    PARAM_LOCK_FILTERS        = 31, /* 0: Priority 13 (Stealable), 1: Priority 15 (Locked exclusive) */

    /* Per-Channel Trim Offsets for Channels 1..16 (Cutoff Offset -1..+1 = -24..+24 st) */
    PARAM_CH1_OFFSET          = 32, /* 32 .. 47: Ch 1..16 Cutoff Semitone Trim */
    PARAM_CH1_LEVEL           = 48, /* 48 .. 63: Ch 1..16 Output Level & Phase (-1.0 .. +1.0) */

    PARAM_COUNT               = 64
};

/* Pin states in the 20x18 Free Routing Matrix (clickable directly in the UI!) */
enum KupferPinState : int8_t {
    PIN_OFF     = 0,
    PIN_HALF    = 1,    /* +0.50 (+-6 dB) */
    PIN_FULL    = 2,    /* +1.00 (0 dB) */
    PIN_INVERT  = -1    /* -1.00 (180 deg phase invert — creates analog HP/BP/Notch!) */
};

/* Real-time lock-free UI telemetry snapshot updated by Audio Thread at ~60 Hz */
struct KupferVisualTelemetry {
    int32_t  hardwareConnected;                     /* 1 = Real AFB16 USB streaming, 0 = ZDF Twin */
    int32_t  activeHwFilters;                       /* Count of allocated real AFB16 channels (0..16) */
    int32_t  pdcLatencySamples;                     /* Current reported PDC latency */
    uint32_t ledMask;                               /* 16-bit hardware activity LED mask */
    float    chCutoffHz[KUPFER_NUM_FILTERS];        /* Live instantaneous cutoff Hz of Ch 1..16 */
    float    chResonance[KUPFER_NUM_FILTERS];       /* Live resonance 0..1 of Ch 1..16 */
    float    chDrive[KUPFER_NUM_FILTERS];           /* Live drive 0..1 of Ch 1..16 */
    float    chPeakIn[KUPFER_NUM_FILTERS];          /* Input peak meter 0..1 */
    float    chPeakOut[KUPFER_NUM_FILTERS];         /* Post-filter/VCA peak meter 0..1 */
    int32_t  chSlope12dB[KUPFER_NUM_FILTERS];       /* 0 = 24dB, 1 = 12dB */
    int32_t  chActiveGrain[KUPFER_NUM_FILTERS];     /* 1 = grain currently firing on channel */
    float    chGrainPos[KUPFER_NUM_FILTERS];        /* Normalized 0..1 position in grain buffer */
    float    scopeL[KUPFER_SCOPE_SAMPLES];          /* Stereo output oscilloscope L */
    float    scopeR[KUPFER_SCOPE_SAMPLES];          /* Stereo output oscilloscope R */
    float    grainWaveform[KUPFER_SCOPE_SAMPLES];   /* Downsampled 4-sec capture waveform overview */
    uint32_t scopeWriteIdx;
};

struct KupferPreset {
    const char *name;
    const char *category;
    float       values[32]; /* Base 32 parameters */
};

const KupferPreset * Kupfer_GetPresets(int *outCount);
const char * Kupfer_GetParamName(int paramId);
void Kupfer_FormatParamDisplay(int paramId, float normVal, char *buf, int bufLen);

#endif /* KUPFER_PARAMS_H */
