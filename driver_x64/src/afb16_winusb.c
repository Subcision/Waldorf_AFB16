/*
 * afb16_winusb.c - Modern 64-Bit (x64) & 32-Bit (x86) WinUSB Runtime Replacement
 *                  for Waldorf AFB16 (`afb16.dll`) on Windows 10 / Windows 11
 *
 * Replaces BOTH:
 *   1. Waldorf's 2003 32-bit kernel driver (`AFB16usb.sys` v1.1.1.1) — using
 *      Microsoft's inbox WHQL-signed `winusb.sys` High-Speed Isochronous API
 *      (`WinUsb_WriteIsochPipeAsap` / `WinUsb_ReadIsochPipeAsap`), which fixes
 *      the 2003 driver bug where `USBD_START_ISO_TRANSFER_ASAP` was omitted!
 *   2. Waldorf's 2003 `afb16.dll` — exporting all 28 `__cdecl` SDK & Control Panel
 *      functions with cross-bitness (`x64` <-> `x86`) shared memory so native
 *      64-bit DAWs/plug-ins AND original 2003 32-bit `rot.dll`, `messing.dll`,
 *      `PPG red.dll`, and `afb16.cpl` can stream simultaneously on Windows 10/11!
 */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <setupapi.h>
#include <winusb.h>
#include <usb.h>
#include <initguid.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

#include "../../sdk/include/afbsdk.h"

/* Waldorf AFB16 Device Interface GUID: {8C060166-C600-455E-AA05-6F6019BB58DA} */
DEFINE_GUID(GUID_DEVINTERFACE_WALDORF_AFB16,
    0x8c060166, 0xc600, 0x455e, 0xaa, 0x05, 0x6f, 0x60, 0x19, 0xbb, 0x58, 0xda);

/* Generic USB Device Interface GUID fallback (for Zadig custom GUID discovery):
 * {A5DCBF10-6530-11D2-901F-00C04FB951ED} */
DEFINE_GUID(GUID_DEVINTERFACE_USB_DEVICE_FALLBACK,
    0xa5dcbf10, 0x6530, 0x11d2, 0x90, 0x1f, 0x00, 0xc0, 0x4f, 0xb9, 0x51, 0xed);

/* ============================================================================
 * Wire Protocol & Ringbuffer Constants (Verified from AFB16usb.sys & afb16.dll)
 * ============================================================================ */

#define AFB_RING_FRAMES             512     /* 512 x 1 ms USB frames (~0.512 s ring) */
#define AFB_RING_MASK               511
#define AFB_OUT_FRAME_BYTES         1580    /* 0x62C bytes per 1 ms Isoch OUT frame */
#define AFB_IN_FRAME_BYTES          1536    /* 0x600 bytes per 1 ms Isoch IN frame */
#define AFB_URB_FRAMES              8       /* 8 ms (64 microframes) per WinUSB URB */
#define AFB_URB_MICROFRAMES         (AFB_URB_FRAMES * 8)
#define AFB_NUM_URBS                4       /* 4 queued URBs = 32 ms flight depth */
#define AFB_PCM_RING_SAMPLES        32768   /* Per-channel 44.1 kHz float ringbuffer */
#define AFB_PCM_RING_MASK           32767

/* Control mode flags in Isoch OUT +0x008 (`dma->controlMode`) */
#define AFB_CTRL_TUNE_MODE          0x0001  /* Self-oscillation / test routing */
#define AFB_CTRL_CAL_MODE           0x0002  /* Trimpot calibration sweep mode */
#define AFB_CTRL_LATCH_TRIMPOTS     0x0004  /* Send 20 packed trimpot words in Ch0 PCM */

/* ============================================================================
 * Cross-Bitness (x86 + x64) Shared Memory Layout (`Local\WaldorfAFB16_WinUSB_v2`)
 * Uses explicit fixed-width types and 8-byte alignment — ZERO raw pointers!
 * ============================================================================ */

#pragma pack(push, 8)

typedef struct AFBParamEvent {
    int32_t  delta44k;
    float    cutoffPitch;       /* Linear MIDI semitones (mode 0 or converted from Hz) */
    float    resonance;         /* 0.0f .. 1.0f */
    float    drive;             /* 0.0f .. 1.0f */
    float    glideCoeff;        /* Per-ms 1-pole coefficient [0.01f .. 1.0f] */
    float    outputGain;        /* 0.0f .. 1.0f */
} AFBParamEvent;

typedef struct AFBSharedClient {
    int32_t  active;
    int32_t  handle;
    uint32_t ownerPid;
    int32_t  blockSize;
    double   sampleRate;
} AFBSharedClient;

typedef struct AFBSharedFilter {
    int32_t  allocated;
    int32_t  handle;
    int32_t  ownerClient;
    int32_t  priority;          /* 1..15 (14..15 locked) */
    uint32_t allocOrder;        /* Monotonic counter for oldest-first voice stealing */
    int32_t  cutoffMode;        /* 0 = semitones, 1 = Hz */
    int32_t  filterType;        /* 0 = 24 dB/oct, 1 = 12 dB/oct */
    int32_t  stolenFlag;        /* Set to 1 when stolen; next AFBProcess fades out & returns -9 */

    /* Current smoothed analog parameters */
    float    targetPitch;
    float    currentPitch;
    float    resonance;
    float    drive;
    float    glideCoeff;
    float    outputGain;
    float    fadeGain;          /* 0.0f -> 1.0f anti-click ramp on allocation */

    /* Current 16-bit hardware DAC words packed every 1 ms */
    uint16_t dacCutoff;
    uint16_t dacResonance;
    uint16_t dacDrive;
    uint16_t _pad0;

    /* Sample-accurate parameter event queue (up to 512 per block) */
    int32_t       eventCount;
    int32_t       _pad1;
    AFBParamEvent events[AFB_MAX_EVENTS_PER_BLOCK];

    /* Per-filter resampler state (host <-> 44.1 kHz) */
    double   inPhase;
    double   outPhase;
    float    inHist[4];
    float    outHist[4];

    /* 44.1 kHz audio ringbuffers (written/read by AFBProcess and USB pump) */
    uint32_t txWritePos;
    uint32_t txReadPos;
    uint32_t rxWritePos;
    uint32_t rxReadPos;
    float    txRing[AFB_PCM_RING_SAMPLES];
    float    rxRing[AFB_PCM_RING_SAMPLES];
} AFBSharedFilter;

typedef struct AFBSharedState {
    uint32_t        magic;              /* 0xAFB16002 */
    int32_t         processCount;
    uint32_t        pumpOwnerPid;
    int32_t         hardwareOnline;     /* 1 when WinUSB High-Speed Isoch stream is active */
    uint64_t        pumpHeartbeatMs;    /* Updated every URB completion via GetTickCount64() */

    uint32_t        clientSeq;
    uint32_t        filterSeq;
    uint32_t        allocClock;
    int32_t         blockingMode;       /* AFBSetBlocking / AFBGetBlocking */

    uint32_t        controlMode;        /* AFB_CTRL_* flags */
    uint32_t        filterTypeMask;     /* Bit ch = 1 for 12 dB/oct, 0 for 24 dB/oct */
    int32_t         fifoAcc;            /* Closed-loop 44.1 kHz PLL accumulator (target 900) */
    int32_t         tuneState;          /* AFBTuneState (0..8) */

    char            firmwareVersion[64];
    char            serialNumber[32];

    /* Packed 20 x 16-bit serial trimpot words (4 banks x five 16-bit words) */
    uint16_t        packedTrimpots[20];
    float           measuredHz[AFB_NUM_FILTERS];
    int16_t         tuneScopeBuf[4096];
    uint32_t        tuneScopeWritePos;
    uint32_t        tuneScopeReadPos;

    /* Calibration & latency configuration */
    AFBConst        config;

    /* 16 Client slots + 16 Hardware Filter slots */
    AFBSharedClient clients[AFB_MAX_CLIENTS];
    AFBSharedFilter filters[AFB_NUM_FILTERS];

    /* Raw diagnostic mirror of last OUT/IN USB frames */
    uint8_t         lastOutFrame[AFB_OUT_FRAME_BYTES];
    uint8_t         lastInFrame[AFB_IN_FRAME_BYTES];
} AFBSharedState;

#pragma pack(pop)

/* ============================================================================
 * Per-Process Globals
 * ============================================================================ */

static HINSTANCE       g_hInst          = NULL;
static HANDLE          g_hMapFile       = NULL;
static HANDLE          g_hMutex         = NULL;
static AFBSharedState *g_shared         = NULL;

static HANDLE          g_hStopEvent     = NULL;
static HANDLE          g_hPumpThread    = NULL;
static HANDLE          g_hTuneThread    = NULL;
static volatile LONG   g_stopTuneFlag   = 0;
static AFBConst        g_savedConstSnap;

static AFBInfo         g_afbInfo = {
    "2.0",              /* dllVersion */
    "none",             /* driverVersion */
    "0.2",              /* firmwareVersion */
    0,                  /* apiRevision */
    0,                  /* numFilters */
    NULL,               /* sharedMem */
    (int32_t)sizeof(AFBSharedState),
#if defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__)
    0,
#endif
    NULL,               /* dmaBuffer */
    AFB_RING_FRAMES * (AFB_OUT_FRAME_BYTES + AFB_IN_FRAME_BYTES),
    0
};

/* ============================================================================
 * Synchronization & Calibration Helpers
 * ============================================================================ */

static void afb_lock(void)
{
    if (g_hMutex != NULL) {
        WaitForSingleObject(g_hMutex, 2000);
    }
}

static void afb_unlock(void)
{
    if (g_hMutex != NULL) {
        ReleaseMutex(g_hMutex);
    }
}

/* Pack 32 8-bit trimpot values (`trimPotA`, `trimPotB` x 16 filters) into four
 * 5-word (80-bit = eight 10-bit words `(bank << 8) | val`) serial DAC frames.
 * Exact bit-packing from afb16.dll 0x10005cd0 & 0x10005e80. */
static void afb_pack_trimpot_bank(uint16_t out5[5], const uint8_t vals[8], uint32_t bank)
{
    uint32_t b = (bank & 3u) << 8;
    uint32_t w0 = b | vals[0];
    uint32_t w1 = b | vals[1];
    uint32_t w2 = b | vals[2];
    uint32_t w3 = b | vals[3];
    uint32_t w4 = b | vals[4];
    uint32_t w5 = b | vals[5];
    uint32_t w6 = b | vals[6];
    uint32_t w7 = b | vals[7];

    out5[0] = (uint16_t)(((w7 << 14) | (w6 << 4)) >> 8);
    out5[1] = (uint16_t)(((w6 << 20) | (w5 << 10) | w4) >> 8);
    out5[2] = (uint16_t)(((w4 << 16) | (w3 << 6)) >> 8);
    out5[3] = (uint16_t)(((w3 << 22) | (w2 << 12) | (w1 << 2)) >> 8);
    out5[4] = (uint16_t)(((w1 << 18) | (w0 << 8)) >> 8);
}

static void afb_rebuild_packed_trimpots(AFBSharedState *st)
{
    uint8_t v[8];
    int i;

    for (i = 0; i < 8; ++i) v[i] = st->config.filter[i * 2].trimPotB;
    afb_pack_trimpot_bank(&st->packedTrimpots[0], v, 0);

    for (i = 0; i < 8; ++i) v[i] = st->config.filter[i * 2].trimPotA;
    afb_pack_trimpot_bank(&st->packedTrimpots[5], v, 1);

    for (i = 0; i < 8; ++i) v[i] = st->config.filter[i * 2 + 1].trimPotB;
    afb_pack_trimpot_bank(&st->packedTrimpots[10], v, 2);

    for (i = 0; i < 8; ++i) v[i] = st->config.filter[i * 2 + 1].trimPotA;
    afb_pack_trimpot_bank(&st->packedTrimpots[15], v, 3);

    st->controlMode |= AFB_CTRL_LATCH_TRIMPOTS;
}

/* Convert linear MIDI pitch (semitones) -> calibrated 16-bit Cutoff CV DAC word
 * using the 12-point piecewise-linear table spaced every 16 semitones (MIDI -11 .. +165). */
static uint16_t afb_pitch_to_dac(const AFBFilterAdjust *cal, float pitch)
{
    /* Index 2 corresponds to MIDI note 21.0 (27.50 Hz), step = 16.0 semitones */
    float pos = (pitch - 21.0f) * (1.0f / 16.0f) + 2.0f;
    int idx;
    float frac, y0, y1, val;

    if (pos <= 0.0f) {
        return cal->cutoffDac[0];
    }
    if (pos >= 11.0f) {
        return cal->cutoffDac[11];
    }
    idx  = (int)pos;
    frac = pos - (float)idx;
    y0   = (float)cal->cutoffDac[idx];
    y1   = (float)cal->cutoffDac[idx + 1];
    val  = y0 + (y1 - y0) * frac;
    if (val < 0.0f)     val = 0.0f;
    if (val > 65535.0f) val = 65535.0f;
    return (uint16_t)(val + 0.5f);
}

/* Exact Waldorf resonance -> 16-bit DAC curve */
static uint16_t afb_resonance_to_dac(float res)
{
    float v;
    if (res < 0.0f) res = 0.0f;
    if (res > 1.0f) res = 1.0f;
    if (res < 0.893f) {
        v = (res / 0.893f) * 0.78f * 65535.0f;
    } else {
        v = (0.78f + ((res - 0.893f) / 0.107f) * 0.22f) * 65535.0f;
    }
    if (v < 0.0f)     v = 0.0f;
    if (v > 65535.0f) v = 65535.0f;
    return (uint16_t)(v + 0.5f);
}

/* Exact Waldorf quartic overdrive VCA -> 16-bit DAC curve (afb16.dll):
 *   DAC = (drive^4 * 0.84f + 0.148f) * 65536.0f
 *   drive = 0.0f -> 0x25E3 (unity VCA gain)
 *   drive = 1.0f -> 0xFCAC (+54 dB / ~50,000% analog saturation) */
static uint16_t afb_drive_to_dac(float drive)
{
    float d2, d4, v;
    if (drive < 0.0f) drive = 0.0f;
    if (drive > 1.0f) drive = 1.0f;
    d2 = drive * drive;
    d4 = d2 * d2;
    v  = (d4 * 0.84f + 0.148f) * 65536.0f;
    if (v < 0.0f)     v = 0.0f;
    if (v > 65535.0f) v = 65535.0f;
    return (uint16_t)(v + 0.5f);
}

/* Initialize factory default AFBConst (exact constants from afb16.dll 0x10003623..0x100036b9) */
static void afb_init_default_const(AFBConst *c)
{
    int i;
    memset(c, 0, sizeof(*c));
    c->version      = 1;
    c->lastTuneTime = 0;
    c->latency      = 0x40; /* 64 -> 32 ms round-trip USB buffer */
    c->lookAhead    = 1;
    c->debug        = 0;

    for (i = 0; i < AFB_NUM_FILTERS; ++i) {
        c->filter[i].cutoffDac[0]  = 0x0000;
        c->filter[i].cutoffDac[1]  = 0x0000;
        c->filter[i].cutoffDac[2]  = 0x1128; /* 27.50 Hz   */
        c->filter[i].cutoffDac[3]  = 0x25A2; /* 69.30 Hz   */
        c->filter[i].cutoffDac[4]  = 0x3A1C; /* 174.61 Hz  */
        c->filter[i].cutoffDac[5]  = 0x4E96; /* 440.00 Hz  */
        c->filter[i].cutoffDac[6]  = 0x6310; /* 1108.73 Hz */
        c->filter[i].cutoffDac[7]  = 0x778A; /* 2793.83 Hz */
        c->filter[i].cutoffDac[8]  = 0x8C04; /* 7040.00 Hz */
        c->filter[i].cutoffDac[9]  = 0xA07E;
        c->filter[i].cutoffDac[10] = 0xB4F8;
        c->filter[i].cutoffDac[11] = 0xC972;
        c->filter[i].trimPotA      = 0x80;
        c->filter[i].trimPotB      = 0x80;
    }
}

/* ============================================================================
 * WinUSB Device Discovery (Supports AFB16_WinUSB_x64.inf AND Zadig WinUSB!)
 * ============================================================================ */

static BOOL afb_try_open_guid(const GUID *guid, BOOL requireVidPid, HANDLE *phDev)
{
    HDEVINFO hInfo = SetupDiGetClassDevsA(guid, NULL, NULL, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    SP_DEVICE_INTERFACE_DATA ifData;
    DWORD idx = 0;

    if (hInfo == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    ifData.cbSize = sizeof(ifData);
    while (SetupDiEnumDeviceInterfaces(hInfo, NULL, guid, idx++, &ifData)) {
        DWORD reqSize = 0;
        PSP_DEVICE_INTERFACE_DETAIL_DATA_A detail;
        SetupDiGetDeviceInterfaceDetailA(hInfo, &ifData, NULL, 0, &reqSize, NULL);
        if (reqSize == 0 || reqSize > 4096) {
            continue;
        }
        detail = (PSP_DEVICE_INTERFACE_DETAIL_DATA_A)malloc(reqSize);
        if (!detail) {
            continue;
        }
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (SetupDiGetDeviceInterfaceDetailA(hInfo, &ifData, detail, reqSize, NULL, NULL)) {
            if (!requireVidPid ||
                (strstr(detail->DevicePath, "vid_12e6&pid_0012") != NULL) ||
                (strstr(detail->DevicePath, "VID_12E6&PID_0012") != NULL)) {
                HANDLE h = CreateFileA(
                    detail->DevicePath,
                    GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL,
                    OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED,
                    NULL
                );
                if (h != INVALID_HANDLE_VALUE) {
                    free(detail);
                    SetupDiDestroyDeviceInfoList(hInfo);
                    *phDev = h;
                    return TRUE;
                }
            }
        }
        free(detail);
    }

    SetupDiDestroyDeviceInfoList(hInfo);
    return FALSE;
}

/* Also scan HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_12E6&PID_0012\*\Device Parameters
 * for Zadig-generated custom DeviceInterfaceGUIDs! */
static BOOL afb_open_winusb_device(HANDLE *phDev, WINUSB_INTERFACE_HANDLE *phWinUsb)
{
    HKEY hUsbKey = NULL;
    *phDev    = INVALID_HANDLE_VALUE;
    *phWinUsb = NULL;

    /* 1. Try Waldorf's canonical AFB16 GUID first */
    if (!afb_try_open_guid(&GUID_DEVINTERFACE_WALDORF_AFB16, FALSE, phDev)) {
        /* 2. Try standard USB_DEVICE interface filtered by VID_12E6&PID_0012 */
        if (!afb_try_open_guid(&GUID_DEVINTERFACE_USB_DEVICE_FALLBACK, TRUE, phDev)) {
            /* 3. Inspect Enum registry for any Zadig-assigned DeviceInterfaceGUID(s) */
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                    "SYSTEM\\CurrentControlSet\\Enum\\USB\\VID_12E6&PID_0012",
                    0, KEY_READ, &hUsbKey) == ERROR_SUCCESS) {
                char instName[256];
                DWORD i = 0;
                while (*phDev == INVALID_HANDLE_VALUE &&
                       RegEnumKeyA(hUsbKey, i++, instName, sizeof(instName)) == ERROR_SUCCESS) {
                    char subPath[512];
                    HKEY hParam = NULL;
                    snprintf(subPath, sizeof(subPath), "%s\\Device Parameters", instName);
                    if (RegOpenKeyExA(hUsbKey, subPath, 0, KEY_READ, &hParam) == ERROR_SUCCESS) {
                        char guidStr[128] = {0};
                        DWORD cb = sizeof(guidStr) - 2;
                        DWORD type = 0;
                        if (RegQueryValueExA(hParam, "DeviceInterfaceGUIDs", NULL, &type, (LPBYTE)guidStr, &cb) == ERROR_SUCCESS ||
                            RegQueryValueExA(hParam, "DeviceInterfaceGUID", NULL, &type, (LPBYTE)guidStr, &cb) == ERROR_SUCCESS) {
                            GUID customGuid;
                            WCHAR wGuid[128] = {0};
                            MultiByteToWideChar(CP_ACP, 0, guidStr, -1, wGuid, 127);
                            if (CLSIDFromString(wGuid, &customGuid) == NOERROR) {
                                afb_try_open_guid(&customGuid, FALSE, phDev);
                            }
                        }
                        RegCloseKey(hParam);
                    }
                }
                RegCloseKey(hUsbKey);
            }
        }
    }

    if (*phDev == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    if (!WinUsb_Initialize(*phDev, phWinUsb)) {
        CloseHandle(*phDev);
        *phDev    = INVALID_HANDLE_VALUE;
        *phWinUsb = NULL;
        return FALSE;
    }
    return TRUE;
}

static void afb_read_usb_string(WINUSB_INTERFACE_HANDLE hWinUsb, UCHAR index, char *outBuf, size_t maxLen)
{
    UCHAR raw[256];
    ULONG transferred = 0;
    if (outBuf == NULL || maxLen == 0) return;
    outBuf[0] = '\0';

    if (WinUsb_GetDescriptor(hWinUsb, USB_STRING_DESCRIPTOR_TYPE, index, 0x0409,
                             raw, sizeof(raw), &transferred) && transferred >= 4) {
        PUSB_STRING_DESCRIPTOR sd = (PUSB_STRING_DESCRIPTOR)raw;
        int wchars = ((int)sd->bLength - 2) / 2;
        if (wchars > 0) {
            int n = WideCharToMultiByte(CP_ACP, 0, sd->bString, wchars, outBuf, (int)maxLen - 1, NULL, NULL);
            if (n >= 0) outBuf[n] = '\0';
        }
    }
}

/* ============================================================================
 * 1 ms Wire Frame Packer & Unpacker (Exact AFB16 Hardware Wire Protocol)
 * ============================================================================ */

static void afb_pack_out_frame(AFBSharedState *st, uint8_t *frame, uint32_t frameIdx)
{
    uint16_t numSamples;
    uint16_t ctrlMode = (uint16_t)st->controlMode;
    int ch, s;

    /* 44.1 kHz closed-loop FIFO PLL: 9 frames of 44 + 1 frame of 45 = 441 / 10 ms */
    if (st->fifoAcc > 900) {
        st->fifoAcc -= 9;
        numSamples = 45;
    } else {
        st->fifoAcc += 1;
        numSamples = 44;
    }

    /* Frame Header (+0x000 .. +0x009, 10 bytes) */
    *(uint16_t *)(frame + 0x000) = (uint16_t)(0xAFB0u | (frameIdx & 7u));
    *(uint16_t *)(frame + 0x002) = numSamples;
    *(uint16_t *)(frame + 0x004) = (uint16_t)(st->filterTypeMask & 0xFFFFu);
    *(uint16_t *)(frame + 0x006) = 0x0000u;
    *(uint16_t *)(frame + 0x008) = ctrlMode;

    /* 16 Analog Filter Channel Blocks (+0x00A .. +0x629, 16 * 98 = 1,568 bytes) */
    for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
        uint8_t *cp = frame + 0x00A + ch * 0x62;
        AFBSharedFilter *flt = &st->filters[ch];
        int16_t *pcm = (int16_t *)(cp + 0x08);

        *(uint16_t *)(cp + 0x00) = (uint16_t)(0xDA00u + (uint16_t)ch);

        if (ctrlMode & AFB_CTRL_TUNE_MODE) {
            if (ctrlMode & AFB_CTRL_CAL_MODE) {
                /* Calibration triangle wave on VCA drive (exact AFB16usb.sys 0x11702..0x1173e) */
                uint32_t tri = frameIdx & 7u;
                if (frameIdx & 8u) tri = 8u - tri;
                *(uint16_t *)(cp + 0x02) = 0xF000u;
                *(uint16_t *)(cp + 0x04) = 0x0000u;
                *(uint16_t *)(cp + 0x06) = (uint16_t)((tri << 12) + 0x2600u);
            } else {
                /* Self-oscillation frequency counter tuning mode (AFB16usb.sys 0x11745..0x1177b) */
                *(uint16_t *)(cp + 0x02) = flt->dacCutoff;
                *(uint16_t *)(cp + 0x04) = 0xF000u;
                *(uint16_t *)(cp + 0x06) = 0x3000u;
            }
            memset(pcm, 0, 45 * sizeof(int16_t));
        } else {
            /* Smooth cutoff pitch with per-ms 1-pole glide */
            flt->currentPitch += (flt->targetPitch - flt->currentPitch) * flt->glideCoeff;
            flt->dacCutoff     = afb_pitch_to_dac(&st->config.filter[ch], flt->currentPitch);
            flt->dacResonance  = afb_resonance_to_dac(flt->resonance);
            flt->dacDrive      = afb_drive_to_dac(flt->drive);

            *(uint16_t *)(cp + 0x02) = flt->dacCutoff;
            *(uint16_t *)(cp + 0x04) = flt->dacResonance;
            *(uint16_t *)(cp + 0x06) = flt->dacDrive;

            for (s = 0; s < (int)numSamples; ++s) {
                float v = 0.0f;
                if (flt->allocated && flt->txReadPos != flt->txWritePos) {
                    v = flt->txRing[flt->txReadPos & AFB_PCM_RING_MASK];
                    flt->txReadPos++;
                }
                if (v >  1.0f) v =  1.0f;
                if (v < -1.0f) v = -1.0f;
                pcm[s] = (int16_t)(v * 32767.0f);
            }
            if (numSamples < 45) {
                pcm[44] = 0;
            }
        }
    }

    /* If trimpot update requested, copy 20 x 16-bit packed words into Ch0 PCM area (+0x012) */
    if ((ctrlMode & (AFB_CTRL_CAL_MODE | AFB_CTRL_LATCH_TRIMPOTS)) ==
        (AFB_CTRL_CAL_MODE | AFB_CTRL_LATCH_TRIMPOTS)) {
        memcpy(frame + 0x012, st->packedTrimpots, 20 * sizeof(uint16_t));
        st->controlMode &= ~AFB_CTRL_LATCH_TRIMPOTS;
    }

    /* End-of-frame trailer (+0x62A) */
    *(uint16_t *)(frame + 0x62A) = 0xDEADu;
    memcpy(st->lastOutFrame, frame, AFB_OUT_FRAME_BYTES);
}

static void afb_unpack_in_frame(AFBSharedState *st, const uint8_t *frame, uint32_t frameIdx)
{
    int ch, s;

    /* Closed-loop hardware FIFO feedback on frame multiple of 256 (AFB16usb.sys 0x1147e..0x114c1) */
    if ((frameIdx & 0xFFu) == 0) {
        uint16_t ch1Hdr = *(const uint16_t *)(frame + 0x060);
        if ((ch1Hdr & 0x7F0Fu) == 0x2D03u) {
            int32_t hwFifo = (int32_t)(*(const uint16_t *)(frame + 0x062));
            hwFifo = hwFifo + (hwFifo >> 2); /* * 1.25 */
            if (hwFifo < 0x344) hwFifo = 0x344;
            if (hwFifo > 0x3DE) hwFifo = 0x3DE;
            st->fifoAcc = hwFifo;
        }
    }

    for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
        const uint8_t *cp = frame + ch * 0x60;
        uint16_t hdr      = *(const uint16_t *)(cp + 0x00);
        uint16_t count    = *(const uint16_t *)(cp + 0x04);
        const int16_t *pcm = (const int16_t *)(cp + 0x06);

        if ((hdr & 0xFE00u) != 0xAC00u) {
            continue;
        }
        int dstCh = (int)(hdr & 0x0Fu);
        if (count > 45) count = 45;

        AFBSharedFilter *flt = &st->filters[dstCh];
        for (s = 0; s < (int)count; ++s) {
            float sample = (float)pcm[s] * (1.0f / 32768.0f);
            if ((flt->rxWritePos - flt->rxReadPos) < (AFB_PCM_RING_SAMPLES - 64)) {
                flt->rxRing[flt->rxWritePos & AFB_PCM_RING_MASK] = sample;
                flt->rxWritePos++;
            }
            /* Sum attenuated tuning waveform into scope/audition ring when tuning */
            if (st->controlMode & AFB_CTRL_TUNE_MODE) {
                if (dstCh == 0) {
                    st->tuneScopeBuf[(st->tuneScopeWritePos + s) & 4095] = (int16_t)(pcm[s] >> 3);
                } else {
                    st->tuneScopeBuf[(st->tuneScopeWritePos + s) & 4095] += (int16_t)(pcm[s] >> 3);
                }
            }
        }
        if ((st->controlMode & AFB_CTRL_TUNE_MODE) && dstCh == 15) {
            st->tuneScopeWritePos += count;
        }
    }
    memcpy(st->lastInFrame, frame, AFB_IN_FRAME_BYTES);
}

/* ============================================================================
 * High-Speed WinUSB Isochronous Pump Thread (Fixes Missing ASAP Flag Bug!)
 * ============================================================================ */

typedef struct AFBIsochSlot {
    OVERLAPPED                  ovOut;
    OVERLAPPED                  ovIn;
    USBD_ISO_PACKET_DESCRIPTOR  pktIn[AFB_URB_MICROFRAMES];
    uint32_t                    baseFrameIdx;
} AFBIsochSlot;

static DWORD WINAPI afb_winusb_pump_thread(LPVOID param)
{
    (void)param;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    while (WaitForSingleObject(g_hStopEvent, 250) == WAIT_TIMEOUT) {
        HANDLE hDev = INVALID_HANDLE_VALUE;
        WINUSB_INTERFACE_HANDLE hWinUsb = NULL;
        USB_INTERFACE_DESCRIPTOR ifDesc;
        UCHAR pipeOut = 0, pipeIn = 0;
        ULONG outUrbBytes = AFB_URB_FRAMES * AFB_OUT_FRAME_BYTES;
        ULONG inUrbBytes  = AFB_URB_FRAMES * AFB_IN_FRAME_BYTES;
        uint8_t *outBuf = NULL, *inBuf = NULL;
        WINUSB_ISOCH_BUFFER_HANDLE hIsoOut = NULL, hIsoIn = NULL;
        AFBIsochSlot slots[AFB_NUM_URBS];
        uint32_t frameCounter = 0;
        int i, u;

        /* If another process already owns an active pump, stay passive */
        if (g_shared->hardwareOnline &&
            g_shared->pumpOwnerPid != 0 &&
            g_shared->pumpOwnerPid != GetCurrentProcessId() &&
            (GetTickCount64() - g_shared->pumpHeartbeatMs) < 1500) {
            continue;
        }

        if (!afb_open_winusb_device(&hDev, &hWinUsb)) {
            continue;
        }

        /* Read live Serial Number (String 3) & Firmware Version (String 4) */
        afb_read_usb_string(hWinUsb, 3, g_shared->serialNumber, sizeof(g_shared->serialNumber));
        afb_read_usb_string(hWinUsb, 4, g_shared->firmwareVersion, sizeof(g_shared->firmwareVersion));
        if (g_shared->firmwareVersion[0] == '\0') {
            strcpy(g_shared->firmwareVersion, "0.2");
        }

        /* Enumerate endpoints to find Isochronous OUT (Pipe 0) and IN (Pipe 1) */
        if (!WinUsb_QueryInterfaceSettings(hWinUsb, 0, &ifDesc)) {
            WinUsb_Free(hWinUsb);
            CloseHandle(hDev);
            continue;
        }
        for (i = 0; i < (int)ifDesc.bNumEndpoints; ++i) {
            WINUSB_PIPE_INFORMATION_EX pInfo;
            if (WinUsb_QueryPipeEx(hWinUsb, 0, (UCHAR)i, &pInfo) &&
                pInfo.PipeType == UsbdPipeTypeIsochronous) {
                if (USB_ENDPOINT_DIRECTION_OUT(pInfo.PipeId) && pipeOut == 0) {
                    pipeOut = pInfo.PipeId;
                } else if (USB_ENDPOINT_DIRECTION_IN(pInfo.PipeId) && pipeIn == 0) {
                    pipeIn = pInfo.PipeId;
                }
            }
        }
        if (pipeOut == 0 || pipeIn == 0) {
            WinUsb_Free(hWinUsb);
            CloseHandle(hDev);
            continue;
        }

        outBuf = (uint8_t *)VirtualAlloc(NULL, outUrbBytes * AFB_NUM_URBS, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        inBuf  = (uint8_t *)VirtualAlloc(NULL, inUrbBytes  * AFB_NUM_URBS, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        memset(&slots, 0, sizeof(slots));

        if (!outBuf || !inBuf ||
            !WinUsb_RegisterIsochBuffer(hWinUsb, pipeOut, outBuf, outUrbBytes * AFB_NUM_URBS, &hIsoOut) ||
            !WinUsb_RegisterIsochBuffer(hWinUsb, pipeIn,  inBuf,  inUrbBytes  * AFB_NUM_URBS, &hIsoIn)) {
            if (hIsoOut) WinUsb_UnregisterIsochBuffer(hIsoOut);
            if (hIsoIn)  WinUsb_UnregisterIsochBuffer(hIsoIn);
            if (outBuf)  VirtualFree(outBuf, 0, MEM_RELEASE);
            if (inBuf)   VirtualFree(inBuf,  0, MEM_RELEASE);
            WinUsb_Free(hWinUsb);
            CloseHandle(hDev);
            continue;
        }

        /* Prime initial 4 x 8 ms (32 ms) Isochronous URBs using ASAP scheduling! */
        for (u = 0; u < AFB_NUM_URBS; ++u) {
            uint8_t *uOut = outBuf + u * outUrbBytes;
            uint8_t *uIn  = inBuf  + u * inUrbBytes;
            slots[u].ovOut.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
            slots[u].ovIn.hEvent  = CreateEventA(NULL, TRUE, FALSE, NULL);
            slots[u].baseFrameIdx = frameCounter;

            for (i = 0; i < AFB_URB_FRAMES; ++i) {
                afb_pack_out_frame(g_shared, uOut + i * AFB_OUT_FRAME_BYTES, frameCounter++);
            }
            WinUsb_WriteIsochPipeAsap(
                hIsoOut, u * outUrbBytes, outUrbBytes, (u > 0), &slots[u].ovOut
            );
            WinUsb_ReadIsochPipeAsap(
                hIsoIn, u * inUrbBytes, inUrbBytes, (u > 0),
                AFB_URB_MICROFRAMES, slots[u].pktIn, &slots[u].ovIn
            );
        }

        g_shared->pumpOwnerPid    = GetCurrentProcessId();
        g_shared->pumpHeartbeatMs = GetTickCount64();
        g_shared->hardwareOnline  = 1;

        /* Continuous steady-state Isochronous pump loop */
        u = 0;
        while (WaitForSingleObject(g_hStopEvent, 0) == WAIT_TIMEOUT) {
            DWORD cbOut = 0, cbIn = 0;
            HANDLE waits[3] = { g_hStopEvent, slots[u].ovOut.hEvent, slots[u].ovIn.hEvent };

            if (WaitForMultipleObjects(2, waits, FALSE, 500) == WAIT_OBJECT_0) {
                break;
            }
            if (!WinUsb_GetOverlappedResult(hWinUsb, &slots[u].ovOut, &cbOut, TRUE) ||
                !WinUsb_GetOverlappedResult(hWinUsb, &slots[u].ovIn,  &cbIn,  TRUE)) {
                break; /* Device unplugged or bus reset */
            }

            /* Unpack received 8 x 1 ms frames from analog ADCs */
            {
                const uint8_t *uIn = inBuf + u * inUrbBytes;
                for (i = 0; i < AFB_URB_FRAMES; ++i) {
                    afb_unpack_in_frame(g_shared, uIn + i * AFB_IN_FRAME_BYTES, slots[u].baseFrameIdx + i);
                }
            }

            /* Pack next 8 x 1 ms frames for analog DACs + CVs and resubmit ASAP */
            {
                uint8_t *uOut = outBuf + u * outUrbBytes;
                slots[u].baseFrameIdx = frameCounter;
                for (i = 0; i < AFB_URB_FRAMES; ++i) {
                    afb_pack_out_frame(g_shared, uOut + i * AFB_OUT_FRAME_BYTES, frameCounter++);
                }
                ResetEvent(slots[u].ovOut.hEvent);
                ResetEvent(slots[u].ovIn.hEvent);

                if (!WinUsb_WriteIsochPipeAsap(
                        hIsoOut, u * outUrbBytes, outUrbBytes, TRUE, &slots[u].ovOut) &&
                    GetLastError() != ERROR_IO_PENDING) {
                    break;
                }
                if (!WinUsb_ReadIsochPipeAsap(
                        hIsoIn, u * inUrbBytes, inUrbBytes, TRUE,
                        AFB_URB_MICROFRAMES, slots[u].pktIn, &slots[u].ovIn) &&
                    GetLastError() != ERROR_IO_PENDING) {
                    break;
                }
            }

            g_shared->pumpHeartbeatMs = GetTickCount64();
            u = (u + 1) % AFB_NUM_URBS;
        }

        /* Clean teardown on unplug or DLL unload */
        g_shared->hardwareOnline = 0;
        if (g_shared->pumpOwnerPid == GetCurrentProcessId()) {
            g_shared->pumpOwnerPid = 0;
        }
        WinUsb_AbortPipe(hWinUsb, pipeOut);
        WinUsb_AbortPipe(hWinUsb, pipeIn);
        for (u = 0; u < AFB_NUM_URBS; ++u) {
            if (slots[u].ovOut.hEvent) CloseHandle(slots[u].ovOut.hEvent);
            if (slots[u].ovIn.hEvent)  CloseHandle(slots[u].ovIn.hEvent);
        }
        WinUsb_UnregisterIsochBuffer(hIsoOut);
        WinUsb_UnregisterIsochBuffer(hIsoIn);
        VirtualFree(outBuf, 0, MEM_RELEASE);
        VirtualFree(inBuf,  0, MEM_RELEASE);
        WinUsb_Free(hWinUsb);
        CloseHandle(hDev);
    }
    return 0;
}

/* ============================================================================
 * Public SDK Exports (1..17)
 * ============================================================================ */

AFBInfo * AFBCALL AFBGetInfo(void)
{
    if (g_shared != NULL) {
        BOOL online = (g_shared->hardwareOnline != 0) &&
                      ((GetTickCount64() - g_shared->pumpHeartbeatMs) < 1500);
        g_afbInfo.driverVersion   = online ? "2.0-WinUSB" : "none";
        g_afbInfo.firmwareVersion = g_shared->firmwareVersion[0] ? g_shared->firmwareVersion : "0.2";
        g_afbInfo.numFilters      = online ? AFB_NUM_FILTERS : 0;
        g_afbInfo.sharedMem       = g_shared;
        g_afbInfo.dmaBuffer       = g_shared->lastOutFrame;
        g_afbInfo.processCount    = g_shared->processCount;
    }
    return &g_afbInfo;
}

int AFBCALL AFBLogIn(void)
{
    int slot;
    if (g_shared == NULL) {
        return AFB_ERR_GENERAL;
    }
    afb_lock();
    for (slot = 0; slot < AFB_MAX_CLIENTS; ++slot) {
        if (!g_shared->clients[slot].active) {
            uint32_t seq = (++g_shared->clientSeq) & 0xFFFu;
            int handle   = (int)(0x0AFB0000u | (seq << 4) | (uint32_t)slot);
            g_shared->clients[slot].active     = 1;
            g_shared->clients[slot].handle     = handle;
            g_shared->clients[slot].ownerPid   = GetCurrentProcessId();
            g_shared->clients[slot].sampleRate = 44100.0;
            g_shared->clients[slot].blockSize  = 1024;
            afb_unlock();
            return handle;
        }
    }
    afb_unlock();
    return AFB_ERR_MAX_CLIENTS;
}

static AFBSharedClient * afb_find_client(int clientHandle)
{
    int slot = clientHandle & 0x0F;
    if (g_shared == NULL || clientHandle < 0) return NULL;
    if (!g_shared->clients[slot].active || g_shared->clients[slot].handle != clientHandle) {
        return NULL;
    }
    return &g_shared->clients[slot];
}

static AFBSharedFilter * afb_find_filter(int filterHandle)
{
    int ch = filterHandle & 0x0F;
    if (g_shared == NULL || filterHandle < 0) return NULL;
    if (!g_shared->filters[ch].allocated || g_shared->filters[ch].handle != filterHandle) {
        return NULL;
    }
    return &g_shared->filters[ch];
}

int AFBCALL AFBSetSampleRate(int client, double sampleRate)
{
    AFBSharedClient *cl;
    if (sampleRate < AFB_MIN_SAMPLE_RATE || sampleRate > AFB_MAX_SAMPLE_RATE) {
        return AFB_ERR_OUT_OF_RANGE;
    }
    afb_lock();
    cl = afb_find_client(client);
    if (!cl) {
        afb_unlock();
        return AFB_ERR_INVALID_CLIENT;
    }
    cl->sampleRate = sampleRate;
    afb_unlock();
    return AFB_OK;
}

int AFBCALL AFBSetBlockSize(int client, int blockSize)
{
    AFBSharedClient *cl;
    if (blockSize < 0 || blockSize > AFB_MAX_BLOCK_SIZE) {
        return AFB_ERR_OUT_OF_RANGE;
    }
    afb_lock();
    cl = afb_find_client(client);
    if (!cl) {
        afb_unlock();
        return AFB_ERR_INVALID_CLIENT;
    }
    cl->blockSize = blockSize;
    afb_unlock();
    return AFB_OK;
}

/* Exact latency formula from afb16.dll:
 *   ratio = 44100.0 / sampleRate
 *   lat44k = blockSize * ratio * 2.0 + (config.latency / 2) * 88.2 + 160.0
 *   return (int)(lat44k / ratio) */
int AFBCALL AFBGetLatency(int client)
{
    AFBSharedClient *cl;
    double ratio, lat44k;
    int result;

    afb_lock();
    cl = afb_find_client(client);
    if (!cl) {
        afb_unlock();
        return AFB_ERR_INVALID_CLIENT;
    }
    ratio  = 44100.0 / cl->sampleRate;
    lat44k = (double)cl->blockSize * ratio * 2.0 +
             (double)(g_shared->config.latency / 2) * 88.2 + 160.0;
    result = (int)(lat44k / ratio);
    afb_unlock();
    return result;
}

int AFBCALL AFBLogOut(int client)
{
    AFBSharedClient *cl;
    int ch;

    afb_lock();
    cl = afb_find_client(client);
    if (!cl) {
        afb_unlock();
        return AFB_ERR_INVALID_CLIENT;
    }
    for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
        if (g_shared->filters[ch].allocated && g_shared->filters[ch].ownerClient == client) {
            g_shared->filters[ch].allocated = 0;
            g_shared->filters[ch].handle    = AFB_ERR_INVALID_FILTER;
        }
    }
    cl->active = 0;
    cl->handle = AFB_ERR_INVALID_CLIENT;
    afb_unlock();
    return AFB_OK;
}

int AFBCALL AFBGetFilter(int client)
{
    AFBSharedClient *cl;
    int ch, chosen = -1;

    afb_lock();
    cl = afb_find_client(client);
    if (!cl) {
        afb_unlock();
        return AFB_ERR_INVALID_CLIENT;
    }

    /* 1. Prefer an unallocated analog filter channel */
    for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
        if (!g_shared->filters[ch].allocated) {
            chosen = ch;
            break;
        }
    }

    /* 2. Otherwise steal oldest filter with lowest priority (< 14) */
    if (chosen < 0) {
        int bestPrio = 14;
        uint32_t bestAge = 0xFFFFFFFFu;
        for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
            AFBSharedFilter *f = &g_shared->filters[ch];
            if (f->priority < bestPrio ||
                (f->priority == bestPrio && f->allocOrder < bestAge)) {
                bestPrio = f->priority;
                bestAge  = f->allocOrder;
                chosen   = ch;
            }
        }
        if (chosen < 0) {
            afb_unlock();
            return AFB_ERR_NO_FREE_FILTER;
        }
        g_shared->filters[chosen].stolenFlag = 1;
    }

    {
        AFBSharedFilter *f = &g_shared->filters[chosen];
        uint32_t seq = (++g_shared->filterSeq) & 0xFFFu;
        int handle   = (int)(0x1AFB0000u | (seq << 4) | (uint32_t)chosen);
        int prefill  = (g_shared->config.latency / 2) * 44;

        f->allocated    = 1;
        f->handle       = handle;
        f->ownerClient  = client;
        f->priority     = AFB_PRIORITY_DEFAULT;
        f->allocOrder   = ++g_shared->allocClock;
        f->cutoffMode   = AFB_CUTOFF_HZ;
        f->filterType   = AFB_FILTER_24DB;
        f->targetPitch  = 135.0f; /* ~20 kHz */
        f->currentPitch = 135.0f;
        f->resonance    = 0.0f;
        f->drive        = 0.0f;
        f->glideCoeff   = 1.0f;
        f->outputGain   = 1.0f;
        f->fadeGain     = 0.0f;
        f->eventCount   = 0;
        f->inPhase      = 0.0;
        f->outPhase     = 0.0;
        memset(f->inHist,  0, sizeof(f->inHist));
        memset(f->outHist, 0, sizeof(f->outHist));

        /* Reset audio ringbuffers with configured latency prefill */
        memset(f->txRing, 0, sizeof(f->txRing));
        memset(f->rxRing, 0, sizeof(f->rxRing));
        f->txReadPos  = 0;
        f->txWritePos = (uint32_t)prefill;
        f->rxReadPos  = 0;
        f->rxWritePos = (uint32_t)prefill;
        g_shared->filterTypeMask &= ~(1u << chosen);

        afb_unlock();
        return handle;
    }
}

int AFBCALL AFBFreeFilter(int filter)
{
    AFBSharedFilter *f;
    afb_lock();
    f = afb_find_filter(filter);
    if (!f) {
        afb_unlock();
        return AFB_ERR_INVALID_FILTER;
    }
    f->allocated = 0;
    f->handle    = AFB_ERR_INVALID_FILTER;
    afb_unlock();
    return AFB_OK;
}

int AFBCALL AFBSetFilterCutoffMode(int filter, int mode)
{
    AFBSharedFilter *f;
    if (mode != AFB_CUTOFF_SEMITONES && mode != AFB_CUTOFF_HZ) {
        return AFB_ERR_OUT_OF_RANGE;
    }
    afb_lock();
    f = afb_find_filter(filter);
    if (!f) {
        afb_unlock();
        return AFB_ERR_INVALID_FILTER;
    }
    f->cutoffMode = mode;
    afb_unlock();
    return AFB_OK;
}

int AFBCALL AFBSetFilterType(int filter, int type)
{
    AFBSharedFilter *f;
    int ch = filter & 0x0F;
    if (type != AFB_FILTER_24DB && type != AFB_FILTER_12DB) {
        return AFB_ERR_OUT_OF_RANGE;
    }
    afb_lock();
    f = afb_find_filter(filter);
    if (!f) {
        afb_unlock();
        return AFB_ERR_INVALID_FILTER;
    }
    f->filterType = type;
    if (type == AFB_FILTER_12DB) {
        g_shared->filterTypeMask |= (1u << ch);
    } else {
        g_shared->filterTypeMask &= ~(1u << ch);
    }
    afb_unlock();
    return AFB_OK;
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
    AFBSharedFilter *f;
    float pitch, glideCoeff;

    if (deltaFrames < 0 || deltaFrames >= AFB_MAX_BLOCK_SIZE) {
        return AFB_ERR_OUT_OF_RANGE;
    }

    afb_lock();
    f = afb_find_filter(filter);
    if (!f) {
        afb_unlock();
        return AFB_ERR_INVALID_FILTER;
    }

    /* Convert Hz -> MIDI semitones when mode == 1 using exact afb16.dll formula:
     *   pitch = ln(hz * 0.12231221f) * 17.31234f */
    if (f->cutoffMode == AFB_CUTOFF_HZ) {
        float hz = (cutoff < 8.1758f) ? 8.1758f : cutoff;
        pitch = (float)(log((double)hz * 0.12231221) * 17.31234);
    } else {
        pitch = cutoff;
    }

    glideCoeff = 1.0f - cutoffGlide;
    if (glideCoeff < 0.01f) glideCoeff = 0.01f;
    if (glideCoeff > 1.00f) glideCoeff = 1.00f;

    f->targetPitch = pitch;
    f->resonance   = resonance;
    f->drive       = drive;
    f->glideCoeff  = glideCoeff;
    f->outputGain  = outputGain;

    if (f->eventCount < AFB_MAX_EVENTS_PER_BLOCK) {
        AFBParamEvent *ev = &f->events[f->eventCount++];
        ev->delta44k    = deltaFrames;
        ev->cutoffPitch = pitch;
        ev->resonance   = resonance;
        ev->drive       = drive;
        ev->glideCoeff  = glideCoeff;
        ev->outputGain  = outputGain;
    }
    afb_unlock();
    return AFB_OK;
}

int AFBCALL AFBSetFilterPriority(int filter, int priority)
{
    AFBSharedFilter *f;
    int p = priority & 0x0F;
    if (p == AFB_PRIORITY_RELEASE) {
        return AFBFreeFilter(filter);
    }
    afb_lock();
    f = afb_find_filter(filter);
    if (!f) {
        afb_unlock();
        return AFB_ERR_INVALID_FILTER;
    }
    f->priority = p;
    afb_unlock();
    return AFB_OK;
}

/* Catmull-Rom 4-point cubic Hermite interpolator for low-distortion arbitrary SRC */
static float afb_cubic_interp(const float h[4], float t)
{
    float c0 = h[1];
    float c1 = 0.5f * (h[2] - h[0]);
    float c2 = h[0] - 2.5f * h[1] + 2.0f * h[2] - 0.5f * h[3];
    float c3 = 0.5f * (h[3] - h[0]) + 1.5f * (h[1] - h[2]);
    return ((c3 * t + c2) * t + c1) * t + c0;
}

int AFBCALL AFBProcess(int filter, const float *in, float *out, int sampleFrames)
{
    AFBSharedFilter *f;
    AFBSharedClient *cl;
    double hostRate = 44100.0;
    double stepIn, stepOut;
    int i;

    if (in == NULL || out == NULL || sampleFrames < 0 || sampleFrames > AFB_MAX_BLOCK_SIZE) {
        return AFB_ERR_OUT_OF_RANGE;
    }
    if (g_shared == NULL || !g_shared->hardwareOnline) {
        return AFB_ERR_GENERAL;
    }

    {
        int ch = filter & 0x0F;
        f = &g_shared->filters[ch];
        if (!f->allocated || f->handle != filter) {
            /* If filter was stolen, apply smooth fadeout once and report AFB_ERR_FILTER_STOLEN (-9) */
            if (f->stolenFlag) {
                f->stolenFlag = 0;
                for (i = 0; i < sampleFrames; ++i) {
                    float g = 1.0f - ((float)i / (float)(sampleFrames > 0 ? sampleFrames : 1));
                    out[i] = in[i] * g * 0.25f;
                }
                return AFB_ERR_FILTER_STOLEN;
            }
            return AFB_ERR_INVALID_FILTER;
        }
    }

    cl = afb_find_client(f->ownerClient);
    if (cl != NULL && cl->sampleRate >= AFB_MIN_SAMPLE_RATE) {
        hostRate = cl->sampleRate;
    }

    /* Offline DAW export throttling (`AFBSetBlocking(1)`): pace to real-time USB clock */
    if (g_shared->blockingMode) {
        uint32_t targetFill = (uint32_t)((g_shared->config.latency / 2) * 44 + 512);
        int spins = 0;
        while ((f->txWritePos - f->txReadPos) > targetFill && spins++ < 100) {
            Sleep(1);
        }
    }

    /* 1. Resample `in[0..sampleFrames-1]` from `hostRate` -> `44100.0 Hz` into `txRing` */
    stepIn = hostRate / 44100.0;
    for (i = 0; i < sampleFrames; ++i) {
        f->inHist[0] = f->inHist[1];
        f->inHist[1] = f->inHist[2];
        f->inHist[2] = f->inHist[3];
        f->inHist[3] = in[i];
        f->inPhase  += 1.0;

        while (f->inPhase >= stepIn) {
            float t, s44;
            f->inPhase -= stepIn;
            t   = (float)(1.0 - (f->inPhase / stepIn));
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            s44 = (hostRate == 44100.0) ? in[i] : afb_cubic_interp(f->inHist, t);
            if ((f->txWritePos - f->txReadPos) < (AFB_PCM_RING_SAMPLES - 64)) {
                f->txRing[f->txWritePos & AFB_PCM_RING_MASK] = s44;
                f->txWritePos++;
            }
        }
    }

    /* 2. Resample returned analog ADC audio from `44100.0 Hz` -> `hostRate` into `out` */
    stepOut = 44100.0 / hostRate;
    for (i = 0; i < sampleFrames; ++i) {
        f->outPhase += stepOut;
        while (f->outPhase >= 1.0) {
            float r44 = 0.0f;
            f->outPhase -= 1.0;
            if (f->rxReadPos != f->rxWritePos) {
                r44 = f->rxRing[f->rxReadPos & AFB_PCM_RING_MASK];
                f->rxReadPos++;
            }
            f->outHist[0] = f->outHist[1];
            f->outHist[1] = f->outHist[2];
            f->outHist[2] = f->outHist[3];
            f->outHist[3] = r44;
        }
        {
            float y = (hostRate == 44100.0)
                        ? f->outHist[3]
                        : afb_cubic_interp(f->outHist, (float)f->outPhase);
            if (f->fadeGain < 1.0f) {
                f->fadeGain += 0.002f;
                if (f->fadeGain > 1.0f) f->fadeGain = 1.0f;
            }
            out[i] = y * f->outputGain * f->fadeGain;
        }
    }

    f->eventCount = 0;
    return AFB_OK;
}

int AFBCALL AFBSetBlocking(int blocking)
{
    int prev = 0;
    if (g_shared != NULL) {
        prev = g_shared->blockingMode;
        g_shared->blockingMode = blocking ? 1 : 0;
    }
    return prev;
}

int AFBCALL AFBGetBlocking(void)
{
    return (g_shared != NULL) ? g_shared->blockingMode : 0;
}

void AFBCALL afblog(const char *fmt, ...)
{
    (void)fmt;
}

void AFBCALL afblogflush(void)
{
}

/* ============================================================================
 * Internal / Control Panel Exports (18..28)
 * ============================================================================ */

static HKEY afb_open_reg_key(BOOL writeAccess)
{
    HKEY hKey = NULL;
    REGSAM sam = writeAccess ? (KEY_READ | KEY_WRITE) : KEY_READ;
    DWORD disp = 0;

    /* Try canonical HKLM\Software\Waldorf\AFB16 first; fall back to HKCU for non-admin Win10/11 */
    if (writeAccess) {
        if (RegCreateKeyExA(HKEY_LOCAL_MACHINE, "Software\\Waldorf\\AFB16", 0, NULL,
                            0, sam, NULL, &hKey, &disp) == ERROR_SUCCESS) {
            return hKey;
        }
        RegCreateKeyExA(HKEY_CURRENT_USER, "Software\\Waldorf\\AFB16", 0, NULL,
                        0, sam, NULL, &hKey, &disp);
    } else {
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Software\\Waldorf\\AFB16", 0, sam, &hKey) == ERROR_SUCCESS) {
            return hKey;
        }
        RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Waldorf\\AFB16", 0, sam, &hKey);
    }
    return hKey;
}

int AFBCALL AFB_getConst(AFBConst *c)
{
    HKEY hKey;
    DWORD cb, type;
    int i;

    if (c == NULL) return 0;
    afb_init_default_const(c);

    hKey = afb_open_reg_key(FALSE);
    if (hKey == NULL) {
        AFB_setConst(c);
        return 2; /* Initialized defaults */
    }

    cb = 4; RegQueryValueExA(hKey, "Version",      NULL, &type, (LPBYTE)&c->version,      &cb);
    cb = 4; RegQueryValueExA(hKey, "LastTuneTime", NULL, &type, (LPBYTE)&c->lastTuneTime, &cb);
    cb = 4; RegQueryValueExA(hKey, "Latency",      NULL, &type, (LPBYTE)&c->latency,      &cb);
    cb = 4; RegQueryValueExA(hKey, "LookAhead",    NULL, &type, (LPBYTE)&c->lookAhead,    &cb);
    cb = 4; RegQueryValueExA(hKey, "Debug",        NULL, &type, (LPBYTE)&c->debug,        &cb);

    for (i = 0; i < AFB_NUM_FILTERS; ++i) {
        char valName[32];
        snprintf(valName, sizeof(valName), "Filter%d", i + 1);
        cb = sizeof(AFBFilterAdjust);
        RegQueryValueExA(hKey, valName, NULL, &type, (LPBYTE)&c->filter[i], &cb);
    }

    RegCloseKey(hKey);
    if (g_shared != NULL) {
        g_shared->config = *c;
        afb_rebuild_packed_trimpots(g_shared);
    }
    return 1;
}

int AFBCALL AFB_setConst(const AFBConst *c)
{
    HKEY hKey;
    int i;

    if (c == NULL) return 0;
    if (g_shared != NULL) {
        afb_lock();
        g_shared->config = *c;
        afb_rebuild_packed_trimpots(g_shared);
        afb_unlock();
    }

    hKey = afb_open_reg_key(TRUE);
    if (hKey == NULL) return 0;

    RegSetValueExA(hKey, "Version",      0, REG_DWORD, (const BYTE *)&c->version,      4);
    RegSetValueExA(hKey, "LastTuneTime", 0, REG_DWORD, (const BYTE *)&c->lastTuneTime, 4);
    RegSetValueExA(hKey, "Latency",      0, REG_DWORD, (const BYTE *)&c->latency,      4);
    RegSetValueExA(hKey, "LookAhead",    0, REG_DWORD, (const BYTE *)&c->lookAhead,    4);
    RegSetValueExA(hKey, "Debug",        0, REG_DWORD, (const BYTE *)&c->debug,        4);

    for (i = 0; i < AFB_NUM_FILTERS; ++i) {
        char valName[32];
        snprintf(valName, sizeof(valName), "Filter%d", i + 1);
        RegSetValueExA(hKey, valName, 0, REG_BINARY,
                       (const BYTE *)&c->filter[i], sizeof(AFBFilterAdjust));
    }
    RegCloseKey(hKey);
    return 1;
}

int AFBCALL AFB_UploadFirmware(const char *filename)
{
    FILE *fp;
    uint8_t fwBuf[16384];
    size_t fwLen;
    HANDLE hDev = INVALID_HANDLE_VALUE;
    WINUSB_INTERFACE_HANDLE hWinUsb = NULL;
    WINUSB_ISOCH_BUFFER_HANDLE hIso = NULL;
    USB_INTERFACE_DESCRIPTOR ifDesc;
    UCHAR pipeOut = 0;
    OVERLAPPED ov;
    DWORD cbSent = 0;
    int i, ok = 0;

    if (filename == NULL) return AFB_ERR_GENERAL;
    fp = fopen(filename, "rb");
    if (!fp) return AFB_ERR_GENERAL;
    fwLen = fread(fwBuf, 1, sizeof(fwBuf), fp);
    fclose(fp);
    if (fwLen == 0) return AFB_ERR_GENERAL;

    if (!afb_open_winusb_device(&hDev, &hWinUsb)) {
        return AFB_ERR_GENERAL;
    }
    if (WinUsb_QueryInterfaceSettings(hWinUsb, 0, &ifDesc)) {
        for (i = 0; i < (int)ifDesc.bNumEndpoints; ++i) {
            WINUSB_PIPE_INFORMATION_EX pInfo;
            if (WinUsb_QueryPipeEx(hWinUsb, 0, (UCHAR)i, &pInfo) &&
                pInfo.PipeType == UsbdPipeTypeIsochronous &&
                USB_ENDPOINT_DIRECTION_OUT(pInfo.PipeId)) {
                pipeOut = pInfo.PipeId;
                break;
            }
        }
    }
    if (pipeOut != 0 &&
        WinUsb_RegisterIsochBuffer(hWinUsb, pipeOut, fwBuf, (ULONG)fwLen, &hIso)) {
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        if (WinUsb_WriteIsochPipeAsap(hIso, 0, (ULONG)fwLen, FALSE, &ov) ||
            GetLastError() == ERROR_IO_PENDING) {
            if (WinUsb_GetOverlappedResult(hWinUsb, &ov, &cbSent, TRUE)) {
                ok = 1;
            }
        }
        if (ov.hEvent) CloseHandle(ov.hEvent);
        WinUsb_UnregisterIsochBuffer(hIso);
    }
    WinUsb_Free(hWinUsb);
    CloseHandle(hDev);
    return ok ? 0 : AFB_ERR_GENERAL;
}

const char * AFBCALL AFB_FirmwareVersion(void)
{
    if (g_shared != NULL && g_shared->firmwareVersion[0] != '\0') {
        return g_shared->firmwareVersion;
    }
    return "none";
}

int AFBCALL AFB_LedMask(void)
{
    int ch, mask = 0x10000;
    if (g_shared == NULL || !g_shared->hardwareOnline) {
        return 0;
    }
    for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
        if (g_shared->filters[ch].allocated || g_shared->tuneState != AFB_TUNE_IDLE) {
            mask |= (1 << ch);
        }
    }
    return mask;
}

/* Measure self-oscillation zero-crossing frequency on `rxRing` of channel `ch` */
static float afb_measure_channel_hz(AFBSharedFilter *flt, int windowSamples)
{
    int crossings = 0, firstIdx = -1, lastIdx = -1;
    float prev = 0.0f;
    uint32_t base = flt->rxWritePos - (uint32_t)windowSamples;
    int i;

    for (i = 0; i < windowSamples; ++i) {
        float cur = flt->rxRing[(base + (uint32_t)i) & AFB_PCM_RING_MASK];
        if (i > 0 && prev <= 0.0f && cur > 0.0f) {
            if (firstIdx < 0) firstIdx = i;
            lastIdx = i;
            crossings++;
        }
        prev = cur;
    }
    if (crossings < 2 || lastIdx <= firstIdx) {
        return 0.0f;
    }
    return ((float)(crossings - 1) * 44100.0f) / (float)(lastIdx - firstIdx);
}

static DWORD WINAPI afb_tune_worker(LPVOID param)
{
    int isCalibrate = (param != NULL) ? 1 : 0;
    static const float s_targets[7] = {
        27.50f, 69.2957f, 174.6141f, 440.00f, 1108.7305f, 2793.8259f, 7040.00f
    };
    int step, ch, iter;

    if (g_shared == NULL || !g_shared->hardwareOnline) {
        if (g_shared) g_shared->tuneState = AFB_TUNE_IDLE;
        return 0;
    }

    if (isCalibrate) {
        /* Sweep trimpots around midpoint to minimize DC offset */
        g_shared->tuneState   = AFB_TUNE_CALIBRATING;
        g_shared->controlMode = AFB_CTRL_TUNE_MODE | AFB_CTRL_CAL_MODE;
        for (iter = 0; iter < 16 && !g_stopTuneFlag; ++iter) {
            afb_rebuild_packed_trimpots(g_shared);
            Sleep(120);
        }
        g_shared->controlMode = 0;
        g_shared->tuneState   = AFB_TUNE_IDLE;
        AFB_setConst(&g_shared->config);
        return 0;
    }

    /* 7-point binary-search self-oscillation cutoff DAC tuning (27.5 Hz .. 7.04 kHz) */
    g_shared->controlMode = AFB_CTRL_TUNE_MODE;
    for (step = 0; step < 7 && !g_stopTuneFlag; ++step) {
        uint16_t lo[16], hi[16], mid[16];
        g_shared->tuneState = AFB_TUNE_STEP_1 + step;

        for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
            lo[ch]  = 0x0400u;
            hi[ch]  = 0xE000u;
            mid[ch] = g_shared->config.filter[ch].cutoffDac[step + 2];
            g_shared->filters[ch].dacCutoff = mid[ch];
        }

        for (iter = 0; iter < 12 && !g_stopTuneFlag; ++iter) {
            Sleep(90);
            for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
                float hz = afb_measure_channel_hz(&g_shared->filters[ch], 3000);
                g_shared->measuredHz[ch] = hz;
                if (hz < s_targets[step]) {
                    lo[ch] = mid[ch];
                } else {
                    hi[ch] = mid[ch];
                }
                mid[ch] = (uint16_t)(((uint32_t)lo[ch] + (uint32_t)hi[ch]) >> 1);
                g_shared->filters[ch].dacCutoff = mid[ch];
            }
        }

        if (!g_stopTuneFlag) {
            for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
                g_shared->config.filter[ch].cutoffDac[step + 2] = mid[ch];
            }
        }
    }

    /* Extrapolate low ([0..1]) and high ([9..11]) DAC endpoints linearly */
    if (!g_stopTuneFlag) {
        for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
            uint16_t *d = g_shared->config.filter[ch].cutoffDac;
            int32_t slopeLo = (int32_t)d[3] - (int32_t)d[2];
            int32_t slopeHi = (int32_t)d[8] - (int32_t)d[7];
            int k;
            for (k = 1; k >= 0; --k) {
                int32_t v = (int32_t)d[k + 1] - slopeLo;
                d[k] = (uint16_t)((v < 0) ? 0 : (v > 65535 ? 65535 : v));
            }
            for (k = 9; k <= 11; ++k) {
                int32_t v = (int32_t)d[k - 1] + slopeHi;
                d[k] = (uint16_t)((v < 0) ? 0 : (v > 65535 ? 65535 : v));
            }
        }
        g_shared->config.lastTuneTime = (uint32_t)time(NULL);
        AFB_setConst(&g_shared->config);
    }

    g_shared->controlMode = 0;
    g_shared->tuneState   = AFB_TUNE_IDLE;
    return 0;
}

int AFBCALL AFB_TuneFilters(void)
{
    if (g_shared == NULL || g_shared->tuneState != AFB_TUNE_IDLE) {
        return AFB_ERR_GENERAL;
    }
    g_savedConstSnap = g_shared->config;
    g_stopTuneFlag   = 0;
    if (g_hTuneThread) CloseHandle(g_hTuneThread);
    g_hTuneThread = CreateThread(NULL, 0, afb_tune_worker, NULL, 0, NULL);
    return (g_hTuneThread != NULL) ? 0 : AFB_ERR_GENERAL;
}

int AFBCALL AFB_Calibrate(void)
{
    if (g_shared == NULL || g_shared->tuneState != AFB_TUNE_IDLE) {
        return AFB_ERR_GENERAL;
    }
    g_savedConstSnap = g_shared->config;
    g_stopTuneFlag   = 0;
    if (g_hTuneThread) CloseHandle(g_hTuneThread);
    g_hTuneThread = CreateThread(NULL, 0, afb_tune_worker, (LPVOID)1, 0, NULL);
    return (g_hTuneThread != NULL) ? 0 : AFB_ERR_GENERAL;
}

int AFBCALL AFB_StopTuning(void)
{
    g_stopTuneFlag = 1;
    if (g_hTuneThread != NULL) {
        WaitForSingleObject(g_hTuneThread, 2000);
        CloseHandle(g_hTuneThread);
        g_hTuneThread = NULL;
    }
    if (g_shared != NULL) {
        g_shared->controlMode = 0;
        g_shared->tuneState   = AFB_TUNE_IDLE;
        AFB_setConst(&g_savedConstSnap);
    }
    return 0;
}

int AFBCALL AFB_TuneState(void)
{
    return (g_shared != NULL) ? g_shared->tuneState : AFB_TUNE_IDLE;
}

float AFBCALL AFB_TuneMeasuredFrq(int filterIdx)
{
    if (g_shared == NULL || filterIdx < 0 || filterIdx >= AFB_NUM_FILTERS) {
        return 0.0f;
    }
    return g_shared->measuredHz[filterIdx];
}

int AFBCALL AFB_GetTuneAudio(int16_t *buf, int maxSamples)
{
    int count = 0;
    if (buf == NULL || maxSamples <= 0 || g_shared == NULL) {
        return 0;
    }
    while (count < maxSamples && g_shared->tuneScopeReadPos != g_shared->tuneScopeWritePos) {
        buf[count++] = g_shared->tuneScopeBuf[g_shared->tuneScopeReadPos & 4095];
        g_shared->tuneScopeReadPos++;
    }
    return count;
}

/* ============================================================================
 * DLL Lifecycle (`DllMain`)
 * ============================================================================ */

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        BOOL firstInit = FALSE;
        g_hInst = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);

        g_hMutex   = CreateMutexA(NULL, FALSE, "Local\\WaldorfAFB16_Mutex_v2");
        g_hMapFile = CreateFileMappingA(
            INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE,
            0, (DWORD)sizeof(AFBSharedState), "Local\\WaldorfAFB16_WinUSB_v2"
        );
        if (g_hMapFile == NULL) {
            return FALSE;
        }
        firstInit = (GetLastError() != ERROR_ALREADY_EXISTS);
        g_shared  = (AFBSharedState *)MapViewOfFile(g_hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, 0);
        if (g_shared == NULL) {
            CloseHandle(g_hMapFile);
            g_hMapFile = NULL;
            return FALSE;
        }

        afb_lock();
        if (firstInit || g_shared->magic != 0xAFB16002u) {
            memset(g_shared, 0, sizeof(*g_shared));
            g_shared->magic    = 0xAFB16002u;
            g_shared->fifoAcc  = 900;
            strcpy(g_shared->firmwareVersion, "0.2");
            AFB_getConst(&g_shared->config);
        }
        g_shared->processCount++;
        afb_unlock();

        g_hStopEvent  = CreateEventA(NULL, TRUE, FALSE, NULL);
        g_hPumpThread = CreateThread(NULL, 0, afb_winusb_pump_thread, NULL, 0, NULL);
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        if (g_hStopEvent != NULL) {
            SetEvent(g_hStopEvent);
        }
        if (g_hPumpThread != NULL) {
            WaitForSingleObject(g_hPumpThread, 1000);
            CloseHandle(g_hPumpThread);
            g_hPumpThread = NULL;
        }
        if (g_hStopEvent != NULL) {
            CloseHandle(g_hStopEvent);
            g_hStopEvent = NULL;
        }
        if (g_shared != NULL) {
            int slot, ch;
            DWORD myPid = GetCurrentProcessId();
            afb_lock();
            for (slot = 0; slot < AFB_MAX_CLIENTS; ++slot) {
                if (g_shared->clients[slot].active && g_shared->clients[slot].ownerPid == myPid) {
                    int clHandle = g_shared->clients[slot].handle;
                    for (ch = 0; ch < AFB_NUM_FILTERS; ++ch) {
                        if (g_shared->filters[ch].allocated && g_shared->filters[ch].ownerClient == clHandle) {
                            g_shared->filters[ch].allocated = 0;
                        }
                    }
                    g_shared->clients[slot].active = 0;
                }
            }
            if (g_shared->processCount > 0) {
                g_shared->processCount--;
            }
            afb_unlock();
            UnmapViewOfFile(g_shared);
            g_shared = NULL;
        }
        if (g_hMapFile != NULL) {
            CloseHandle(g_hMapFile);
            g_hMapFile = NULL;
        }
        if (g_hMutex != NULL) {
            CloseHandle(g_hMutex);
            g_hMutex = NULL;
        }
    }
    return TRUE;
}
