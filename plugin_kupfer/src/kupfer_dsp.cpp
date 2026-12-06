/*
 * kupfer_dsp.cpp - Implementation of the 16-Channel Waldorf AFB16 "KUPFER" Hybrid Engine
 */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "kupfer_dsp.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * Parameter Metadata & 16 Showcase Factory Presets
 * ============================================================================ */

static const char * const s_engineNames[ENGINE_MODE_COUNT] = {
    "1. Parallel 16 Spectral Bank",
    "2. Poly-16 MIDI Analog Synth",
    "3. Series Multi-Pole Cascade",
    "4. 16-Ch Granular Filter Cloud",
    "5. Hybrid 8x8 Analog Thru-Zero FM",
    "6. Diff SVF Morph (LP/BP/HP/Notch)",
    "7. 16-Tap Dub Feedback Comb Net",
    "8. Free 20x18 Modular Pin Matrix"
};

static const char * const s_scaleNames[SCALE_MODE_COUNT] = {
    "Free Spread",
    "12-TET Chromatic",
    "Harmonic (1f..16f)",
    "Odd Harmonics",
    "Major 9th Voicing",
    "Minor 11th Voicing",
    "Fifths & Octaves",
    "Just Intonation",
    "Vowel Formants",
    "Bohlen-Pierce"
};

static const char * const s_exciterNames[EXCITER_TYPE_COUNT] = {
    "External Input Only",
    "PPG Wavetable Scan",
    "Analog Saw+Sub",
    "Pink Dust & Pings",
    "6-Osc Shimmer Drone"
};

/* 16 Curated Factory Presets demonstrating every hardware + hybrid capability */
static const KupferPreset s_presets[16] = {
    /* 0: Harmonic Spectral Bank */
    { "01. Harmonic Overtone Cathedral", "Resonators", {
        0.0f/7.0f, 0.0f, 0.34f, 0.68f, 0.81f, 0.22f, 0.0f, 0.25f,
        2.0f/9.0f, 0.0f, 1.0f, 0.0f,  0.35f, 0.30f, 0.50f, 0.50f, 0.20f, 0.0f,
        0.08f, 0.25f, 0.18f,  3.0f/4.0f, 0.42f, 0.18f, 0.22f, 0.05f, 0.45f, 0.20f,
        0.90f, 0.88f, 0.68f, 0.0f } },

    /* 1: 16-Channel Per-Grain Analog Cloud */
    { "02. Kupfer Granular Filter Nebula", "Granular", {
        3.0f/7.0f, 0.0f, 0.48f, 0.72f, 0.77f, 0.32f, 0.5f, 0.18f,
        4.0f/9.0f, 0.0f, 1.0f, 0.25f,  0.58f, 0.42f, 0.50f, 0.35f, 0.65f, 0.0f,
        0.10f, 0.50f, 0.30f,  4.0f/4.0f, 0.50f, 0.14f, 0.30f, 0.15f, 0.60f, 0.25f,
        1.00f, 0.92f, 0.70f, 0.0f } },

    /* 2: 8x8 Analog Self-Oscillator -> Thru-Zero FM */
    { "03. Stenzel 8x8 Analog Self-Osc FM", "FM & Cross-Mod", {
        4.0f/7.0f, 0.0f, 0.42f, 0.56f, 0.92f, 0.40f, 0.0f, 0.12f,
        1.0f/9.0f, 0.0f, 1.0f, 0.0f,  0.30f, 0.25f, 0.50f, 0.50f, 0.15f, 0.0f,
        0.64f, 0.38f, 0.42f,  1.0f/4.0f, 0.45f, 0.12f, 0.18f, 0.02f, 0.50f, 0.35f,
        0.85f, 1.00f, 0.66f, 0.0f } },

    /* 3: Poly-16 MIDI Analog Filter Synth (Pure Self-Oscillation Sine/VCA Brass) */
    { "04. Poly-16 Pure Self-Oscillators", "Poly Synth", {
        1.0f/7.0f, 0.0f, 0.50f, 0.50f, 0.96f, 0.28f, 0.0f, 0.08f,
        1.0f/9.0f, 0.0f, 1.0f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.05f, 0.25f, 0.0f,   0.0f/4.0f, 0.05f, 0.10f, 0.06f, 0.03f, 0.55f, 0.00f,
        0.75f, 1.00f, 0.65f, 1.0f } },

    /* 4: PPG Red Homage Poly Wavetable + 24dB AFB Filters */
    { "05. PPG Wave 2.3 Meets 16x AFB", "Poly Synth", {
        1.0f/7.0f, 0.0f, 0.46f, 0.52f, 0.62f, 0.35f, 0.0f, 0.10f,
        1.0f/9.0f, 0.0f, 0.85f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.14f, 0.50f, 0.12f,  1.0f/4.0f, 0.65f, 0.16f, 0.20f, 0.02f, 0.48f, 0.72f,
        0.80f, 1.00f, 0.68f, 0.0f } },

    /* 5: 96 dB/oct Quad-Series Analog Cascade (+216 dB VCA Meltdown) */
    { "06. 96dB Quad Cascade Messing Melt", "Series & Drive", {
        2.0f/7.0f, 0.0f, 0.54f, 0.58f, 0.66f, 0.68f, 0.0f, 0.20f,
        0.0f/9.0f, 0.0f, 0.50f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.18f, 0.25f, 0.35f,  2.0f/4.0f, 0.55f, 0.20f, 0.28f, 0.01f, 0.38f, 0.65f,
        0.70f, 0.95f, 0.60f, 0.0f } },

    /* 6: Morphing Vocal Formant Choir */
    { "07. 16-Pole Talking Vowel Choir", "Resonators", {
        0.0f/7.0f, 0.0f, 0.45f, 0.62f, 0.84f, 0.30f, 0.5f, 0.30f,
        8.0f/9.0f, 0.0f, 0.75f, 0.35f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.06f, 0.25f, 0.20f,  4.0f/4.0f, 0.55f, 0.22f, 0.55f, 0.10f, 0.50f, 0.30f,
        0.92f, 0.95f, 0.68f, 0.0f } },

    /* 7: Differential Analog LP -> BP -> HP -> Notch Morph */
    { "08. True Differential Analog HP/BP", "SVF Morph", {
        5.0f/7.0f, 0.0f, 0.52f, 0.60f, 0.74f, 0.26f, 0.0f, 0.16f,
        0.0f/9.0f, 0.0f, 0.60f, 0.66f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.12f, 0.50f, 0.24f,  2.0f/4.0f, 0.52f, 0.26f, 0.46f, 0.02f, 0.42f, 0.55f,
        0.88f, 1.00f, 0.68f, 0.0f } },

    /* 8: 16-Tap Tuned Dub/Karplus Feedback Matrix */
    { "09. 16-Tap Analog Dub Delay Matrix", "Feedback Net", {
        6.0f/7.0f, 0.0f, 0.44f, 0.70f, 0.72f, 0.36f, 0.5f, 0.35f,
        5.0f/9.0f, 0.25f, 1.0f, 0.30f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.08f, 0.33f, 0.78f,  3.0f/4.0f, 0.48f, 0.11f, 0.25f, 0.01f, 0.35f, 0.45f,
        1.00f, 0.80f, 0.68f, 0.0f } },

    /* 9: Frozen Octave Shimmer Grain Resonator */
    { "10. Octave+12 Granular Ice Crystals", "Granular", {
        3.0f/7.0f, 0.0f, 0.58f, 0.76f, 0.83f, 0.18f, 1.0f, 0.14f,
        6.0f/9.0f, 0.0f, 1.0f, 0.40f,  0.75f, 0.28f, 0.75f, 0.50f, 0.80f, 0.0f,
        0.15f, 0.50f, 0.38f,  1.0f/4.0f, 0.46f, 0.19f, 0.32f, 0.08f, 0.65f, 0.30f,
        1.00f, 0.90f, 0.68f, 0.0f } },

    /* 10: Minor 11th Modal Drum Pinger */
    { "11. Minor 11th Modal Percussion Bank", "Resonators", {
        0.0f/7.0f, 0.0f, 0.40f, 0.65f, 0.86f, 0.34f, 0.0f, 0.05f,
        5.0f/9.0f, 0.18f, 1.0f, 0.20f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.05f, 0.25f, 0.25f,  3.0f/4.0f, 0.62f, 0.08f, 0.12f, 0.00f, 0.30f, 0.58f,
        0.95f, 0.92f, 0.70f, 0.0f } },

    /* 11: Bohlen-Pierce Alien Macro-Harmonic FM */
    { "12. Bohlen-Pierce Tritave Cross-FM", "FM & Cross-Mod", {
        4.0f/7.0f, 0.0f, 0.38f, 0.74f, 0.90f, 0.48f, 0.5f, 0.15f,
        9.0f/9.0f, 0.0f, 1.0f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.78f, 0.63f, 0.54f,  1.0f/4.0f, 0.40f, 0.24f, 0.35f, 0.03f, 0.55f, 0.40f,
        0.95f, 1.00f, 0.64f, 0.0f } },

    /* 12: 20x18 Pin Matrix Cross-Coupled Chaos Web */
    { "13. 20x18 Modular Cross-Feedback Web", "Pin Matrix", {
        7.0f/7.0f, 0.0f, 0.47f, 0.66f, 0.79f, 0.44f, 0.5f, 0.22f,
        7.0f/9.0f, 0.0f, 1.0f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.30f, 0.50f, 0.62f,  3.0f/4.0f, 0.48f, 0.17f, 0.40f, 0.02f, 0.48f, 0.50f,
        0.95f, 0.90f, 0.66f, 0.0f } },

    /* 13: Odd-Harmonic Clarinet / Hollow Tube Resonator */
    { "14. Odd-Harmonic Hollow Tube Bank", "Resonators", {
        0.0f/7.0f, 0.0f, 0.31f, 0.64f, 0.84f, 0.29f, 1.0f, 0.20f,
        3.0f/9.0f, 0.0f, 1.0f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.12f, 0.50f, 0.22f,  2.0f/4.0f, 0.45f, 0.15f, 0.20f, 0.04f, 0.52f, 0.40f,
        0.85f, 0.90f, 0.68f, 0.0f } },

    /* 14: Sub-Octave Brutal Analog Bus Saturator */
    { "15. Stereo Analog Bus Warmth & Grit", "Series & Drive", {
        5.0f/7.0f, 0.0f, 0.76f, 0.52f, 0.32f, 0.56f, 0.0f, 0.25f,
        0.0f/9.0f, 0.0f, 0.0f, 0.12f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.00f, 0.25f, 0.10f,  0.0f/4.0f, 0.00f, 0.06f, 0.08f, 0.01f, 0.28f, 0.30f,
        0.65f, 0.85f, 0.68f, 1.0f } },

    /* 15: 384 dB/oct 16-Filter Series Hyper-Slope Phaser */
    { "16. 16-Filter 384dB Dispersion Line", "Series & Drive", {
        2.0f/7.0f, 0.0f, 0.64f, 0.46f, 0.52f, 0.24f, 1.0f, 0.28f,
        0.0f/9.0f, 0.0f, 0.50f, 0.0f,  0.25f, 0.25f, 0.50f, 0.50f, 0.10f, 0.0f,
        0.08f, 0.25f, 0.45f,  4.0f/4.0f, 0.52f, 0.28f, 0.50f, 0.05f, 0.50f, 0.40f,
        0.80f, 0.75f, 0.68f, 0.0f } }
};

const KupferPreset * Kupfer_GetPresets(int *outCount)
{
    if (outCount) *outCount = 16;
    return s_presets;
}

const char * Kupfer_GetParamName(int paramId)
{
    static char s_chName[32][24];
    switch (paramId) {
        case PARAM_ENGINE_MODE:      return "Engine Architecture";
        case PARAM_HARDWARE_MODE:    return "AFB16 / Twin Mode";
        case PARAM_MASTER_CUTOFF:    return "Master Cutoff";
        case PARAM_SPREAD_INTERVAL:  return "Spread / Morph";
        case PARAM_MASTER_RESONANCE: return "Resonance";
        case PARAM_MASTER_DRIVE:     return "VCA Drive (+54dB)";
        case PARAM_FILTER_SLOPE:     return "Slope (24/12 dB)";
        case PARAM_CUTOFF_GLIDE:     return "CV Glide";
        case PARAM_SCALE_MODE:       return "Tuning Scale";
        case PARAM_ROOT_NOTE:        return "Root Note";
        case PARAM_KEYTRACK_AMOUNT:  return "MIDI Keytrack";
        case PARAM_SVF_MORPH:        return "LP-BP-HP-Notch";
        case PARAM_GRAIN_DENSITY:    return "Grain Density";
        case PARAM_GRAIN_SIZE:       return "Grain Size";
        case PARAM_GRAIN_PITCH:      return "Grain Pitch";
        case PARAM_GRAIN_POSITION:   return "Buffer Scrub";
        case PARAM_GRAIN_SPRAY:      return "Grain Spray";
        case PARAM_GRAIN_FREEZE:     return "Freeze Cloud";
        case PARAM_FM_AMOUNT:        return "Hybrid FM Depth";
        case PARAM_FM_RATIO:         return "FM Ratio";
        case PARAM_FM_FEEDBACK:      return "Matrix Feedback";
        case PARAM_EXCITER_TYPE:     return "Internal Exciter";
        case PARAM_EXCITER_LEVEL:    return "Exciter Level";
        case PARAM_MOD_LFO_RATE:     return "Swirl LFO Rate";
        case PARAM_MOD_LFO_DEPTH:    return "Swirl LFO Depth";
        case PARAM_ENV_ATTACK:       return "Env Attack";
        case PARAM_ENV_DECAY:        return "Env Decay";
        case PARAM_ENV_AMOUNT:       return "Env -> Cutoff";
        case PARAM_STEREO_WIDTH:     return "Stereo Pan Spread";
        case PARAM_DRY_WET:          return "Dry / Wet Mix";
        case PARAM_OUTPUT_GAIN:      return "Output Gain";
        case PARAM_LOCK_FILTERS:     return "Lock 16 Filters";
        default: break;
    }
    if (paramId >= PARAM_CH1_OFFSET && paramId < PARAM_CH1_OFFSET + 16) {
        int ch = paramId - PARAM_CH1_OFFSET;
        snprintf(s_chName[ch], sizeof(s_chName[ch]), "Ch %02d Tune", ch + 1);
        return s_chName[ch];
    }
    if (paramId >= PARAM_CH1_LEVEL && paramId < PARAM_CH1_LEVEL + 16) {
        int ch = paramId - PARAM_CH1_LEVEL;
        snprintf(s_chName[16 + ch], sizeof(s_chName[16 + ch]), "Ch %02d Mix", ch + 1);
        return s_chName[16 + ch];
    }
    return "Parameter";
}

void Kupfer_FormatParamDisplay(int paramId, float normVal, char *buf, int bufLen)
{
    static const char * const s_noteNames[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    if (!buf || bufLen <= 0) return;

    switch (paramId) {
        case PARAM_ENGINE_MODE: {
            int m = std::clamp((int)std::round(normVal * (ENGINE_MODE_COUNT - 1)), 0, ENGINE_MODE_COUNT - 1);
            snprintf(buf, bufLen, "%s", s_engineNames[m]);
            return;
        }
        case PARAM_HARDWARE_MODE:
            snprintf(buf, bufLen, "%s", (normVal >= 0.5f) ? "ZDF Analog Twin" : "Auto AFB16 HW");
            return;
        case PARAM_MASTER_CUTOFF: {
            float midi = 16.0f + normVal * 108.0f;
            float hz   = 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
            int n      = std::clamp((int)std::round(midi), 0, 127);
            if (hz >= 1000.0f)
                snprintf(buf, bufLen, "%.2f kHz (%s%d)", hz * 0.001f, s_noteNames[n % 12], (n / 12) - 1);
            else
                snprintf(buf, bufLen, "%.1f Hz (%s%d)", hz, s_noteNames[n % 12], (n / 12) - 1);
            return;
        }
        case PARAM_SPREAD_INTERVAL:
            snprintf(buf, bufLen, "%+.1f st", (normVal - 0.5f) * 48.0f);
            return;
        case PARAM_MASTER_RESONANCE:
            snprintf(buf, bufLen, "%.0f%%%s", normVal * 100.0f, (normVal >= 0.82f) ? " [SELF-OSC]" : "");
            return;
        case PARAM_MASTER_DRIVE:
            snprintf(buf, bufLen, "+%.1f dB", normVal * 54.0f);
            return;
        case PARAM_FILTER_SLOPE:
            if (normVal < 0.33f)      snprintf(buf, bufLen, "24 dB/oct (4-Pole)");
            else if (normVal < 0.67f) snprintf(buf, bufLen, "Alt 24/12 dB");
            else                      snprintf(buf, bufLen, "12 dB/oct (2-Pole)");
            return;
        case PARAM_SCALE_MODE: {
            int s = std::clamp((int)std::round(normVal * (SCALE_MODE_COUNT - 1)), 0, SCALE_MODE_COUNT - 1);
            snprintf(buf, bufLen, "%s", s_scaleNames[s]);
            return;
        }
        case PARAM_ROOT_NOTE: {
            int r = std::clamp((int)std::round(normVal * 11.0f), 0, 11);
            snprintf(buf, bufLen, "%s", s_noteNames[r]);
            return;
        }
        case PARAM_SVF_MORPH:
            if (normVal < 0.25f)      snprintf(buf, bufLen, "LP->BP (%.0f%%)", normVal * 400.0f);
            else if (normVal < 0.55f) snprintf(buf, bufLen, "Bandpass");
            else if (normVal < 0.80f) snprintf(buf, bufLen, "Highpass");
            else                      snprintf(buf, bufLen, "Analog Notch");
            return;
        case PARAM_GRAIN_DENSITY:
            snprintf(buf, bufLen, "%.1f gr/s", 1.0f + normVal * normVal * 79.0f);
            return;
        case PARAM_GRAIN_SIZE:
            snprintf(buf, bufLen, "%.0f ms", 5.0f + normVal * normVal * 445.0f);
            return;
        case PARAM_GRAIN_PITCH:
            snprintf(buf, bufLen, "%+.1f st", (normVal - 0.5f) * 48.0f);
            return;
        case PARAM_GRAIN_FREEZE:
            snprintf(buf, bufLen, "%s", (normVal >= 0.5f) ? "FROZEN" : "Live Capture");
            return;
        case PARAM_FM_RATIO: {
            float ratio = 0.25f * std::pow(32.0f, normVal);
            snprintf(buf, bufLen, "%.2f : 1", ratio);
            return;
        }
        case PARAM_EXCITER_TYPE: {
            int e = std::clamp((int)std::round(normVal * (EXCITER_TYPE_COUNT - 1)), 0, EXCITER_TYPE_COUNT - 1);
            snprintf(buf, bufLen, "%s", s_exciterNames[e]);
            return;
        }
        case PARAM_MOD_LFO_RATE:
            snprintf(buf, bufLen, "%.2f Hz", 0.02f * std::pow(1000.0f, normVal));
            return;
        case PARAM_OUTPUT_GAIN:
            snprintf(buf, bufLen, "%+.1f dB", -24.0f + normVal * 36.0f);
            return;
        default:
            break;
    }

    if (paramId >= PARAM_CH1_OFFSET && paramId < PARAM_CH1_OFFSET + 16) {
        snprintf(buf, bufLen, "%+.1f st", (normVal - 0.5f) * 48.0f);
        return;
    }
    if (paramId >= PARAM_CH1_LEVEL && paramId < PARAM_CH1_LEVEL + 16) {
        snprintf(buf, bufLen, "%+.0f%%", (normVal - 0.5f) * 200.0f);
        return;
    }
    snprintf(buf, bufLen, "%.0f%%", normVal * 100.0f);
}

/* ============================================================================
 * 2x-Oversampled ZDF TPT Ladder / 2-Pole Self-Oscillating Filter + +54 dB VCA
 * ============================================================================ */

static inline double fast_tanh(double x)
{
    if (x >  4.5) return  1.0;
    if (x < -4.5) return -1.0;
    double x2 = x * x;
    return x * (27.0 + x2) / (27.0 + 9.0 * x2);
}

void KupferZdfChannel::reset()
{
    s[0] = s[1] = s[2] = s[3] = 0.0;
    dcX1 = dcY1 = 0.0;
}

void KupferZdfChannel::processBlock(
    const float *in,
    float       *out,
    int          nFrames,
    double       sampleRate,
    float        targetPitch,
    float        resonance,
    float        drive,
    float        glideCoeff,
    bool         slope12dB)
{
    const double osRate = sampleRate * 2.0;
    const float  perSampleGlide = 1.0f - std::pow(1.0f - std::clamp(glideCoeff, 0.005f, 0.999f),
                                                  1000.0f / (float)sampleRate);

    /* Waldorf quartic +54 dB VCA curve: 0 dB at drive=0, +54 dB (~500x) at drive=1 */
    const double d2      = (double)drive * (double)drive;
    const double vcaGain = 1.0 + (d2 * d2) * 320.0;
    const double vcaComp = 1.0 / (1.0 + drive * 1.35);

    /* Feedback k: enters pure analog sine self-oscillation at resonance >= 0.82 */
    const double k4 = (resonance < 0.82f)
                        ? ((double)resonance / 0.82) * 3.92
                        : (3.92 + ((double)(resonance - 0.82f) / 0.18) * 0.90);
    const double damp2 = (resonance < 0.82f)
                        ? (2.0 * (1.0 - (double)resonance * 1.15))
                        : (-0.06 * ((double)(resonance - 0.82f) / 0.18));

    for (int i = 0; i < nFrames; ++i) {
        curPitch += (targetPitch - curPitch) * perSampleGlide;
        double fc = 440.0 * std::pow(2.0, ((double)curPitch - 69.0) * (1.0 / 12.0));
        if (fc < 10.0) fc = 10.0;
        if (fc > sampleRate * 0.455) fc = sampleRate * 0.455;

        double g  = std::tan(M_PI * fc / osRate);
        double x  = (double)in[i] + 1.0e-6; /* Tiny thermal noise floor seeds self-oscillation */
        double y  = 0.0;

        /* 2x oversampling step for crisp high-frequency self-oscillation & VCA harmonics */
        for (int os = 0; os < 2; ++os) {
            if (!slope12dB) {
                /* 4-Pole 24 dB/oct TPT Zero-Delay Feedback Transistor/OTA Ladder */
                double G  = g / (1.0 + g);
                double G2 = G * G;
                double G3 = G2 * G;
                double G4 = G2 * G2;
                double inv1pG = 1.0 / (1.0 + g);
                double S  = G3 * (s[0] * inv1pG) + G2 * (s[1] * inv1pG)
                          + G  * (s[2] * inv1pG) +       (s[3] * inv1pG);
                double u  = (x - k4 * fast_tanh(S)) / (1.0 + k4 * G4);

                double v0 = G * (u  - s[0]); double y0 = v0 + s[0]; s[0] = y0 + v0;
                double v1 = G * (y0 - s[1]); double y1 = v1 + s[1]; s[1] = y1 + v1;
                double v2 = G * (y1 - s[2]); double y2 = v2 + s[2]; s[2] = y2 + v2;
                double v3 = G * (y2 - s[3]); double y3 = v3 + s[3]; s[3] = y3 + v3;
                y = y3;
            } else {
                /* 2-Pole 12 dB/oct TPT State-Variable / Sallen-Key Lowpass with soft-clipping BP */
                double R     = 0.5 * damp2;
                double denom = 1.0 / (1.0 + 2.0 * R * g + g * g);
                double bpLin = (g * (x - s[1]) + s[0]) * denom;
                double bp    = fast_tanh(bpLin * 0.85) * (1.0 / 0.85);
                double v1    = bp - s[0];
                s[0] = bp + v1;
                double v2    = g * bp;
                double lp    = v2 + s[1];
                s[1] = lp + v2;
                y = lp;
            }
        }

        /* Post-filter Analog Overdrive VCA (asymmetric warm even+odd harmonic saturation) */
        if (drive > 0.002f) {
            double driven = y * vcaGain;
            double asym   = driven + 0.12 * driven * std::fabs(driven) / (1.0 + std::fabs(driven));
            y = fast_tanh(asym) * vcaComp;
            /* 10 Hz DC blocker */
            double dcOut = y - dcX1 + 0.9985 * dcY1;
            dcX1 = y;
            dcY1 = dcOut;
            y = dcOut;
        }

        out[i] = (float)y;
    }
}

/* ============================================================================
 * Delay Line Helpers
 * ============================================================================ */

void KupferDelayLine::resize(size_t maxSamples)
{
    buf.assign(maxSamples, 0.0f);
    writePos = 0;
}

void KupferDelayLine::clear()
{
    std::fill(buf.begin(), buf.end(), 0.0f);
    writePos = 0;
}

/* ============================================================================
 * KupferDspEngine Implementation
 * ============================================================================ */

KupferDspEngine::KupferDspEngine()
{
    for (int i = 0; i < KUPFER_NUM_FILTERS; ++i) {
        m_afbFilters[i]     = AFB_ERR_INVALID_FILTER;
        m_prevFilterOut[i]  = 0.0f;
        m_fmCarrierPhase[i] = 0.0;
    }
    for (int i = 0; i < 6; ++i) m_globalOscPhase[i] = (double)i * 0.17;
    memset(&m_telemetry, 0, sizeof(m_telemetry));

    /* Initialize neutral per-channel trims (0.5 = 0 st / +100% level) */
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        m_params[PARAM_CH1_OFFSET + ch].store(0.5f, std::memory_order_relaxed);
        m_params[PARAM_CH1_LEVEL  + ch].store(1.0f, std::memory_order_relaxed);
    }
    loadPreset(0);
    prepare(48000.0, 1024);
}

KupferDspEngine::~KupferDspEngine()
{
    releaseHardware();
}

void KupferDspEngine::releaseHardware()
{
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        if (m_afbFilters[ch] >= 0) {
            AFBFreeFilter(m_afbFilters[ch]);
            m_afbFilters[ch] = AFB_ERR_INVALID_FILTER;
        }
    }
    if (m_afbClient >= 0) {
        AFBLogOut(m_afbClient);
        m_afbClient = AFB_ERR_INVALID_CLIENT;
    }
}

void KupferDspEngine::prepare(double sampleRate, int maxBlockSize)
{
    m_sampleRate   = std::clamp(sampleRate, 8000.0, (double)KUPFER_MAX_SAMPLE_RATE);
    m_maxBlockSize = std::clamp(maxBlockSize, 16, 4096);

    size_t grainSamples = (size_t)(m_sampleRate * KUPFER_GRAIN_BUF_SECONDS) + 16;
    m_grainBufL.assign(grainSamples, 0.0f);
    m_grainBufR.assign(grainSamples, 0.0f);
    m_grainWritePos = 0;

    size_t delaySamples = (size_t)(m_sampleRate * 1.25) + 4096;
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        m_chInBuf[ch].assign((size_t)m_maxBlockSize, 0.0f);
        m_chOutBuf[ch].assign((size_t)m_maxBlockSize, 0.0f);
        m_chDelay[ch].resize(delaySamples);
        m_zdf[ch].reset();
    }
    m_dryDelayL.resize(delaySamples);
    m_dryDelayR.resize(delaySamples);

    if (m_afbClient >= 0) {
        AFBSetSampleRate(m_afbClient, m_sampleRate);
        AFBSetBlockSize(m_afbClient, m_maxBlockSize);
    }
}

void KupferDspEngine::resetState()
{
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        m_zdf[ch].reset();
        m_chDelay[ch].clear();
        m_prevFilterOut[ch] = 0.0f;
        m_grains[ch].active = false;
    }
    m_dryDelayL.clear();
    m_dryDelayR.clear();
}

void KupferDspEngine::setParamNormalized(int id, float normVal)
{
    if (id < 0 || id >= PARAM_COUNT) return;
    normVal = std::clamp(normVal, 0.0f, 1.0f);
    int prevMode = (int)std::round(m_params[PARAM_ENGINE_MODE].load() * (ENGINE_MODE_COUNT - 1));
    m_params[id].store(normVal, std::memory_order_relaxed);

    if (id == PARAM_ENGINE_MODE) {
        int newMode = (int)std::round(normVal * (ENGINE_MODE_COUNT - 1));
        if (newMode != prevMode) {
            loadDefaultMatrixForMode(newMode);
        }
    }
}

float KupferDspEngine::getParamNormalized(int id) const
{
    if (id < 0 || id >= PARAM_COUNT) return 0.0f;
    return m_params[id].load(std::memory_order_relaxed);
}

void KupferDspEngine::loadPreset(int presetIndex)
{
    int count = 0;
    const KupferPreset *list = Kupfer_GetPresets(&count);
    if (presetIndex < 0 || presetIndex >= count) return;

    for (int i = 0; i < 32; ++i) {
        m_params[i].store(list[presetIndex].values[i], std::memory_order_relaxed);
    }
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        m_params[PARAM_CH1_OFFSET + ch].store(0.5f, std::memory_order_relaxed);
        m_params[PARAM_CH1_LEVEL  + ch].store(1.0f, std::memory_order_relaxed);
    }
    int mode = (int)std::round(list[presetIndex].values[PARAM_ENGINE_MODE] * (ENGINE_MODE_COUNT - 1));
    loadDefaultMatrixForMode(mode);
}

KupferPinState KupferDspEngine::getMatrixPin(int src, int dst) const
{
    if (src < 0 || src >= KUPFER_MATRIX_SRCS || dst < 0 || dst >= KUPFER_MATRIX_DSTS) {
        return PIN_OFF;
    }
    return (KupferPinState)m_pinMatrix[src][dst].load(std::memory_order_relaxed);
}

void KupferDspEngine::setMatrixPin(int src, int dst, KupferPinState state)
{
    if (src < 0 || src >= KUPFER_MATRIX_SRCS || dst < 0 || dst >= KUPFER_MATRIX_DSTS) return;
    m_pinMatrix[src][dst].store((int8_t)state, std::memory_order_relaxed);
}

void KupferDspEngine::cycleMatrixPin(int src, int dst)
{
    KupferPinState cur = getMatrixPin(src, dst);
    KupferPinState next = PIN_OFF;
    switch (cur) {
        case PIN_OFF:    next = PIN_FULL;   break;
        case PIN_FULL:   next = PIN_HALF;   break;
        case PIN_HALF:   next = PIN_INVERT; break;
        case PIN_INVERT: next = PIN_OFF;    break;
    }
    setMatrixPin(src, dst, next);
}

void KupferDspEngine::loadDefaultMatrixForMode(int mode)
{
    for (int s = 0; s < KUPFER_MATRIX_SRCS; ++s) {
        for (int d = 0; d < KUPFER_MATRIX_DSTS; ++d) {
            m_pinMatrix[s][d].store((int8_t)PIN_OFF, std::memory_order_relaxed);
        }
    }

    if (mode == ENGINE_FREE_PIN_MATRIX) {
        /* Interesting cross-coupled stereo lattice:
         * Even filters fed by InL + Exciter, Odd filters fed by InR + Exciter,
         * with diagonal cross-feeds F1->F3 (half), F2->F4 (invert -> bandpass!), etc. */
        for (int ch = 0; ch < 16; ++ch) {
            m_pinMatrix[(ch & 1) ? 1 : 0][ch].store((int8_t)PIN_FULL);
            m_pinMatrix[2][ch].store((int8_t)PIN_HALF);
            if (ch + 2 < 16) {
                m_pinMatrix[4 + ch][ch + 2].store((int8_t)((ch & 2) ? PIN_INVERT : PIN_HALF));
            }
            m_pinMatrix[4 + ch][(ch & 1) ? 17 : 16].store((int8_t)PIN_FULL);
        }
    } else if (mode == ENGINE_SERIES_CASCADE) {
        /* Visual representation of 4x4 Quad Series Cascade */
        for (int g = 0; g < 4; ++g) {
            int base = g * 4;
            m_pinMatrix[g & 1][base].store((int8_t)PIN_FULL);
            m_pinMatrix[2][base].store((int8_t)PIN_FULL);
            m_pinMatrix[4 + base + 0][base + 1].store((int8_t)PIN_FULL);
            m_pinMatrix[4 + base + 1][base + 2].store((int8_t)PIN_FULL);
            m_pinMatrix[4 + base + 2][base + 3].store((int8_t)PIN_FULL);
            m_pinMatrix[4 + base + 3][(g & 1) ? 17 : 16].store((int8_t)PIN_FULL);
        }
    } else {
        /* Default parallel visual indicator */
        for (int ch = 0; ch < 16; ++ch) {
            m_pinMatrix[ch & 1][ch].store((int8_t)PIN_FULL);
            m_pinMatrix[2][ch].store((int8_t)PIN_FULL);
            m_pinMatrix[4 + ch][(ch & 1) ? 17 : 16].store((int8_t)PIN_FULL);
        }
    }
}

/* ============================================================================
 * MIDI Polyphony
 * ============================================================================ */

void KupferDspEngine::noteOn(int note, float velocity)
{
    note = std::clamp(note, 0, 127);
    if (velocity <= 0.0f) {
        noteOff(note);
        return;
    }
    int chosen = -1;
    for (int i = 0; i < KUPFER_NUM_FILTERS; ++i) {
        if (!m_voices[i].gate) { chosen = i; break; }
    }
    if (chosen < 0) {
        uint32_t bestAge = 0xFFFFFFFFu;
        chosen = 0;
        for (int i = 0; i < KUPFER_NUM_FILTERS; ++i) {
            if (m_voices[i].age < bestAge) {
                bestAge = m_voices[i].age;
                chosen  = i;
            }
        }
    }
    m_voices[chosen].gate     = true;
    m_voices[chosen].note     = note;
    m_voices[chosen].velocity = std::clamp(velocity, 0.05f, 1.0f);
    m_voices[chosen].age      = ++m_voiceCounter;
}

void KupferDspEngine::noteOff(int note)
{
    for (int i = 0; i < KUPFER_NUM_FILTERS; ++i) {
        if (m_voices[i].gate && m_voices[i].note == note) {
            m_voices[i].gate = false;
        }
    }
}

void KupferDspEngine::setPitchBend(float semitones)
{
    m_pitchBendSt = std::clamp(semitones, -24.0f, 24.0f);
}

void KupferDspEngine::allNotesOff()
{
    for (int i = 0; i < KUPFER_NUM_FILTERS; ++i) {
        m_voices[i].gate = false;
    }
}

/* ============================================================================
 * Tuned Resonance Scale & Vowel Formant Pitch Computer
 * ============================================================================ */

float KupferDspEngine::computeQuantizedPitch(int ch, float baseMidi, float spreadNorm, int scaleMode) const
{
    float spreadSt = (spreadNorm - 0.5f) * 48.0f;
    float centerIdx = ((float)ch - 7.5f) / 7.5f; /* -1.0 .. +1.0 */
    float rawPitch  = baseMidi + centerIdx * spreadSt;

    switch (scaleMode) {
        case SCALE_FREE_UNQUANTIZED:
            return rawPitch;

        case SCALE_12TET_CHROMATIC:
            return std::round(rawPitch);

        case SCALE_HARMONIC_SERIES: {
            /* Exact natural overtone ratios 1f .. 16f warped by spread */
            float h = 1.0f + (float)ch * std::max(0.1f, spreadNorm * 2.0f);
            return baseMidi - 12.0f + 12.0f * std::log2(h);
        }

        case SCALE_ODD_HARMONICS: {
            float h = 1.0f + (float)(ch * 2) * std::max(0.1f, spreadNorm * 1.5f);
            return baseMidi - 12.0f + 12.0f * std::log2(h);
        }

        case SCALE_MAJ9_CHORD: {
            static const float s_maj9[7] = { 0.0f, 4.0f, 7.0f, 11.0f, 14.0f, 18.0f, 21.0f };
            int deg = ch % 7;
            int oct = (ch / 7) - 1;
            return std::round(baseMidi) + oct * 12.0f + s_maj9[deg] + (spreadNorm - 0.5f) * 12.0f;
        }

        case SCALE_MIN11_CHORD: {
            static const float s_min11[7] = { 0.0f, 3.0f, 7.0f, 10.0f, 14.0f, 17.0f, 22.0f };
            int deg = ch % 7;
            int oct = (ch / 7) - 1;
            return std::round(baseMidi) + oct * 12.0f + s_min11[deg] + (spreadNorm - 0.5f) * 12.0f;
        }

        case SCALE_FIFTHS_STACK: {
            /* Pure 3:2 fifths = 7.01955 semitones */
            return baseMidi + ((float)ch - 6.0f) * 7.01955f * (0.25f + spreadNorm);
        }

        case SCALE_JUST_INTONATION: {
            /* 5-limit Just ratios in cents/100 */
            static const float s_ji[8] = {
                0.0f, 2.0391f, 3.8631f, 4.9804f, 7.0196f, 8.8436f, 10.8827f, 12.0f
            };
            int deg = ch & 7;
            int oct = (ch >> 3) - 1;
            return std::round(baseMidi) + oct * 12.0f + s_ji[deg];
        }

        case SCALE_VOWEL_FORMANTS: {
            /* 5 classic sung vowels (A, E, I, O, U), 4 formant bands x 4 chorus detune voices! */
            static const float s_vowelsHz[5][4] = {
                {  730.0f, 1090.0f, 2440.0f, 3400.0f }, /* A */
                {  530.0f, 1840.0f, 2480.0f, 3500.0f }, /* E */
                {  270.0f, 2290.0f, 3010.0f, 3700.0f }, /* I */
                {  570.0f,  840.0f, 2410.0f, 3300.0f }, /* O */
                {  300.0f,  870.0f, 2240.0f, 3200.0f }  /* U */
            };
            float vPos = std::clamp(spreadNorm, 0.0f, 0.999f) * 4.0f;
            int   v0   = (int)vPos;
            float frac = vPos - (float)v0;
            int   band = ch & 3;
            int   det  = ch >> 2;
            float hz   = s_vowelsHz[v0][band] * (1.0f - frac) + s_vowelsHz[v0 + 1][band] * frac;
            float shiftRatio = std::pow(2.0f, (baseMidi - 69.0f) * (1.0f / 24.0f));
            hz *= shiftRatio;
            return 69.0f + 12.0f * std::log2(std::max(20.0f, hz) / 440.0f) + ((float)det - 1.5f) * 0.12f;
        }

        case SCALE_BOHLEN_PIERCE: {
            /* 13 divisions of the 3:1 tritave (~19.01955 semitones / 13 = 1.46304 st per step) */
            return baseMidi + ((float)ch - 7.0f) * 1.46304f * (0.5f + spreadNorm);
        }

        default:
            return rawPitch;
    }
}

/* ============================================================================
 * Internal Exciter / PPG-Tribute Synthesizer
 * ============================================================================ */

float KupferDspEngine::generateExciterSample(int idx, float freqHz, int exciterType)
{
    if (exciterType == EXCITER_OFF) return 0.0f;

    /* Fast Xorshift32 white & Paul-Kellet pink noise */
    m_rngState ^= m_rngState << 13;
    m_rngState ^= m_rngState >> 17;
    m_rngState ^= m_rngState << 5;
    float white = ((float)(int32_t)m_rngState) * (1.0f / 2147483648.0f);

    if (exciterType == EXCITER_PINK_DUST_IMPULSE) {
        m_pinkState[0] = 0.99765f * m_pinkState[0] + white * 0.0990460f;
        m_pinkState[1] = 0.96300f * m_pinkState[1] + white * 0.2965164f;
        m_pinkState[2] = 0.57000f * m_pinkState[2] + white * 1.0526913f;
        float pink = (m_pinkState[0] + m_pinkState[1] + m_pinkState[2] + white * 0.1848f) * 0.12f;
        /* Occasional crisp modal velvet-noise impulse pings to excite high-Q filters */
        float ping = ((m_rngState & 0x1FFFu) < 6u) ? (white * 0.95f) : 0.0f;
        return pink + ping;
    }

    double dt = std::clamp((double)freqHz / m_sampleRate, 0.0001, 0.45);

    if (exciterType == EXCITER_CHORD_DRONE) {
        static const double s_ratios[6] = { 0.5, 1.0, 1.4983, 2.003, 2.5198, 3.005 };
        float sum = 0.0f;
        for (int k = 0; k < 6; ++k) {
            m_globalOscPhase[k] += dt * s_ratios[k];
            if (m_globalOscPhase[k] >= 1.0) m_globalOscPhase[k] -= 1.0;
            sum += (float)(2.0 * m_globalOscPhase[k] - 1.0);
        }
        return sum * 0.16f;
    }

    KupferMidiVoice &v = m_voices[idx & 15];
    v.oscPhase += dt;
    if (v.oscPhase >= 1.0) v.oscPhase -= 1.0;
    v.subPhase += dt * 0.5;
    if (v.subPhase >= 1.0) v.subPhase -= 1.0;

    if (exciterType == EXCITER_SAW_PULSE_SUB) {
        float saw   = (float)(2.0 * v.oscPhase - 1.0);
        float pulse = (v.oscPhase < 0.35) ? 0.6f : -0.6f;
        float sub   = (float)std::sin(2.0 * M_PI * v.subPhase) * 0.5f;
        return (saw * 0.45f + pulse * 0.35f + sub * 0.40f);
    }

    /* EXCITER_PPG_WAVETABLE: 8-harmonic stepped PPG-style quantized wavetable scan */
    double scan   = 0.5 + 0.5 * std::sin(2.0 * M_PI * m_lfoPhase);
    double phQuant = std::floor(v.oscPhase * 64.0) / 64.0; /* Classic 64-sample PPG slot feel */
    double w1     = std::sin(2.0 * M_PI * phQuant) + 0.5 * std::sin(6.0 * M_PI * phQuant);
    double w2     = std::sin(4.0 * M_PI * phQuant) + 0.6 * std::sin(10.0 * M_PI * phQuant)
                  + 0.35 * std::sin(14.0 * M_PI * phQuant);
    double raw    = w1 * (1.0 - scan) + w2 * scan;
    /* 8-bit PPG DAC quantization tribute */
    return (float)(std::round(raw * 64.0) / 64.0) * 0.55f;
}

/* ============================================================================
 * Hardware AFB16 Synchronization
 * ============================================================================ */

void KupferDspEngine::syncHardwareAllocation()
{
    bool forceTwin = (m_params[PARAM_HARDWARE_MODE].load(std::memory_order_relaxed) >= 0.5f);
    bool lockPrio  = (m_params[PARAM_LOCK_FILTERS].load(std::memory_order_relaxed) >= 0.5f);

    if (forceTwin) {
        releaseHardware();
        m_hwSinglePassLatency = 0;
        return;
    }

    AFBInfo *info = AFBGetInfo();
    if (!info || info->numFilters <= 0) {
        m_hwSinglePassLatency = 0;
        return;
    }

    if (m_afbClient < 0) {
        m_afbClient = AFBLogIn();
        if (m_afbClient >= 0) {
            AFBSetSampleRate(m_afbClient, m_sampleRate);
            AFBSetBlockSize(m_afbClient, m_maxBlockSize);
        }
    }
    if (m_afbClient < 0) {
        m_hwSinglePassLatency = 0;
        return;
    }

    m_hwSinglePassLatency = std::max(0, AFBGetLatency(m_afbClient));
    int targetPrio = lockPrio ? AFB_PRIORITY_MAX : AFB_PRIORITY_DEFAULT;

    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        if (m_afbFilters[ch] < 0) {
            m_afbFilters[ch] = AFBGetFilter(m_afbClient);
            if (m_afbFilters[ch] >= 0) {
                AFBSetFilterCutoffMode(m_afbFilters[ch], AFB_CUTOFF_SEMITONES);
            }
        }
        if (m_afbFilters[ch] >= 0) {
            AFBSetFilterPriority(m_afbFilters[ch], targetPrio);
        }
    }
}

/* ============================================================================
 * Main 16-Channel Audio Processing Pipeline
 * ============================================================================ */

void KupferDspEngine::process(
    const float *inL,
    const float *inR,
    float       *outL,
    float       *outR,
    int          numFrames,
    bool         isOfflineRender)
{
    if (numFrames <= 0) return;
    if (numFrames > m_maxBlockSize) {
        prepare(m_sampleRate, numFrames);
    }

    /* Snapshot current parameters */
    const int   engineMode   = std::clamp((int)std::round(getParamNormalized(PARAM_ENGINE_MODE) * (ENGINE_MODE_COUNT - 1)), 0, ENGINE_MODE_COUNT - 1);
    const int   scaleMode    = std::clamp((int)std::round(getParamNormalized(PARAM_SCALE_MODE)  * (SCALE_MODE_COUNT - 1)),  0, SCALE_MODE_COUNT - 1);
    const int   exciterType  = std::clamp((int)std::round(getParamNormalized(PARAM_EXCITER_TYPE) * (EXCITER_TYPE_COUNT - 1)), 0, EXCITER_TYPE_COUNT - 1);
    const float rootOffsetSt = std::round(getParamNormalized(PARAM_ROOT_NOTE) * 11.0f);
    const float baseCutoffSt = 16.0f + getParamNormalized(PARAM_MASTER_CUTOFF) * 108.0f + rootOffsetSt + m_pitchBendSt;
    const float spreadNorm   = getParamNormalized(PARAM_SPREAD_INTERVAL);
    const float masterRes    = getParamNormalized(PARAM_MASTER_RESONANCE);
    const float masterDrive  = getParamNormalized(PARAM_MASTER_DRIVE);
    const float slopeMode    = getParamNormalized(PARAM_FILTER_SLOPE);
    const float glideNorm    = getParamNormalized(PARAM_CUTOFF_GLIDE);
    const float keytrackAmt  = getParamNormalized(PARAM_KEYTRACK_AMOUNT);
    const float svfMorph     = getParamNormalized(PARAM_SVF_MORPH);

    const float grainDensity = 1.0f + std::pow(getParamNormalized(PARAM_GRAIN_DENSITY), 2.0f) * 79.0f;
    const float grainSizeMs  = 5.0f + std::pow(getParamNormalized(PARAM_GRAIN_SIZE), 2.0f) * 445.0f;
    const float grainPitchSt = (getParamNormalized(PARAM_GRAIN_PITCH) - 0.5f) * 48.0f;
    const float grainPosNorm = getParamNormalized(PARAM_GRAIN_POSITION);
    const float grainSpray   = getParamNormalized(PARAM_GRAIN_SPRAY);
    const bool  grainFreeze  = (getParamNormalized(PARAM_GRAIN_FREEZE) >= 0.5f);

    const float fmAmount     = getParamNormalized(PARAM_FM_AMOUNT);
    const float fmRatio      = 0.25f * std::pow(32.0f, getParamNormalized(PARAM_FM_RATIO));
    const float feedbackAmt  = (getParamNormalized(PARAM_FM_FEEDBACK) - 0.5f) * 1.92f;

    const float exciterLvl   = getParamNormalized(PARAM_EXCITER_LEVEL);
    const float lfoRateHz    = 0.02f * std::pow(1000.0f, getParamNormalized(PARAM_MOD_LFO_RATE));
    const float lfoDepthSt   = getParamNormalized(PARAM_MOD_LFO_DEPTH) * 36.0f;
    const float envAttackSec = 0.001f + std::pow(getParamNormalized(PARAM_ENV_ATTACK), 2.0f) * 1.5f;
    const float envDecaySec  = 0.015f + std::pow(getParamNormalized(PARAM_ENV_DECAY), 2.0f) * 4.0f;
    const float envAmountSt  = (getParamNormalized(PARAM_ENV_AMOUNT) - 0.5f) * 72.0f;
    const float stereoWidth  = getParamNormalized(PARAM_STEREO_WIDTH);
    const float dryWet       = getParamNormalized(PARAM_DRY_WET);
    const float outGainLin   = std::pow(10.0f, (-24.0f + getParamNormalized(PARAM_OUTPUT_GAIN) * 36.0f) / 20.0f);

    syncHardwareAllocation();
    bool hwOnline = false;
    int  activeHwCount = 0;
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        if (m_afbFilters[ch] >= 0) {
            hwOnline = true;
            activeHwCount++;
        }
    }
    if (hwOnline) {
        AFBSetBlocking(isOfflineRender ? 1 : 0);
    }

    /* Determine series pass depth for PDC reporting */
    int passDepth = 1;
    if (engineMode == ENGINE_SERIES_CASCADE) {
        passDepth = (slopeMode >= 0.8f) ? 16 : 4;
    }
    m_reportedLatencySamples = hwOnline ? (m_hwSinglePassLatency * passDepth) : 0;

    const float attCoeff = 1.0f - std::exp(-1.0f / (float)(envAttackSec * m_sampleRate));
    const float decCoeff = 1.0f - std::exp(-1.0f / (float)(envDecaySec  * m_sampleRate));
    const double lfoInc  = (double)lfoRateHz / m_sampleRate;
    const size_t grainBufLen = m_grainBufL.size();

    /* Compute target pitch, slope, resonance, and drive for each of the 16 channels */
    float chTargetPitch[KUPFER_NUM_FILTERS];
    bool  chSlope12dB[KUPFER_NUM_FILTERS];
    float chRes[KUPFER_NUM_FILTERS];
    float chDrive[KUPFER_NUM_FILTERS];

    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        float trimSt = (getParamNormalized(PARAM_CH1_OFFSET + ch) - 0.5f) * 48.0f;
        float lfoSwirl = (float)std::sin(2.0 * M_PI * (m_lfoPhase + (double)ch / 16.0)) * lfoDepthSt;
        float p = computeQuantizedPitch(ch, baseCutoffSt, spreadNorm, scaleMode) + trimSt + lfoSwirl;

        if (engineMode == ENGINE_POLY16_SYNTH) {
            float notePitch = (float)m_voices[ch].note + m_pitchBendSt;
            p = baseCutoffSt * (1.0f - keytrackAmt) + notePitch * keytrackAmt
              + trimSt + lfoSwirl + m_voices[ch].envLevel * envAmountSt;
        } else if (engineMode == ENGINE_GRANULAR_CLOUD && m_grains[ch].active) {
            p = m_grains[ch].lockedPitch + lfoSwirl * 0.25f;
        } else if (engineMode == ENGINE_HYBRID_FM_8X8 && ch < 8) {
            /* Channels 0..7 act as Analog Self-Oscillating FM Modulators at FM_Ratio! */
            float carrierPitch = computeQuantizedPitch(ch + 8, baseCutoffSt, spreadNorm, scaleMode);
            p = carrierPitch + 12.0f * std::log2(std::max(0.0625f, fmRatio)) + trimSt;
        } else {
            p += m_transientEnv * envAmountSt;
        }

        chTargetPitch[ch] = std::clamp(p, 12.0f, 134.0f);
        chSlope12dB[ch]   = (slopeMode > 0.66f) || (slopeMode >= 0.33f && (ch & 1));
        chRes[ch]         = (engineMode == ENGINE_HYBRID_FM_8X8 && ch < 8)
                              ? std::max(0.93f, masterRes) /* Guarantee analog self-oscillation on FM modulators */
                              : masterRes;
        chDrive[ch]       = masterDrive;
    }

    /* Stage 1: Sample-by-sample input assembly for all 16 analog filter channels */
    float chPeakIn[KUPFER_NUM_FILTERS] = {0.0f};
    double baseFreqHz = 440.0 * std::pow(2.0, (baseCutoffSt - 69.0) / 12.0);

    for (int i = 0; i < numFrames; ++i) {
        float sInL = inL ? inL[i] : 0.0f;
        float sInR = inR ? inR[i] : sInL;

        m_lfoPhase += lfoInc;
        if (m_lfoPhase >= 1.0) m_lfoPhase -= 1.0;

        /* Track input transient envelope */
        float inPeak = std::max(std::fabs(sInL), std::fabs(sInR));
        m_transientEnv += (inPeak - m_transientEnv) * ((inPeak > m_transientEnv) ? attCoeff : decCoeff);

        /* Advance polyphonic voice envelopes */
        for (int v = 0; v < KUPFER_NUM_FILTERS; ++v) {
            float tgt = m_voices[v].gate ? m_voices[v].velocity : 0.0f;
            m_voices[v].envLevel += (tgt - m_voices[v].envLevel) * (m_voices[v].gate ? attCoeff : decCoeff);
        }

        /* Generate global exciter if active */
        float globalExc = (engineMode != ENGINE_POLY16_SYNTH)
                            ? (generateExciterSample(0, (float)baseFreqHz * 0.5f, exciterType) * exciterLvl)
                            : 0.0f;

        /* Push live audio + exciter into 4-second stereo granular freeze buffer */
        if (!grainFreeze && grainBufLen > 0) {
            m_grainBufL[m_grainWritePos] = sInL + globalExc;
            m_grainBufR[m_grainWritePos] = sInR + globalExc;
            if (++m_grainWritePos >= grainBufLen) m_grainWritePos = 0;
        }

        /* Push dry signal into PDC alignment delay line */
        m_dryDelayL.push(sInL);
        m_dryDelayR.push(sInR);

        /* Granular spawner: allocate each new grain to its own AFB16 filter channel! */
        if (engineMode == ENGINE_GRANULAR_CLOUD && grainBufLen > 64) {
            m_grainSpawnAcc += (double)grainDensity / m_sampleRate;
            while (m_grainSpawnAcc >= 1.0) {
                m_grainSpawnAcc -= 1.0;
                int gCh = m_nextGrainCh;
                m_nextGrainCh = (m_nextGrainCh + 1) & 15;

                m_rngState ^= m_rngState << 13; m_rngState ^= m_rngState >> 17; m_rngState ^= m_rngState << 5;
                float rnd1 = ((float)(m_rngState & 0xFFFFu) / 65535.0f) * 2.0f - 1.0f;
                float rnd2 = ((float)((m_rngState >> 16) & 0xFFFFu) / 65535.0f) * 2.0f - 1.0f;

                KupferGrain &gr = m_grains[gCh];
                gr.active        = true;
                gr.ageSamples    = 0;
                gr.lengthSamples = std::max(64, (int)(grainSizeMs * 0.001f * (float)m_sampleRate));
                double scrubBack = (1.0 - (double)grainPosNorm) * (double)(grainBufLen - gr.lengthSamples - 8);
                double jitter    = (double)( std::fabs(rnd1) * grainSpray * 0.35f * (float)grainBufLen );
                double startIdx  = (double)m_grainWritePos - 16.0 - scrubBack - jitter;
                while (startIdx < 0.0) startIdx += (double)grainBufLen;
                gr.readPos       = std::fmod(startIdx, (double)grainBufLen);

                double step      = std::pow(2.0, (double)grainPitchSt / 12.0);
                if (grainSpray > 0.55f && rnd2 < -0.5f) step = -step; /* Reverse grains at high spray */
                gr.readStep      = step;
                gr.lockedPitch   = computeQuantizedPitch(gCh, baseCutoffSt + rnd2 * grainSpray * 18.0f, spreadNorm, scaleMode);
                gr.pan           = std::clamp(rnd1 * stereoWidth, -1.0f, 1.0f);
                chTargetPitch[gCh] = std::clamp(gr.lockedPitch, 16.0f, 132.0f);
            }
        }

        /* Assemble per-channel input sample `m_chInBuf[ch][i]` based on Engine Mode */
        for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
            float x = 0.0f;

            switch (engineMode) {
                case ENGINE_PARALLEL_RESONATOR:
                case ENGINE_DIFF_SVF_MORPH: {
                    float src = ((ch & 1) ? sInR : sInL) + globalExc;
                    /* Audio-rate Phase/Ring FM if PARAM_FM_AMOUNT > 0 */
                    if (fmAmount > 0.005f) {
                        double modHz = 440.0 * std::pow(2.0, (chTargetPitch[ch] - 69.0) / 12.0) * (double)fmRatio;
                        m_fmCarrierPhase[ch] += modHz / m_sampleRate;
                        if (m_fmCarrierPhase[ch] >= 1.0) m_fmCarrierPhase[ch] -= 1.0;
                        float modSig = (float)std::sin(2.0 * M_PI * m_fmCarrierPhase[ch]);
                        src = src * (1.0f - fmAmount * 0.65f) + src * modSig * (fmAmount * 1.35f);
                    }
                    x = src + m_prevFilterOut[(ch + 15) & 15] * feedbackAmt * 0.45f;
                    break;
                }

                case ENGINE_POLY16_SYNTH: {
                    float noteHz = 440.0f * std::pow(2.0f, ((float)m_voices[ch].note + m_pitchBendSt - 69.0f) / 12.0f);
                    float vExc   = generateExciterSample(ch, noteHz, exciterType) * exciterLvl;
                    float extIn  = ((ch & 1) ? sInR : sInL);
                    x = (vExc + extIn) * m_voices[ch].envLevel;
                    break;
                }

                case ENGINE_SERIES_CASCADE: {
                    bool full16 = (slopeMode >= 0.8f);
                    if (full16) {
                        x = (ch == 0) ? (0.5f * (sInL + sInR) + globalExc + m_prevFilterOut[15] * feedbackAmt * 0.4f)
                                      : m_prevFilterOut[ch - 1];
                    } else {
                        /* 4x4 Quad Series Cascade (4 stages = 96 dB/oct per voice!) */
                        int stage = ch & 3;
                        if (stage == 0) {
                            x = (((ch >> 2) & 1) ? sInR : sInL) + globalExc
                              + m_prevFilterOut[ch + 3] * feedbackAmt * 0.4f;
                        } else {
                            x = m_prevFilterOut[ch - 1];
                        }
                    }
                    break;
                }

                case ENGINE_GRANULAR_CLOUD: {
                    KupferGrain &gr = m_grains[ch];
                    if (gr.active && grainBufLen > 4) {
                        int idx0 = (int)gr.readPos;
                        int idx1 = (idx0 + 1) % (int)grainBufLen;
                        float frac = (float)(gr.readPos - (double)idx0);
                        const std::vector<float> &gb = (ch & 1) ? m_grainBufR : m_grainBufL;
                        float raw = gb[(size_t)idx0] * (1.0f - frac) + gb[(size_t)idx1] * frac;
                        /* Smooth Hann window */
                        float phase = (float)gr.ageSamples / (float)gr.lengthSamples;
                        float win   = 0.5f * (1.0f - std::cos(2.0f * (float)M_PI * phase));
                        x = raw * win * 1.35f;

                        gr.readPos += gr.readStep;
                        while (gr.readPos >= (double)grainBufLen) gr.readPos -= (double)grainBufLen;
                        while (gr.readPos < 0.0)                  gr.readPos += (double)grainBufLen;
                        if (++gr.ageSamples >= gr.lengthSamples) {
                            gr.active = false;
                        }
                    }
                    x += m_prevFilterOut[ch] * feedbackAmt * 0.35f;
                    break;
                }

                case ENGINE_HYBRID_FM_8X8: {
                    if (ch < 8) {
                        /* Channels 0..7 self-oscillate in analog hardware (seeded by tiny input/exciter) */
                        x = (((ch & 1) ? sInR : sInL) + globalExc) * 0.05f;
                    } else {
                        /* Channels 8..15 receive Thru-Zero FM carriers modulated by Analog Self-Osc Ch 0..7! */
                        int modCh      = ch - 8;
                        float analogMod = m_prevFilterOut[modCh];
                        double carHz   = 440.0 * std::pow(2.0, (chTargetPitch[ch] - 69.0) / 12.0) * 0.5;
                        /* Thru-Zero frequency & phase modulation from the real analog filter waveform! */
                        double tzRate  = (carHz / m_sampleRate) * (1.0 + (double)(analogMod * fmAmount * 6.0f));
                        m_fmCarrierPhase[ch] += tzRate;
                        while (m_fmCarrierPhase[ch] >= 1.0) m_fmCarrierPhase[ch] -= 1.0;
                        while (m_fmCarrierPhase[ch] <  0.0) m_fmCarrierPhase[ch] += 1.0;

                        float fmWave = (float)std::sin(2.0 * M_PI * m_fmCarrierPhase[ch] + (double)(analogMod * fmAmount * 8.0f));
                        float ext    = ((ch & 1) ? sInR : sInL) * (1.0f + analogMod * fmAmount * 2.0f);
                        x = fmWave * (0.25f + exciterLvl * 0.65f) + ext + m_prevFilterOut[ch] * feedbackAmt * 0.35f;
                    }
                    break;
                }

                case ENGINE_FEEDBACK_COMB_NET: {
                    /* Tuned Pitch/Comb delay line per channel feeding each analog filter + VCA */
                    double periodSamples = m_sampleRate / std::max(20.0, 440.0 * std::pow(2.0, (chTargetPitch[ch] - 69.0) / 12.0) * 0.25);
                    float delayed = m_chDelay[ch].readFrac(periodSamples);
                    float cross   = m_prevFilterOut[(ch + 1) & 15] * 0.25f;
                    x = ((ch & 1) ? sInR : sInL) + globalExc + (delayed * 0.80f + cross) * feedbackAmt;
                    break;
                }

                case ENGINE_FREE_PIN_MATRIX: {
                    float sum = 0.0f;
                    float srcs[KUPFER_MATRIX_SRCS];
                    srcs[0] = sInL;
                    srcs[1] = sInR;
                    srcs[2] = globalExc;
                    srcs[3] = (float)std::sin(2.0 * M_PI * m_lfoPhase * 8.0) * fmAmount;
                    for (int k = 0; k < 16; ++k) srcs[4 + k] = m_prevFilterOut[k];

                    for (int s = 0; s < KUPFER_MATRIX_SRCS; ++s) {
                        int8_t pin = m_pinMatrix[s][ch].load(std::memory_order_relaxed);
                        if (pin == PIN_FULL)        sum += srcs[s];
                        else if (pin == PIN_HALF)   sum += srcs[s] * 0.5f;
                        else if (pin == PIN_INVERT) sum -= srcs[s];
                    }
                    x = std::clamp(sum, -2.5f, 2.5f);
                    break;
                }
            }

            m_chInBuf[ch][(size_t)i] = x;
            float ax = std::fabs(x);
            if (ax > chPeakIn[ch]) chPeakIn[ch] = ax;
        }

        /* Step `m_prevFilterOut` placeholder inside intra-block sample loop using ZDF or last block tail */
        if (i + 1 < numFrames) {
            for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
                m_prevFilterOut[ch] = m_chOutBuf[ch][(size_t)i];
            }
        }
    }

    /* Stage 2: Process all 16 channels through REAL AFB16 USB Hardware (or ZDF Analog Twin) */
    float chPeakOut[KUPFER_NUM_FILTERS] = {0.0f};
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        bool processedInHw = false;

        if (m_afbFilters[ch] >= 0) {
            AFBSetFilterType(m_afbFilters[ch], chSlope12dB[ch] ? AFB_FILTER_12DB : AFB_FILTER_24DB);
            /* Add 1 kHz CV FM modulation when FM amount > 0 */
            float cvFmPitch = chTargetPitch[ch] + m_prevFilterOut[(ch + 8) & 15] * fmAmount * 18.0f;
            AFBSetFilterParameters(
                m_afbFilters[ch],
                std::clamp(cvFmPitch, 12.0f, 134.0f),
                chRes[ch],
                chDrive[ch],
                glideNorm,
                1.0f,
                0
            );
            int rc = AFBProcess(m_afbFilters[ch], m_chInBuf[ch].data(), m_chOutBuf[ch].data(), numFrames);
            if (rc == AFB_OK) {
                processedInHw = true;
            } else if (rc == AFB_ERR_FILTER_STOLEN) {
                m_afbFilters[ch] = AFB_ERR_INVALID_FILTER;
            }
        }

        if (!processedInHw) {
            m_zdf[ch].processBlock(
                m_chInBuf[ch].data(),
                m_chOutBuf[ch].data(),
                numFrames,
                m_sampleRate,
                chTargetPitch[ch],
                chRes[ch],
                chDrive[ch],
                1.0f - glideNorm * 0.96f,
                chSlope12dB[ch]
            );
        }

        m_prevFilterOut[ch] = m_chOutBuf[ch][(size_t)(numFrames - 1)];
        for (int i = 0; i < numFrames; ++i) {
            float y = m_chOutBuf[ch][(size_t)i];
            m_chDelay[ch].push(y);
            float ay = std::fabs(y);
            if (ay > chPeakOut[ch]) chPeakOut[ch] = ay;
        }
    }

    /* Stage 3: Latency-Aligned Stereo Panning, Differential SVF Morph, & Master Summing */
    for (int i = 0; i < numFrames; ++i) {
        float alignedDryL = m_dryDelayL.read(m_reportedLatencySamples + (numFrames - 1 - i));
        float alignedDryR = m_dryDelayR.read(m_reportedLatencySamples + (numFrames - 1 - i));
        float wetL = 0.0f;
        float wetR = 0.0f;

        if (engineMode == ENGINE_FREE_PIN_MATRIX) {
            for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
                float chTrim = (getParamNormalized(PARAM_CH1_LEVEL + ch) - 0.5f) * 2.0f;
                float sig = m_chOutBuf[ch][(size_t)i] * chTrim;
                int8_t pinL = m_pinMatrix[4 + ch][16].load(std::memory_order_relaxed);
                int8_t pinR = m_pinMatrix[4 + ch][17].load(std::memory_order_relaxed);
                if (pinL == PIN_FULL) wetL += sig; else if (pinL == PIN_HALF) wetL += sig * 0.5f; else if (pinL == PIN_INVERT) wetL -= sig;
                if (pinR == PIN_FULL) wetR += sig; else if (pinR == PIN_HALF) wetR += sig * 0.5f; else if (pinR == PIN_INVERT) wetR -= sig;
            }
            wetL *= 0.32f;
            wetR *= 0.32f;
        } else if (engineMode == ENGINE_SERIES_CASCADE) {
            if (slopeMode >= 0.8f) {
                wetL = m_chOutBuf[15][(size_t)i];
                wetR = m_chOutBuf[15][(size_t)i];
            } else {
                wetL = (m_chOutBuf[3][(size_t)i] + m_chOutBuf[11][(size_t)i]) * 0.65f;
                wetR = (m_chOutBuf[7][(size_t)i] + m_chOutBuf[15][(size_t)i]) * 0.65f;
            }
        } else {
            int startCh = (engineMode == ENGINE_HYBRID_FM_8X8) ? 8 : 0;
            float normScale = (engineMode == ENGINE_HYBRID_FM_8X8) ? 0.42f : 0.28f;

            for (int ch = startCh; ch < KUPFER_NUM_FILTERS; ++ch) {
                float lp  = m_chOutBuf[ch][(size_t)i];
                float dry = (ch & 1) ? alignedDryR : alignedDryL;
                float sig = lp;

                /* True Hybrid Analog Differential LP -> BP -> HP -> Notch Morphing!
                 *   HP = Dry_aligned - LP
                 *   BP = LP(ch) - LP_lower_neighbor */
                if (engineMode == ENGINE_DIFF_SVF_MORPH || svfMorph > 0.01f) {
                    float hp = dry - lp;
                    float neighborLp = m_chOutBuf[(ch + 1) & 15][(size_t)i];
                    float bp = lp - neighborLp * 0.85f;
                    float notch = dry - bp * 0.75f;

                    if (svfMorph < 0.333f) {
                        float t = svfMorph * 3.0f;
                        sig = lp * (1.0f - t) + bp * t;
                    } else if (svfMorph < 0.666f) {
                        float t = (svfMorph - 0.333f) * 3.0f;
                        sig = bp * (1.0f - t) + hp * t;
                    } else {
                        float t = (svfMorph - 0.666f) * 3.0f;
                        sig = hp * (1.0f - t) + notch * t;
                    }
                }

                if (engineMode == ENGINE_POLY16_SYNTH && masterRes >= 0.82f) {
                    /* Gate self-oscillating analog VCOs cleanly with MIDI voice envelope */
                    sig *= m_voices[ch].envLevel;
                }

                float chTrim = (getParamNormalized(PARAM_CH1_LEVEL + ch) - 0.5f) * 2.0f;
                sig *= chTrim;

                float panPos = (engineMode == ENGINE_GRANULAR_CLOUD && m_grains[ch].active)
                                 ? m_grains[ch].pan
                                 : ((((ch & 1) ? 1.0f : -1.0f) * (0.25f + 0.75f * ((float)ch / 15.0f))) * stereoWidth);
                float angle  = (panPos + 1.0f) * 0.25f * (float)M_PI;
                wetL += sig * std::cos(angle) * normScale;
                wetR += sig * std::sin(angle) * normScale;
            }
        }

        float finalL = (alignedDryL * (1.0f - dryWet) + wetL * dryWet) * outGainLin;
        float finalR = (alignedDryR * (1.0f - dryWet) + wetR * dryWet) * outGainLin;
        if (outL) outL[i] = finalL;
        if (outR) outR[i] = finalR;

        /* Update oscilloscope buffer */
        m_telemetry.scopeL[m_telemetry.scopeWriteIdx & (KUPFER_SCOPE_SAMPLES - 1)] = finalL;
        m_telemetry.scopeR[m_telemetry.scopeWriteIdx & (KUPFER_SCOPE_SAMPLES - 1)] = finalR;
        m_telemetry.scopeWriteIdx++;
    }

    /* Update lock-free/mutex UI telemetry */
    if (m_telemetryMutex.try_lock()) {
        m_telemetry.hardwareConnected = hwOnline ? 1 : 0;
        m_telemetry.activeHwFilters   = activeHwCount;
        m_telemetry.pdcLatencySamples = m_reportedLatencySamples;
        uint32_t mask = 0;
        for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
            m_telemetry.chCutoffHz[ch]    = 440.0f * std::pow(2.0f, (chTargetPitch[ch] - 69.0f) / 12.0f);
            m_telemetry.chResonance[ch]   = chRes[ch];
            m_telemetry.chDrive[ch]       = chDrive[ch];
            m_telemetry.chPeakIn[ch]      = std::min(1.5f, chPeakIn[ch] * 0.25f + m_telemetry.chPeakIn[ch] * 0.75f);
            m_telemetry.chPeakOut[ch]     = std::min(1.5f, chPeakOut[ch] * 0.35f + m_telemetry.chPeakOut[ch] * 0.65f);
            m_telemetry.chSlope12dB[ch]   = chSlope12dB[ch] ? 1 : 0;
            m_telemetry.chActiveGrain[ch] = m_grains[ch].active ? 1 : 0;
            m_telemetry.chGrainPos[ch]    = (grainBufLen > 0) ? (float)(m_grains[ch].readPos / (double)grainBufLen) : 0.0f;
            if (m_telemetry.chPeakOut[ch] > 0.005f || m_grains[ch].active || m_voices[ch].gate) {
                mask |= (1u << ch);
            }
        }
        m_telemetry.ledMask = mask;

        /* Downsample 4-sec grain capture buffer into 512 display points */
        if (grainBufLen >= KUPFER_SCOPE_SAMPLES) {
            size_t stride = grainBufLen / KUPFER_SCOPE_SAMPLES;
            for (int k = 0; k < KUPFER_SCOPE_SAMPLES; ++k) {
                size_t idx = (m_grainWritePos + k * stride) % grainBufLen;
                m_telemetry.grainWaveform[k] = 0.5f * (m_grainBufL[idx] + m_grainBufR[idx]);
            }
        }
        m_telemetryMutex.unlock();
    }
}

void KupferDspEngine::getVisualTelemetry(KupferVisualTelemetry &outSnap) const
{
    std::lock_guard<std::mutex> lk(m_telemetryMutex);
    outSnap = m_telemetry;
}

/* ============================================================================
 * Preset / DAW Chunk Serialization
 * ============================================================================ */

struct KupferStateChunk {
    uint32_t magic;
    uint32_t version;
    float    params[PARAM_COUNT];
    int8_t   pins[KUPFER_MATRIX_SRCS][KUPFER_MATRIX_DSTS];
};

void KupferDspEngine::serializeState(std::vector<uint8_t> &outBytes) const
{
    KupferStateChunk ck;
    ck.magic   = 0x4B555046u; /* 'KUPF' */
    ck.version = 1;
    for (int i = 0; i < PARAM_COUNT; ++i) {
        ck.params[i] = getParamNormalized(i);
    }
    for (int s = 0; s < KUPFER_MATRIX_SRCS; ++s) {
        for (int d = 0; d < KUPFER_MATRIX_DSTS; ++d) {
            ck.pins[s][d] = m_pinMatrix[s][d].load(std::memory_order_relaxed);
        }
    }
    outBytes.resize(sizeof(ck));
    memcpy(outBytes.data(), &ck, sizeof(ck));
}

bool KupferDspEngine::deserializeState(const uint8_t *data, size_t len)
{
    if (!data || len < sizeof(KupferStateChunk)) return false;
    KupferStateChunk ck;
    memcpy(&ck, data, sizeof(ck));
    if (ck.magic != 0x4B555046u) return false;

    for (int i = 0; i < PARAM_COUNT; ++i) {
        m_params[i].store(std::clamp(ck.params[i], 0.0f, 1.0f), std::memory_order_relaxed);
    }
    for (int s = 0; s < KUPFER_MATRIX_SRCS; ++s) {
        for (int d = 0; d < KUPFER_MATRIX_DSTS; ++d) {
            m_pinMatrix[s][d].store(ck.pins[s][d], std::memory_order_relaxed);
        }
    }
    return true;
}
