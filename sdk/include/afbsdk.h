/*
 * afbsdk.h - Waldorf AFB16 (Analog Filter Bank 16) C/C++ Software Development Kit
 *
 * Clean-room binary-accurate reconstruction of Waldorf-Music AG's private 2003 SDK
 * (originally distributed exclusively via email to afbsdk@waldorf-music.de).
 *
 * Verified against:
 *   - afb16.dll     (v0.2 / file v1.0.0.1, built 2003-07-18 by Stefan Stenzel)
 *   - afb16.cpl     (Control Panel applet, built 2003-07-18)
 *   - rot.dll       (Waldorf ROT VST plug-in, built 2003-09-13)
 *   - messing.dll   (Waldorf Messing Analog Overdrive VST, built 2003-09-13)
 *   - PPG red.dll   (Waldorf PPG Red v1.21 VSTi, built 2003-09-13)
 *
 * Compatible with both 32-bit (x86) and 64-bit (x64) Windows builds.
 */

#ifndef WALDORF_AFBSDK_H
#define WALDORF_AFBSDK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  define AFBCALL __cdecl
#else
#  define AFBCALL
#endif

/* ============================================================================
 * Constants & Enumerations
 * ============================================================================ */

/* Hardware constants */
#define AFB_NUM_FILTERS             16
#define AFB_MAX_CLIENTS             16
#define AFB_HARDWARE_SAMPLE_RATE    44100.0
#define AFB_MIN_SAMPLE_RATE         8000.0
#define AFB_MAX_SAMPLE_RATE         200000.0
#define AFB_MAX_BLOCK_SIZE          4096
#define AFB_MAX_EVENTS_PER_BLOCK    512

/* USB identifiers (USB 2.0 High-Speed Isochronous) */
#define AFB_USB_VID                 0x12E6
#define AFB_USB_PID                 0x0012
/* {8C060166-C600-455E-AA05-6F6019BB58DA} */
#define AFB_DEVICE_INTERFACE_GUID_STR "{8C060166-C600-455E-AA05-6F6019BB58DA}"

/* Unlock magic passed to AFBInit() by afb16.cpl to bind the 11 internal
 * calibration, tuning, LED, and firmware functions (Stefan Stenzel's birthday:
 * 16 November 1964 -> 0x16111964). Pass 0 for normal SDK client usage. */
#define AFB_INTERNAL_MAGIC          0x16111964

/* Return / Error Codes */
typedef enum AFBError {
    AFB_OK                  =  0,   /* Success */
    AFB_ERR_GENERAL         = -1,   /* DLL not loaded, driver absent, or USB stream stopped */
    AFB_ERR_NO_FREE_FILTER  = -2,   /* All 16 hardware filters are locked at priority >= 14 */
    AFB_ERR_MAX_CLIENTS     = -3,   /* All 16 client slots in "afbmem" are full */
    AFB_ERR_INVALID_CLIENT  = -4,   /* Client handle is invalid or already logged out */
    AFB_ERR_INVALID_FILTER  = -5,   /* Filter handle is invalid or already freed */
    AFB_ERR_OUT_OF_RANGE    = -8,   /* Sample rate, block size, or deltaFrames out of range */
    AFB_ERR_FILTER_STOLEN   = -9    /* Filter was stolen by another AFBGetFilter() call (after click-free fadeout) */
} AFBError;

/* Cutoff Frequency Mode for AFBSetFilterCutoffMode() */
typedef enum AFBCutoffMode {
    AFB_CUTOFF_SEMITONES    = 0,    /* Linear MIDI note pitch (69.0f = 440.0 Hz; 21.0f = 27.5 Hz) */
    AFB_CUTOFF_HZ           = 1     /* Frequency in Hz (e.g., 12.29f .. 20000.0f; default in Waldorf VSTs) */
} AFBCutoffMode;

/* Analog Lowpass Filter Slope for AFBSetFilterType() */
typedef enum AFBFilterType {
    AFB_FILTER_24DB         = 0,    /* 4-pole 24 dB/octave resonant lowpass (hardware power-on default) */
    AFB_FILTER_12DB         = 1     /* 2-pole 12 dB/octave resonant lowpass (sets relay/switch bit in USB OUT) */
} AFBFilterType;

/* Voice Allocation Priority for AFBSetFilterPriority() */
typedef enum AFBPriority {
    AFB_PRIORITY_RELEASE    = 0,    /* Priority 0 immediately calls AFBFreeFilter(filter) */
    AFB_PRIORITY_LOWEST     = 1,    /* Stealable: lowest priority stolen first (oldest first on tie) */
    AFB_PRIORITY_DEFAULT    = 13,   /* Default priority assigned by AFBGetFilter() */
    AFB_PRIORITY_LOCKED     = 14,   /* Non-stealable: AFBGetFilter() will never steal priority 14 or 15 */
    AFB_PRIORITY_MAX        = 15
} AFBPriority;

/* Tuning / Calibration State returned by AFB_TuneState() */
typedef enum AFBTuneState {
    AFB_TUNE_IDLE           = 0,    /* Normal audio operation */
    AFB_TUNE_CALIBRATING    = 1,    /* Sweeping the 32 8-bit serial trimpot DACs */
    AFB_TUNE_STEP_1         = 2,    /* Tuning target 27.50 Hz   (MIDI 21) */
    AFB_TUNE_STEP_2         = 3,    /* Tuning target 69.30 Hz   (MIDI 37) */
    AFB_TUNE_STEP_3         = 4,    /* Tuning target 174.61 Hz  (MIDI 53) */
    AFB_TUNE_STEP_4         = 5,    /* Tuning target 440.00 Hz  (MIDI 69) */
    AFB_TUNE_STEP_5         = 6,    /* Tuning target 1108.73 Hz (MIDI 85) */
    AFB_TUNE_STEP_6         = 7,    /* Tuning target 2793.83 Hz (MIDI 101) */
    AFB_TUNE_STEP_7         = 8     /* Tuning target 7040.00 Hz (MIDI 117) */
} AFBTuneState;

/* Handle inspection helpers
 * Client handles have format: 0x0AFB0000 | ((seq & 0xFFF) << 4) | (slot & 0xF)
 * Filter handles have format: 0x1AFB0000 | ((seq & 0xFFF) << 4) | (channel & 0xF) */
#define AFB_IS_VALID_HANDLE(h)      ((h) >= 0)
#define AFB_CLIENT_SLOT(client)     ((client) & 0x0F)
#define AFB_FILTER_CHANNEL(filter)  ((filter) & 0x0F)

/* ============================================================================
 * Data Structures
 * ============================================================================ */

#pragma pack(push, 4)

/* Returned by AFBGetInfo().
 * Size is 40 bytes (0x28) on 32-bit x86 (matching afb16.dll 0x10012120)
 * and 64 bytes on 64-bit x64 due to natural pointer alignment. */
typedef struct AFBInfo {
    const char *dllVersion;         /* +0x00: e.g. "0.2" (or "1.0" when DLL not present) */
    const char *driverVersion;      /* +0x04: e.g. "1.0", "2.0-WinUSB", "none", or "not present" */
    const char *firmwareVersion;    /* +0x08: e.g. "0.2" (or "-" when DLL not present) */
    int32_t     apiRevision;        /* +0x0C: 0 in afb16.dll, 1 in offline afblib stub */
    int32_t     numFilters;         /* +0x10: 16 when AFB16 USB streaming is active, 0 if offline! */
    void       *sharedMem;          /* +0x14: Base pointer to "afbmem" shared memory section */
    int32_t     sharedMemSize;      /* +0x18: Size of "afbmem" (0x183EA8 = 1,588,904 bytes) */
#if defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
    int32_t     _pad0;
#endif
    void       *dmaBuffer;          /* +0x1C: Base pointer to USB Isochronous ringbuffer */
    int32_t     dmaBufferSize;      /* +0x20: Size of DMA ringbuffer (0x1860D0 = 1,597,648 bytes) */
    int32_t     processCount;       /* +0x24: Number of attached processes using afb16.dll */
} AFBInfo;

/* Per-filter calibration & tuning record stored in HKLM\Software\Waldorf\AFB16\Filter1..Filter16
 * Exact binary size: 64 bytes (0x40). */
typedef struct AFBFilterAdjust {
    /* 12-point piecewise-linear 16-bit DAC lookup table spaced every 16 semitones:
     *   [0..1] : Extrapolated sub-audio points (MIDI -11, MIDI 5)
     *   [2]    : MIDI 21  (27.50 Hz)   - factory default 0x1128
     *   [3]    : MIDI 37  (69.30 Hz)   - factory default 0x25A2
     *   [4]    : MIDI 53  (174.61 Hz)  - factory default 0x3A1C
     *   [5]    : MIDI 69  (440.00 Hz)  - factory default 0x4E96
     *   [6]    : MIDI 85  (1108.73 Hz) - factory default 0x6310
     *   [7]    : MIDI 101 (2793.83 Hz) - factory default 0x778A
     *   [8]    : MIDI 117 (7040.00 Hz) - factory default 0x8C04
     *   [9..11]: Extrapolated ultrasonic points (+16, +32, +48 semitones) */
    uint16_t    cutoffDac[12];      /* +0x00 .. +0x17 (24 bytes) */
    uint16_t    resonanceOffset;    /* +0x18 */
    uint16_t    resonanceScale;     /* +0x1A */
    uint8_t     trimPotA;           /* +0x1C: 8-bit serial trimpot DAC A (factory default 0x80) */
    uint8_t     trimPotB;           /* +0x1D: 8-bit serial trimpot DAC B (factory default 0x80) */
    uint8_t     flags;              /* +0x1E */
    uint8_t     reserved0;          /* +0x1F */
    uint8_t     reserved1[32];      /* +0x20 .. +0x3F (padding to 64 bytes) */
} AFBFilterAdjust;

/* Global configuration & calibration block used by AFB_getConst() / AFB_setConst().
 * Exact binary size: 1,056 bytes (0x420 = 264 dwords). */
typedef struct AFBConst {
    int32_t         version;        /* +0x00: Struct version (default 1) */
    uint32_t        lastTuneTime;   /* +0x04: Unix time_t of last tuning run */
    int32_t         latency;        /* +0x08: USB buffer latency parameter (default 0x40 = 64 -> 32 ms) */
    int32_t         lookAhead;      /* +0x0C: Parameter lookahead flag (default 1) */
    int32_t         debug;          /* +0x10: Debug / firmware flags (default 0; bit 2 = serial dialog) */
    int32_t         reserved[3];    /* +0x14 .. +0x1F */
    AFBFilterAdjust filter[16];     /* +0x20 .. +0x41F (16 * 64 = 1,024 bytes) */
} AFBConst;

#pragma pack(pop)

/* Compile-time layout verification */
typedef char afb_assert_filter_adjust_size[(sizeof(AFBFilterAdjust) == 64) ? 1 : -1];
typedef char afb_assert_const_size[(sizeof(AFBConst) == 1056) ? 1 : -1];

/* ============================================================================
 * Loader Entry Point (implemented in afblib.c)
 * ============================================================================ */

/* Dynamically loads "afb16.dll" and resolves API function pointers.
 *   magic == 0                  : Resolves the 17 public SDK functions.
 *   magic == AFB_INTERNAL_MAGIC : Resolves all 28 public + internal functions.
 * Returns the number of resolved functions (17 or 28), or 0 if afb16.dll is absent.
 * Note: AFBGetInfo() and AFBLogIn() automatically invoke AFBInit(0) on first call. */
int AFBCALL AFBInit(int magic);

/* ============================================================================
 * Public SDK API (17 Functions - Available to All VSTs & Host Applications)
 * ============================================================================ */

/* 1. Query driver/firmware versions and hardware presence.
 *    Check (AFBGetInfo()->numFilters > 0) to determine if an AFB16 is connected and streaming. */
AFBInfo * AFBCALL AFBGetInfo(void);

/* 2. Register a new client instance (e.g., one VST plug-in instance).
 *    Defaults client sampleRate to 44100.0 Hz and blockSize to 1024 frames.
 *    Returns client handle (>= 0) or negative AFBError (-1, -3). */
int AFBCALL AFBLogIn(void);

/* 3. Set host audio sample rate for this client in Hz [8000.0 .. 200000.0].
 *    Configures polyphase windowed-sinc sample rate converters between host rate and 44.1 kHz. */
int AFBCALL AFBSetSampleRate(int client, double sampleRate);

/* 4. Set host audio processing block size in sample frames [0 .. 4096]. */
int AFBCALL AFBSetBlockSize(int client, int blockSize);

/* 5. Return total round-trip USB + SRC + lookahead latency in host sample frames,
 *    suitable for reporting directly to VST setInitialDelay(). */
int AFBCALL AFBGetLatency(int client);

/* 6. Unregister a client instance and automatically release any filters it still owns. */
int AFBCALL AFBLogOut(int client);

/* 7. Allocate one of the 16 hardware analog filters for this client.
 *    Allocates an idle filter first, or steals the oldest filter with lowest priority (< 14)
 *    with automatic click-free fadeout for the previous owner.
 *    Returns filter handle (>= 0) or negative AFBError (-1, -2, -4). */
int AFBCALL AFBGetFilter(int client);

/* 8. Release a previously allocated hardware analog filter back to the pool. */
int AFBCALL AFBFreeFilter(int filter);

/* 9. Select cutoff parameter units for AFBSetFilterParameters():
 *    mode = AFB_CUTOFF_SEMITONES (0) or AFB_CUTOFF_HZ (1). */
int AFBCALL AFBSetFilterCutoffMode(int filter, int mode);

/* 10. Select analog lowpass filter slope:
 *     type = AFB_FILTER_24DB (0 = 24 dB/oct) or AFB_FILTER_12DB (1 = 12 dB/oct). */
int AFBCALL AFBSetFilterType(int filter, int type);

/* 11. Queue a sample-accurate analog filter & overdrive VCA parameter update:
 *     - cutoff      : MIDI note (mode 0) or Hz 12.29..20000.0 (mode 1)
 *     - resonance   : 0.0f .. 1.0f (self-oscillation begins around 0.78f .. 0.89f)
 *     - drive       : 0.0f .. 1.0f (0.0f = unity VCA gain, 1.0f = +54 dB analog VCA overdrive)
 *     - cutoffGlide : 0.0f .. 0.99f (0.0f = instant step, higher = smoother 1-pole per-ms glide)
 *     - outputGain  : 0.0f .. 1.0f (post-return digital gain scalar, typically 1.0f)
 *     - deltaFrames : sample offset within the upcoming AFBProcess() block [0 .. blockSize-1] */
int AFBCALL AFBSetFilterParameters(
    int   filter,
    float cutoff,
    float resonance,
    float drive,
    float cutoffGlide,
    float outputGain,
    int   deltaFrames
);

/* 12. Set voice-stealing priority [0 .. 15] for this filter:
 *     0 = free immediately, 1..13 = stealable (13 default), 14..15 = locked/non-stealable. */
int AFBCALL AFBSetFilterPriority(int filter, int priority);

/* 13. Process `sampleFrames` of mono 32-bit float audio (-1.0f .. +1.0f) through the hardware
 *     analog filter and overdrive VCA. `in` and `out` may point to the same buffer.
 *     Returns AFB_OK (0), AFB_ERR_FILTER_STOLEN (-9), AFB_ERR_INVALID_FILTER (-5), or -1. */
int AFBCALL AFBProcess(int filter, const float *in, float *out, int sampleFrames);

/* 14. Enable (1) or disable (0) real-time wall-clock throttling inside AFBProcess().
 *     Set blocking = 1 during DAW offline rendering/bounce (VST kVstProcessLevelOffline == 4)
 *     so the host does not overrun the real-time USB 2.0 analog hardware pipeline.
 *     Returns previous blocking state. */
int AFBCALL AFBSetBlocking(int blocking);

/* 15. Query current offline-bounce blocking flag (0 or 1). */
int AFBCALL AFBGetBlocking(void);

/* 16. Diagnostic printf logger (no-op in release afb16.dll). */
void AFBCALL afblog(const char *fmt, ...);

/* 17. Flush diagnostic log (no-op in release afb16.dll). */
void AFBCALL afblogflush(void);

/* ============================================================================
 * Private / Control Panel API (11 Functions - Require AFBInit(AFB_INTERNAL_MAGIC))
 * ============================================================================ */

/* 18. Read calibration/latency constants from HKLM\Software\Waldorf\AFB16 (returns 1=reg, 2=defaults). */
int AFBCALL AFB_getConst(AFBConst *c);

/* 19. Save calibration/latency constants to registry and live shared memory. */
int AFBCALL AFB_setConst(const AFBConst *c);

/* 20. Upload a microcontroller/FPGA firmware image (.afb, up to 16 KB) over Isoch OUT Pipe 0. */
int AFBCALL AFB_UploadFirmware(const char *filename);

/* 21. Query live firmware version string from USB String Descriptor 4. */
const char * AFBCALL AFB_FirmwareVersion(void);

/* 22. Return front-panel LED bitmask: (0x10000 | 16-bit active filter mask) when online, 0 if offline. */
int AFBCALL AFB_LedMask(void);

/* 23. Start background 7-point self-oscillation filter tuning across all 16 analog filters. */
int AFBCALL AFB_TuneFilters(void);

/* 24. Start background 32-trimpot DAC DC/gain calibration across all 16 analog filters. */
int AFBCALL AFB_Calibrate(void);

/* 25. Abort active tuning or calibration thread and restore previous AFBConst snapshot. */
int AFBCALL AFB_StopTuning(void);

/* 26. Return current AFBTuneState (0 = idle, 1 = calibrating, 2..8 = tuning step 1..7). */
int AFBCALL AFB_TuneState(void);

/* 27. Return live measured self-oscillation frequency in Hz for filter [0..15] during tuning. */
float AFBCALL AFB_TuneMeasuredFrq(int filterIdx);

/* 28. Copy up to `maxSamples` of 16-bit PCM tuning monitor audio for Control Panel scope/audition. */
int AFBCALL AFB_GetTuneAudio(int16_t *buf, int maxSamples);

#ifdef __cplusplus
}
#endif

#endif /* WALDORF_AFBSDK_H */
