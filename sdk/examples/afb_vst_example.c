/*
 * afb_vst_example.c - Waldorf AFB16 SDK Diagnostic & Stereo Analog Filter Example
 *
 * Demonstrates:
 *   1. Hardware discovery via AFBGetInfo() (`info->numFilters > 0`)
 *   2. Client lifecycle (`AFBLogIn`, `AFBSetSampleRate`, `AFBSetBlockSize`,
 *      `AFBGetLatency`, `AFBLogOut`)
 *   3. Stereo filter allocation (`AFBGetFilter`), slope selection (`AFB_FILTER_24DB`),
 *      Hz cutoff mode (`AFB_CUTOFF_HZ`), priority management, and sample-accurate
 *      parameter automation (`AFBSetFilterParameters`)
 *   4. Real-time vs. DAW offline bounce throttling (`AFBSetBlocking`)
 *   5. Graceful voice-steal recovery (`AFB_ERR_FILTER_STOLEN == -9`)
 *   6. Optional `--diag` / `--tune` / `--calibrate` CLI commands using
 *      `AFBInit(AFB_INTERNAL_MAGIC)`
 *
 * Build (x64 or x86):
 *   cl /W4 /O2 afb_vst_example.c ..\src\afblib.c /I..\include /Fe:afb16_tool.exe
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#endif
#include "afbsdk.h"

/* ============================================================================
 * Stereo Analog Filter Effect Helper (mirrors Waldorf's internal CAFBFilter)
 * ============================================================================ */

typedef struct StereoAFBProcessor {
    int    clientHandle;
    int    filterL;
    int    filterR;
    double sampleRate;
    int    blockSize;
    int    filterSlope;     /* AFB_FILTER_24DB (0) or AFB_FILTER_12DB (1) */
    float  cutoffHz;        /* 12.29f .. 20000.0f */
    float  resonance;       /* 0.0f .. 1.0f */
    float  drive;           /* 0.0f .. 1.0f */
} StereoAFBProcessor;

int StereoAFB_Open(StereoAFBProcessor *fx, double sampleRate, int blockSize)
{
    memset(fx, 0, sizeof(*fx));
    fx->clientHandle = AFB_ERR_INVALID_CLIENT;
    fx->filterL      = AFB_ERR_INVALID_FILTER;
    fx->filterR      = AFB_ERR_INVALID_FILTER;
    fx->sampleRate   = sampleRate;
    fx->blockSize    = blockSize;
    fx->filterSlope  = AFB_FILTER_24DB;
    fx->cutoffHz     = 1200.0f;
    fx->resonance    = 0.45f;
    fx->drive        = 0.25f;

    fx->clientHandle = AFBLogIn();
    if (fx->clientHandle < 0) {
        return fx->clientHandle;
    }

    AFBSetSampleRate(fx->clientHandle, sampleRate);
    AFBSetBlockSize(fx->clientHandle, blockSize);

    fx->filterL = AFBGetFilter(fx->clientHandle);
    fx->filterR = AFBGetFilter(fx->clientHandle);
    if (fx->filterL < 0 || fx->filterR < 0) {
        AFBLogOut(fx->clientHandle);
        fx->clientHandle = AFB_ERR_INVALID_CLIENT;
        return AFB_ERR_NO_FREE_FILTER;
    }

    /* Configure both analog channels identically (matching Waldorf Messing / ROT) */
    AFBSetFilterCutoffMode(fx->filterL, AFB_CUTOFF_HZ);
    AFBSetFilterCutoffMode(fx->filterR, AFB_CUTOFF_HZ);
    AFBSetFilterType(fx->filterL, fx->filterSlope);
    AFBSetFilterType(fx->filterR, fx->filterSlope);
    AFBSetFilterPriority(fx->filterL, AFB_PRIORITY_DEFAULT);
    AFBSetFilterPriority(fx->filterR, AFB_PRIORITY_DEFAULT);

    AFBSetFilterParameters(fx->filterL, fx->cutoffHz, fx->resonance, fx->drive, 0.20f, 1.0f, 0);
    AFBSetFilterParameters(fx->filterR, fx->cutoffHz, fx->resonance, fx->drive, 0.20f, 1.0f, 0);
    return AFB_OK;
}

void StereoAFB_Close(StereoAFBProcessor *fx)
{
    if (fx->filterL >= 0) {
        AFBFreeFilter(fx->filterL);
        fx->filterL = AFB_ERR_INVALID_FILTER;
    }
    if (fx->filterR >= 0) {
        AFBFreeFilter(fx->filterR);
        fx->filterR = AFB_ERR_INVALID_FILTER;
    }
    if (fx->clientHandle >= 0) {
        AFBLogOut(fx->clientHandle);
        fx->clientHandle = AFB_ERR_INVALID_CLIENT;
    }
}

/* Process a stereo block; set `isOfflineRender = 1` when VST getCurrentProcessLevel() == 4 */
void StereoAFB_ProcessBlock(
    StereoAFBProcessor *fx,
    const float        *inL,
    const float        *inR,
    float              *outL,
    float              *outR,
    int                 sampleFrames,
    int                 isOfflineRender)
{
    int rcL, rcR;

    AFBSetBlocking(isOfflineRender ? 1 : 0);

    /* Re-acquire filter if another plug-in stole our voice */
    if (fx->filterL < 0) {
        fx->filterL = AFBGetFilter(fx->clientHandle);
        if (fx->filterL >= 0) {
            AFBSetFilterCutoffMode(fx->filterL, AFB_CUTOFF_HZ);
            AFBSetFilterType(fx->filterL, fx->filterSlope);
            AFBSetFilterParameters(fx->filterL, fx->cutoffHz, fx->resonance, fx->drive, 0.20f, 1.0f, 0);
        }
    }
    if (fx->filterR < 0) {
        fx->filterR = AFBGetFilter(fx->clientHandle);
        if (fx->filterR >= 0) {
            AFBSetFilterCutoffMode(fx->filterR, AFB_CUTOFF_HZ);
            AFBSetFilterType(fx->filterR, fx->filterSlope);
            AFBSetFilterParameters(fx->filterR, fx->cutoffHz, fx->resonance, fx->drive, 0.20f, 1.0f, 0);
        }
    }

    rcL = (fx->filterL >= 0) ? AFBProcess(fx->filterL, inL, outL, sampleFrames) : AFB_ERR_INVALID_FILTER;
    rcR = (fx->filterR >= 0) ? AFBProcess(fx->filterR, inR, outR, sampleFrames) : AFB_ERR_INVALID_FILTER;

    if (rcL == AFB_ERR_FILTER_STOLEN) {
        fx->filterL = AFB_ERR_INVALID_FILTER;
    } else if (rcL < 0) {
        memcpy(outL, inL, (size_t)sampleFrames * sizeof(float));
    }

    if (rcR == AFB_ERR_FILTER_STOLEN) {
        fx->filterR = AFB_ERR_INVALID_FILTER;
    } else if (rcR < 0) {
        memcpy(outR, inR, (size_t)sampleFrames * sizeof(float));
    }
}

/* ============================================================================
 * CLI Diagnostic & Hardware Exerciser
 * ============================================================================ */

int main(int argc, char **argv)
{
    int resolved = AFBInit(AFB_INTERNAL_MAGIC);
    AFBInfo *info = AFBGetInfo();
    AFBConst cal;
    int i;

    printf("============================================================\n");
    printf(" Waldorf AFB16 SDK Diagnostic & Hardware Tool (%d-bit)\n",
           (int)(sizeof(void *) * 8));
    printf("============================================================\n");
    printf("  Resolved exports : %d / 28\n", resolved);
    printf("  DLL Version      : %s\n", info->dllVersion ? info->dllVersion : "(null)");
    printf("  Driver Version   : %s\n", info->driverVersion ? info->driverVersion : "(null)");
    printf("  Firmware Version : %s\n", info->firmwareVersion ? info->firmwareVersion : "(null)");
    printf("  API Revision     : %d\n", info->apiRevision);
    printf("  Online Filters   : %d\n", info->numFilters);
    printf("  Process Count    : %d\n", info->processCount);
    printf("  LED Mask         : 0x%05X\n", AFB_LedMask());

    if (resolved >= 28 && AFB_getConst(&cal) > 0) {
        printf("\n  Calibration Registry Snapshot:\n");
        printf("    Config Version : %d | USB Latency: %d (%d ms) | LookAhead: %d\n",
               cal.version, cal.latency, cal.latency / 2, cal.lookAhead);
        printf("    Ch 01 DACs     : 27.5Hz=0x%04X  440Hz=0x%04X  7.04kHz=0x%04X  Trim=(%u,%u)\n",
               cal.filter[0].cutoffDac[2],
               cal.filter[0].cutoffDac[5],
               cal.filter[0].cutoffDac[8],
               cal.filter[0].trimPotA,
               cal.filter[0].trimPotB);
    }

    if (argc > 1 && strcmp(argv[1], "--calibrate") == 0) {
        if (info->numFilters == 0) {
            printf("\n[!] AFB16 hardware is not connected/streaming.\n");
            return 1;
        }
        printf("\n[*] Starting 32-trimpot hardware calibration...\n");
        AFB_Calibrate();
        while (AFB_TuneState() != AFB_TUNE_IDLE) {
            printf("\r    State=%d  LED=0x%05X   ", AFB_TuneState(), AFB_LedMask());
            fflush(stdout);
#ifdef _WIN32
            Sleep(100);
#endif
        }
        printf("\n[+] Calibration finished.\n");
        return 0;
    }

    if (argc > 1 && strcmp(argv[1], "--tune") == 0) {
        if (info->numFilters == 0) {
            printf("\n[!] AFB16 hardware is not connected/streaming.\n");
            return 1;
        }
        printf("\n[*] Starting 7-point self-oscillation filter tuning...\n");
        AFB_TuneFilters();
        while (AFB_TuneState() != AFB_TUNE_IDLE) {
            printf("\r    Step=%d  Ch1=%.1f Hz  LED=0x%05X   ",
                   AFB_TuneState() - 1, AFB_TuneMeasuredFrq(0), AFB_LedMask());
            fflush(stdout);
#ifdef _WIN32
            Sleep(100);
#endif
        }
        printf("\n[+] Filter tuning finished and saved.\n");
        return 0;
    }

    if (info->numFilters > 0) {
        StereoAFBProcessor fx;
        float inL[512], inR[512], outL[512], outR[512];
        int b;

        printf("\n[*] AFB16 online! Running 100-block 48 kHz sawtooth sweep through filters...\n");
        if (StereoAFB_Open(&fx, 48000.0, 512) == AFB_OK) {
            printf("    Client=0x%08X  FilterL=0x%08X (Ch %d)  FilterR=0x%08X (Ch %d)  PDC=%d samples\n",
                   fx.clientHandle,
                   fx.filterL, AFB_FILTER_CHANNEL(fx.filterL) + 1,
                   fx.filterR, AFB_FILTER_CHANNEL(fx.filterR) + 1,
                   AFBGetLatency(fx.clientHandle));

            for (b = 0; b < 100; ++b) {
                float cutoff = 120.0f * powf(60.0f, (float)b / 99.0f);
                float phase  = 0.0f;
                for (i = 0; i < 512; ++i) {
                    phase += 110.0f / 48000.0f;
                    if (phase >= 1.0f) phase -= 1.0f;
                    inL[i] = (phase * 2.0f - 1.0f) * 0.5f;
                    inR[i] = inL[i];
                }
                fx.cutoffHz = cutoff;
                AFBSetFilterParameters(fx.filterL, cutoff, 0.70f, 0.35f, 0.25f, 1.0f, 0);
                AFBSetFilterParameters(fx.filterR, cutoff, 0.70f, 0.35f, 0.25f, 1.0f, 0);
                StereoAFB_ProcessBlock(&fx, inL, inR, outL, outR, 512, 1);
            }
            StereoAFB_Close(&fx);
            printf("[+] Completed stereo sweep cleanly.\n");
        }
    } else {
        printf("\n[i] No live AFB16 USB stream detected (connect hardware to stream audio).\n");
        printf("    Usage: %s [--calibrate | --tune]\n", argv[0]);
    }

    return 0;
}
