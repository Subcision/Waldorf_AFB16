# Waldorf AFB16 C/C++ SDK Reference Manual

## Historical Provenance

In 2003, Waldorf-Music AG designed the **AFB16 (Analog Filter Bank 16)** around an open C/C++ API so third-party VST developers could allocate and stream real-time audio through its 16 discrete analog lowpass filters and overdrive VCAs. As confirmed in [`readme.txt`](../plugins_unpacked/readme.txt#L161-L165) unpacked from `afb_plugins.exe`:

> *"The filters of AFB16 are open to 3rd party products, to get the required SDK please send an email to `afbsdk@waldorf-music.de`."*

Because Waldorf-Music AG filed for insolvency on **February 4, 2004**—less than five months after the September 13, 2003 plugin build—the SDK was never published on Waldorf's HTTP/FTP servers. However, Waldorf's own developers (**Stefan Stenzel** and **Wolfram M. Franke**) compiled the exact SDK static loader (`afblib.obj`) and C++ wrapper (`CAFBFilter`) directly into:
- [`afb16.dll`](../waldorf_official/System/System/afb_driver/afb_driver/afb16.dll) (user-mode API runtime, built July 18, 2003)
- [`afb16.cpl`](../waldorf_official/System/System/afb_driver/afb_driver/afb16.cpl) (Control Panel applet using all 28 public + internal exports)
- [`rot.dll`](../plugins_unpacked/rot.dll), [`messing.dll`](../plugins_unpacked/messing.dll), and [`PPG red.dll`](../plugins_unpacked/PPG%20red.dll) (built September 13, 2003)

This directory contains the 100% binary-verified reconstruction of [`afbsdk.h`](../sdk/include/afbsdk.h) and [`afblib.c`](../sdk/src/afblib.c), compatible with both original 32-bit (`x86`) and modern 64-bit (`x64`) Windows builds.

---

## Architecture Overview

1. **Dynamic Linking via `afblib.c`**: Client plug-ins and hosts do **not** link against an import `.lib` that would fail to load when the AFB16 driver is absent. Instead, they compile [`afblib.c`](../sdk/src/afblib.c) directly into their binary.
2. **Automatic Lazy Initialization**: Calling `AFBGetInfo()` or `AFBLogIn()` automatically calls `AFBInit(0)`, which loads `afb16.dll` via `LoadLibraryA("afb16.dll")` and resolves the 17 public `__cdecl` exports. If `afb16.dll` is missing, `AFBGetInfo()` returns a safe static `AFBInfo` structure with `numFilters = 0` and `driverVersion = "not present"`, while all other calls safely return `AFB_ERR_GENERAL` (`-1`).
3. **Multi-Process Shared Pool**: Up to **16 simultaneous client instances** (across one or multiple DAW/application processes) can log in via `AFBLogIn()` and dynamically share or voice-steal the **16 hardware analog filters** via `AFBGetFilter()`.
4. **Automatic Sample Rate Conversion (SRC)**: Hardware USB 2.0 Isochronous streaming always runs at a nominal **44.1 kHz** (`44` or `45` samples per `1 ms` USB frame). `afb16.dll` runs per-filter polyphase windowed-sinc sample rate converters (`8 kHz` to `200 kHz`), so hosts running at `48 kHz`, `88.2 kHz`, `96 kHz`, or `192 kHz` pass audio at their native host rate.

---

## Error & Return Codes

| Constant | Value | Meaning |
| :--- | :---: | :--- |
| `AFB_OK` | `0` | Operation succeeded |
| `AFB_ERR_GENERAL` | `-1` | `afb16.dll` missing, USB hardware disconnected, or Isochronous stream stopped |
| `AFB_ERR_NO_FREE_FILTER` | `-2` | All 16 hardware filters are currently locked at priority `14` or `15` |
| `AFB_ERR_MAX_CLIENTS` | `-3` | All 16 client login slots in shared memory are occupied |
| `AFB_ERR_INVALID_CLIENT` | `-4` | Client handle passed to function is invalid or logged out |
| `AFB_ERR_INVALID_FILTER` | `-5` | Filter handle passed to function is invalid or already freed |
| `AFB_ERR_OUT_OF_RANGE` | `-8` | `sampleRate` outside `[8000, 200000]`, `blockSize` outside `[0, 4096]`, or `deltaFrames` invalid |
| `AFB_ERR_FILTER_STOLEN` | `-9` | Filter was stolen by another `AFBGetFilter()` call (returned by `AFBProcess()` after a click-free fadeout) |

---

## Public SDK Functions (17 Exports)

### Initialization & Hardware Discovery

#### `int AFBInit(int magic)`
Explicitly loads `afb16.dll` and binds function pointers.
- Pass `0` for normal VST/application use (resolves `17` exports).
- Pass `AFB_INTERNAL_MAGIC` (`0x16111964`, Stefan Stenzel's birthday: Nov 16, 1964) to also bind the `11` Control Panel calibration, tuning, LED, and firmware functions (resolves `28` exports).
- Returns the count of resolved exports (`0` if `afb16.dll` could not be loaded).

#### `AFBInfo *AFBGetInfo(void)`
Returns a pointer to the runtime `AFBInfo` descriptor:
```c
typedef struct AFBInfo {
    const char *dllVersion;      // "0.2" (2003) or "2.0" (x64 WinUSB)
    const char *driverVersion;   // "1.0", "2.0-WinUSB", "none", or "not present"
    const char *firmwareVersion; // "0.2" or live USB String Descriptor 4
    int32_t     apiRevision;     // 0 when DLL loaded, 1 in offline stub
    int32_t     numFilters;      // 16 when AFB16 is connected & streaming, 0 when offline
    void       *sharedMem;       // Pointer to "afbmem" shared memory
    int32_t     sharedMemSize;   // 0x183EA8
    void       *dmaBuffer;       // Pointer to USB Isochronous ringbuffer
    int32_t     dmaBufferSize;   // 0x1860D0
    int32_t     processCount;    // Number of attached processes
} AFBInfo;
```
> **Best Practice**: Check `AFBGetInfo()->numFilters > 0` to verify hardware availability (this is the exact check used by `rot.dll`, `messing.dll`, and `PPG red.dll`).

---

### Client Session Management

#### `int AFBLogIn(void)`
Allocates one of 16 client slots and returns a positive client handle (`0x0AFB0000 | (seq << 4) | slot`), initializing client `sampleRate = 44100.0` and `blockSize = 1024`. Returns `-1` or `-3` on error.

#### `int AFBSetSampleRate(int client, double sampleRate)`
Sets the host sample rate in Hz (`8000.0` to `200000.0`) and updates the input (`sampleRate -> 44100`) and output (`44100 -> sampleRate`) windowed-sinc resamplers for all filters owned by `client`. Call this inside VST `setSampleRate()` / `resume()`.

#### `int AFBSetBlockSize(int client, int blockSize)`
Sets the maximum host audio buffer size in sample frames (`0` to `4096`) and updates latency compensation calculations. Call this inside VST `setBlockSize()`.

#### `int AFBGetLatency(int client)`
Returns the exact round-trip latency in **host sample frames** (combining double host block buffering, the configured USB Isochronous ringbuffer latency from Control Panel, and the 160-sample SRC/anti-click filter group delay):
$$\text{Latency}_{\text{host}} = \left\lfloor \frac{2 \cdot \text{blockSize} \cdot \frac{44100}{f_s} + \frac{\text{latency}_{\text{cfg}}}{2} \cdot 88.2 + 160}{\frac{44100}{f_s}} \right\rfloor$$
Pass this value directly to VST `setInitialDelay()`.

#### `int AFBLogOut(int client)`
Releases the client slot and automatically frees any hardware filters still owned by `client`.

---

### Filter Allocation & Parameter Control

#### `int AFBGetFilter(int client)`
Allocates one of the 16 hardware analog filters (`0x1AFB0000 | (seq << 4) | ch`) with default priority `13` (`AFB_PRIORITY_DEFAULT`):
- Prefers completely unallocated filters first.
- Otherwise steals the **oldest** filter at the **lowest priority** (`1..13`), copying its state to a shadow fadeout slot so the previous owner receives a smooth anti-click ramp-down before `AFBProcess()` returns `AFB_ERR_FILTER_STOLEN` (`-9`).
- Never steals filters locked at priority `14` or `15`. Returns `AFB_ERR_NO_FREE_FILTER` (`-2`) if all 16 filters are locked.

#### `int AFBFreeFilter(int filter)`
Frees the specified hardware filter immediately.

#### `int AFBSetFilterCutoffMode(int filter, int mode)`
- `AFB_CUTOFF_SEMITONES` (`0`): `cutoff` in `AFBSetFilterParameters()` is interpreted as linear MIDI note pitch (`69.0f = 440.0 Hz`, `21.0f = 27.5 Hz`). Best for polyphonic synthesizers like `PPG red.dll` with keytracking and pitch-modulated envelopes.
- `AFB_CUTOFF_HZ` (`1`): `cutoff` is interpreted in Hertz (`12.29f .. 20000.0f`), converted internally via $\text{pitch} = 17.31234 \cdot \ln(0.12231221 \cdot f_{\text{Hz}})$. Default in `CAFBFilter` (`rot.dll` and `messing.dll`).

#### `int AFBSetFilterType(int filter, int type)`
- `AFB_FILTER_24DB` (`0`): 4-pole **24 dB/oct** resonant lowpass (hardware default).
- `AFB_FILTER_12DB` (`1`): 2-pole **12 dB/oct** resonant lowpass.

#### `int AFBSetFilterParameters(int filter, float cutoff, float resonance, float drive, float cutoffGlide, float outputGain, int deltaFrames)`
Queues a timestamped parameter update in the filter's 512-event block queue:
- `cutoff`: MIDI semitones (`mode 0`) or Hz (`mode 1`, `12.29f .. 20000.0f`). Interpolated through the filter's 12-point per-channel 16-bit DAC calibration table.
- `resonance`: `0.0f .. 1.0f`. Values above `~0.78f .. 0.893f` transition into analog self-oscillation.
- `drive`: `0.0f .. 1.0f`. Controls the post-filter analog overdrive VCA across a `0 .. +54 dB` range using a quartic curve:
  $$\text{DAC}_{\text{VCA}} = \left(\text{drive}^4 \cdot 0.84 + 0.148\right) \cdot 65536$$
  At `drive = 0.0f`, $\text{DAC}_{\text{VCA}} \approx \text{0x25E0}$ (unity gain); at `drive = 1.0f`, $\text{DAC}_{\text{VCA}} \approx \text{0xFCAC}$ (~`50,000%` / `+54 dB` saturation).
- `cutoffGlide`: `0.0f .. 0.99f`. Controls per-millisecond 1-pole cutoff CV smoothing (`coeff = max(0.01f, 1.0f - cutoffGlide)`). `0.0f` steps immediately; `0.90f` glides smoothly.
- `outputGain`: `0.0f .. 1.0f`. Digital post-return gain scalar (`1.0f` unity).
- `deltaFrames`: Sample offset `[0 .. sampleFrames - 1]` within the next `AFBProcess()` block.

#### `int AFBSetFilterPriority(int filter, int priority)`
Sets voice-stealing priority (`0..15`):
- `0`: Immediately frees the filter (`AFBFreeFilter(filter)`).
- `1..13`: Stealable pool (`1` stolen first, `13` default). Polyphonic synths lower priority during envelope release (`1..6`) and raise priority during note-on (`8..13`).
- `14..15`: Locked/non-stealable (insert effects on master/group buses).

---

### Real-Time & Offline Audio Streaming

#### `int AFBProcess(int filter, const float *in, float *out, int sampleFrames)`
Streams `sampleFrames` of mono 32-bit IEEE float audio (`-1.0f .. +1.0f`) through the allocated analog filter channel.
- `in` and `out` may safely point to the same buffer (in-place processing).
- Automatically performs host-to-44.1 kHz resampling, `float -> int16` conversion into the USB Isochronous OUT ringbuffer, `int16 -> float` extraction from the USB Isochronous IN ringbuffer, 44.1 kHz-to-host resampling, `outputGain` scaling, and anti-click fade-in/fade-out.
- Returns `0` (`AFB_OK`), `-9` (`AFB_ERR_FILTER_STOLEN`), `-5` (`AFB_ERR_INVALID_FILTER`), or `-1` (`AFB_ERR_GENERAL`).

#### `int AFBSetBlocking(int blocking)` / `int AFBGetBlocking(void)`
Because the AFB16 processes audio through physical analog circuitry in real time (`1 ms` per USB frame), DAWs performing **offline export / faster-than-realtime bounce** would otherwise call `AFBProcess()` faster than the USB bus advances.
- Inside VST `processReplacing()`, query `getCurrentProcessLevel()`:
  - When `level == 4` (`kVstProcessLevelOffline`), call `AFBSetBlocking(1)` so `AFBProcess()` sleeps to pace the host to 1x real-time hardware speed.
  - Otherwise call `AFBSetBlocking(0)` for zero-wait real-time ASIO operation.

---

## Internal / Control Panel Functions (11 Exports, `AFBInit(0x16111964)`)

| Function | Signature | Description |
| :--- | :--- | :--- |
| `AFB_getConst` | `int AFB_getConst(AFBConst *c)` | Reads `1,056`-byte `AFBConst` calibration & latency table from `Software\Waldorf\AFB16` (`1` = loaded from registry, `2` = initialized factory defaults). |
| `AFB_setConst` | `int AFB_setConst(const AFBConst *c)` | Writes `AFBConst` to registry and updates live 12-point float DAC tables in `"afbmem"`. |
| `AFB_UploadFirmware` | `int AFB_UploadFirmware(const char *filename)` | Uploads `.afb` firmware file (up to `16 KB`) over Isochronous OUT Pipe 0. |
| `AFB_FirmwareVersion` | `const char *AFB_FirmwareVersion(void)` | Queries live firmware string from USB String Descriptor 4. |
| `AFB_LedMask` | `int AFB_LedMask(void)` | Returns `0x10000 \| 16-bit active filter mask` when online, `0` when offline. |
| `AFB_TuneFilters` | `int AFB_TuneFilters(void)` | Starts background 7-point self-oscillation frequency counter tuning (`27.5 Hz .. 7.04 kHz`) across all 16 filters. |
| `AFB_Calibrate` | `int AFB_Calibrate(void)` | Starts background sweep of all 32 8-bit serial trimpot DACs (`trimPotA`, `trimPotB` × 16 filters). |
| `AFB_StopTuning` | `int AFB_StopTuning(void)` | Cancels active tuning/calibration thread and restores pre-tuning `AFBConst`. |
| `AFB_TuneState` | `int AFB_TuneState(void)` | Returns `0` (idle), `1` (calibrating), or `2..8` (tuning step `1..7`). |
| `AFB_TuneMeasuredFrq` | `float AFB_TuneMeasuredFrq(int filterIdx)` | Returns live measured self-oscillation frequency in Hz for channel `0..15`. |
| `AFB_GetTuneAudio` | `int AFB_GetTuneAudio(int16_t *buf, int maxSamples)` | Copies live 16-bit PCM tuning waveform for Control Panel scope/monitoring. |
