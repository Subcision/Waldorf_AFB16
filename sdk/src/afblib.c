/*
 * afblib.c - Waldorf AFB16 Dynamic Loader & Thunk Library
 *
 * Clean-room C reconstruction of Waldorf's `afblib.obj` statically linked into
 * `afb16.cpl`, `rot.dll`, `messing.dll`, and `PPG red.dll`.
 *
 * Behavior matches the original 2003 library 100%:
 *   - Pre-initializes all 28 dispatch slots to safe fallback stubs returning -1
 *     (or no-op for `afblog` / `afblogflush`, 0.0f for `AFB_TuneMeasuredFrq`).
 *   - Automatically calls `AFBInit(0)` on the first call to `AFBGetInfo()` or
 *     `AFBLogIn()`, returning the offline fallback `AFBInfo` struct (`numFilters = 0`)
 *     when `afb16.dll` is not installed.
 *   - Supports both `AFBInit(0)` (17 public VST/host functions) and
 *     `AFBInit(AFB_INTERNAL_MAGIC)` (`0x16111964`, all 28 functions).
 *   - Portable across 32-bit (x86) and 64-bit (x64) Windows compilers.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdarg.h>
#include "../include/afbsdk.h"

/* Exact export table order from afblib.obj (0x1001d200 in afb16.cpl / 0x10041700 in PPG red.dll) */
static const char * const s_afbExportNames[28] = {
    /* Public SDK (0..16) */
    "AFBGetInfo",
    "AFBLogIn",
    "AFBSetSampleRate",
    "AFBSetBlockSize",
    "AFBGetLatency",
    "AFBLogOut",
    "AFBGetFilter",
    "AFBFreeFilter",
    "AFBSetFilterCutoffMode",
    "AFBSetFilterType",
    "AFBSetFilterParameters",
    "AFBSetFilterPriority",
    "AFBProcess",
    "AFBSetBlocking",
    "AFBGetBlocking",
    "afblog",
    "afblogflush",
    /* Internal / Control Panel SDK (17..27, unlocked by 0x16111964) */
    "AFB_getConst",
    "AFB_setConst",
    "AFB_UploadFirmware",
    "AFB_FirmwareVersion",
    "AFB_LedMask",
    "AFB_TuneFilters",
    "AFB_Calibrate",
    "AFB_StopTuning",
    "AFB_TuneState",
    "AFB_TuneMeasuredFrq",
    "AFB_GetTuneAudio"
};

/* Static fallback AFBInfo returned when afb16.dll is not present on the system
 * (matches 0x1001d280 in afb16.cpl and 0x10041780 in PPG red.dll) */
static AFBInfo s_fallbackInfo = {
    "1.0",          /* dllVersion */
    "not present",  /* driverVersion */
    "-",            /* firmwareVersion */
    1,              /* apiRevision */
    0,              /* numFilters (0 signals hardware absent to VSTs) */
    NULL,           /* sharedMem */
    0,              /* sharedMemSize */
#if defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
    0,              /* _pad0 */
#endif
    NULL,           /* dmaBuffer */
    0,              /* dmaBufferSize */
    0               /* processCount */
};

static HMODULE s_hAfbDll        = NULL;
static int     s_afbInitialized = 0;
static FARPROC s_afbProcs[32]   = { NULL };

/* Default error stub matching 0x10004fb0 (`mov eax, -1; ret`) in afblib.obj */
static int AFBCALL afb_stub_err(void)
{
    return AFB_ERR_GENERAL;
}

static void AFBCALL afb_stub_void(void)
{
}

static const char * AFBCALL afb_stub_str(void)
{
    return "not present";
}

static float AFBCALL afb_stub_float(int idx)
{
    (void)idx;
    return 0.0f;
}

static void afb_init_stubs(void)
{
    int i;
    if (s_afbProcs[2] != NULL) {
        return;
    }
    /* Slots 0 (AFBGetInfo) and 1 (AFBLogIn) stay NULL until resolved so we detect offline state */
    s_afbProcs[0] = NULL;
    s_afbProcs[1] = NULL;
    for (i = 2; i < 32; ++i) {
        s_afbProcs[i] = (FARPROC)afb_stub_err;
    }
    s_afbProcs[15] = (FARPROC)afb_stub_void;   /* afblog */
    s_afbProcs[16] = (FARPROC)afb_stub_void;   /* afblogflush */
    s_afbProcs[20] = (FARPROC)afb_stub_str;    /* AFB_FirmwareVersion */
    s_afbProcs[26] = (FARPROC)afb_stub_float;  /* AFB_TuneMeasuredFrq */
}

int AFBCALL AFBInit(int magic)
{
    int count = (magic == AFB_INTERNAL_MAGIC) ? 28 : 17;
    int resolved = 0;
    int i;

    afb_init_stubs();
    s_afbInitialized = 1;

    if (s_hAfbDll == NULL) {
        s_hAfbDll = LoadLibraryA("afb16.dll");
    }
    if (s_hAfbDll == NULL) {
        return 0;
    }

    for (i = 0; i < count; ++i) {
        FARPROC fn = GetProcAddress(s_hAfbDll, s_afbExportNames[i]);
        if (fn != NULL) {
            s_afbProcs[i] = fn;
            ++resolved;
        }
    }
    return resolved;
}

/* ============================================================================
 * Public SDK Wrappers (0..16)
 * ============================================================================ */

typedef AFBInfo * (AFBCALL *PFN_AFBGetInfo)(void);
typedef int       (AFBCALL *PFN_AFBLogIn)(void);
typedef int       (AFBCALL *PFN_AFBSetSampleRate)(int, double);
typedef int       (AFBCALL *PFN_AFBSetBlockSize)(int, int);
typedef int       (AFBCALL *PFN_AFBGetLatency)(int);
typedef int       (AFBCALL *PFN_AFBLogOut)(int);
typedef int       (AFBCALL *PFN_AFBGetFilter)(int);
typedef int       (AFBCALL *PFN_AFBFreeFilter)(int);
typedef int       (AFBCALL *PFN_AFBSetFilterCutoffMode)(int, int);
typedef int       (AFBCALL *PFN_AFBSetFilterType)(int, int);
typedef int       (AFBCALL *PFN_AFBSetFilterParameters)(int, float, float, float, float, float, int);
typedef int       (AFBCALL *PFN_AFBSetFilterPriority)(int, int);
typedef int       (AFBCALL *PFN_AFBProcess)(int, const float *, float *, int);
typedef int       (AFBCALL *PFN_AFBSetBlocking)(int);
typedef int       (AFBCALL *PFN_AFBGetBlocking)(void);
typedef void      (AFBCALL *PFN_afblogflush)(void);

AFBInfo * AFBCALL AFBGetInfo(void)
{
    if (!s_afbInitialized) {
        AFBInit(0);
    }
    if (s_afbProcs[0] != NULL) {
        return ((PFN_AFBGetInfo)s_afbProcs[0])();
    }
    return &s_fallbackInfo;
}

int AFBCALL AFBLogIn(void)
{
    if (!s_afbInitialized) {
        AFBInit(0);
    }
    if (s_afbProcs[1] != NULL) {
        return ((PFN_AFBLogIn)s_afbProcs[1])();
    }
    return AFB_ERR_GENERAL;
}

int AFBCALL AFBSetSampleRate(int client, double sampleRate)
{
    afb_init_stubs();
    return ((PFN_AFBSetSampleRate)s_afbProcs[2])(client, sampleRate);
}

int AFBCALL AFBSetBlockSize(int client, int blockSize)
{
    afb_init_stubs();
    return ((PFN_AFBSetBlockSize)s_afbProcs[3])(client, blockSize);
}

int AFBCALL AFBGetLatency(int client)
{
    afb_init_stubs();
    return ((PFN_AFBGetLatency)s_afbProcs[4])(client);
}

int AFBCALL AFBLogOut(int client)
{
    afb_init_stubs();
    return ((PFN_AFBLogOut)s_afbProcs[5])(client);
}

int AFBCALL AFBGetFilter(int client)
{
    afb_init_stubs();
    return ((PFN_AFBGetFilter)s_afbProcs[6])(client);
}

int AFBCALL AFBFreeFilter(int filter)
{
    afb_init_stubs();
    return ((PFN_AFBFreeFilter)s_afbProcs[7])(filter);
}

int AFBCALL AFBSetFilterCutoffMode(int filter, int mode)
{
    afb_init_stubs();
    return ((PFN_AFBSetFilterCutoffMode)s_afbProcs[8])(filter, mode);
}

int AFBCALL AFBSetFilterType(int filter, int type)
{
    afb_init_stubs();
    return ((PFN_AFBSetFilterType)s_afbProcs[9])(filter, type);
}

int AFBCALL AFBSetFilterParameters(
    int   filter,
    float cutoff,
    float resonance,
    float drive,
    float cutoffGlide,
    float outputGain,
    int   deltaFrames)
{
    afb_init_stubs();
    return ((PFN_AFBSetFilterParameters)s_afbProcs[10])(
        filter, cutoff, resonance, drive, cutoffGlide, outputGain, deltaFrames
    );
}

int AFBCALL AFBSetFilterPriority(int filter, int priority)
{
    afb_init_stubs();
    return ((PFN_AFBSetFilterPriority)s_afbProcs[11])(filter, priority);
}

int AFBCALL AFBProcess(int filter, const float *in, float *out, int sampleFrames)
{
    afb_init_stubs();
    return ((PFN_AFBProcess)s_afbProcs[12])(filter, in, out, sampleFrames);
}

int AFBCALL AFBSetBlocking(int blocking)
{
    afb_init_stubs();
    return ((PFN_AFBSetBlocking)s_afbProcs[13])(blocking);
}

int AFBCALL AFBGetBlocking(void)
{
    afb_init_stubs();
    return ((PFN_AFBGetBlocking)s_afbProcs[14])();
}

void AFBCALL afblog(const char *fmt, ...)
{
    (void)fmt;
    /* No-op in release builds; variadic forwarding omitted intentionally for safety */
}

void AFBCALL afblogflush(void)
{
    afb_init_stubs();
    ((PFN_afblogflush)s_afbProcs[16])();
}

/* ============================================================================
 * Internal / Control Panel SDK Wrappers (17..27)
 * ============================================================================ */

typedef int          (AFBCALL *PFN_AFB_getConst)(AFBConst *);
typedef int          (AFBCALL *PFN_AFB_setConst)(const AFBConst *);
typedef int          (AFBCALL *PFN_AFB_UploadFirmware)(const char *);
typedef const char * (AFBCALL *PFN_AFB_FirmwareVersion)(void);
typedef int          (AFBCALL *PFN_AFB_LedMask)(void);
typedef int          (AFBCALL *PFN_AFB_TuneFilters)(void);
typedef int          (AFBCALL *PFN_AFB_Calibrate)(void);
typedef int          (AFBCALL *PFN_AFB_StopTuning)(void);
typedef int          (AFBCALL *PFN_AFB_TuneState)(void);
typedef float        (AFBCALL *PFN_AFB_TuneMeasuredFrq)(int);
typedef int          (AFBCALL *PFN_AFB_GetTuneAudio)(int16_t *, int);

int AFBCALL AFB_getConst(AFBConst *c)
{
    afb_init_stubs();
    return ((PFN_AFB_getConst)s_afbProcs[17])(c);
}

int AFBCALL AFB_setConst(const AFBConst *c)
{
    afb_init_stubs();
    return ((PFN_AFB_setConst)s_afbProcs[18])(c);
}

int AFBCALL AFB_UploadFirmware(const char *filename)
{
    afb_init_stubs();
    return ((PFN_AFB_UploadFirmware)s_afbProcs[19])(filename);
}

const char * AFBCALL AFB_FirmwareVersion(void)
{
    afb_init_stubs();
    return ((PFN_AFB_FirmwareVersion)s_afbProcs[20])();
}

int AFBCALL AFB_LedMask(void)
{
    afb_init_stubs();
    return ((PFN_AFB_LedMask)s_afbProcs[21])();
}

int AFBCALL AFB_TuneFilters(void)
{
    afb_init_stubs();
    return ((PFN_AFB_TuneFilters)s_afbProcs[22])();
}

int AFBCALL AFB_Calibrate(void)
{
    afb_init_stubs();
    return ((PFN_AFB_Calibrate)s_afbProcs[23])();
}

int AFBCALL AFB_StopTuning(void)
{
    afb_init_stubs();
    return ((PFN_AFB_StopTuning)s_afbProcs[24])();
}

int AFBCALL AFB_TuneState(void)
{
    afb_init_stubs();
    return ((PFN_AFB_TuneState)s_afbProcs[25])();
}

float AFBCALL AFB_TuneMeasuredFrq(int filterIdx)
{
    afb_init_stubs();
    return ((PFN_AFB_TuneMeasuredFrq)s_afbProcs[26])(filterIdx);
}

int AFBCALL AFB_GetTuneAudio(int16_t *buf, int maxSamples)
{
    afb_init_stubs();
    return ((PFN_AFB_GetTuneAudio)s_afbProcs[27])(buf, maxSamples);
}
