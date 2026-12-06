# Waldorf AFB16 (Analog Filter Bank 16) — Complete Technical Architecture & Reverse-Engineering Manual

## 1. Hardware & Historical Overview

Released in summer 2003 by **Waldorf-Music AG** (engineered by **Stefan Stenzel**, VST suite by **Wolfram M. Franke**, concept by **Wolfgang Düren**), the **AFB16** is a 19-inch 2U rackmount external **16-channel digitally controlled analog filter and VCA overdrive subsystem** tethered to a host PC over **USB 2.0 High-Speed (480 Mbps) Isochronous** streaming.

- **Production Era**: Mid-2003 to February 4, 2004 (insolvency of original Waldorf-Music AG). Estimated surviving hardware population is in the low dozens worldwide.
- **Internal PCB Architecture** (verified from official high-resolution [`afb_board.tif`](../waldorf_official/Photos/Photos/afb_board.tif), silkscreen `AFB 1.4` / `REV 1.4`):
  - **4 × Vertical 4-Voice Analog Filter SIMMs** (`16` discrete resonant lowpass filters + post-filter saturation VCAs total, evolved directly from the Waldorf Q+ Analog Filter Module / AFM). Each channel switches between **4-pole 24 dB/oct** (`type 0`) and **2-pole 12 dB/oct** (`type 1`) lowpass slopes and self-oscillates cleanly across `27.5 Hz .. >7 kHz`.
  - **1 × CV / Demux Control Card** + **1 × 16-Channel 16-Bit ADC/DAC Audio Converter Card** (`44.1 kHz` nominal sample rate).
  - **USB 2.0 High-Speed Digital & DAC Daughterboard**: Features Analog Devices **`AD7545AKR`** 12-bit/16-bit-scaled CMOS multiplying DACs for rapid per-channel CV updates (`Cutoff`, `Resonance`, `Overdrive VCA`) plus **four 8-channel 8-bit serial trimpot DAC banks** (`32` trimpots total = `trimPotA` and `trimPotB` per filter) for automated factory/user offset & gain calibration.

---

## 2. Solving the 23-Year PCMCIA / NEC USB 2.0 Mystery

Historically, AFB16 owners found that the unit **only worked on Windows XP SP1 with NEC `uPD720100` PCI or PCMCIA CardBus USB 2.0 controllers** and failed to stream on SiS `7001`, VIA, Intel ICH, or later Windows releases.

Full disassembly of [`AFB16usb.sys`](../waldorf_official/System/System/afb_driver/afb_driver/AFB16usb.sys) (`v1.1.1.1`, built `2003-07-16`, internal source path `c:\projects\waldorf\afb16\afbdrv\win\source\isostream.c`) pinpointed the exact root cause at `0x000119e6 .. 0x00011ba0`:

1. **Missing `USBD_START_ISO_TRANSFER_ASAP` (`0x00000004`)**:
   - When `AFB16usb.sys` allocates its continuous 32 ms (`256` High-Speed microframe, `sizeof(URB) = 0xC60`) `URB_FUNCTION_ISOCH_TRANSFER` (`0x000A`) requests:
     - On **Pipe 0 (Isochronous OUT)** (`0x11a6e..0x11acb`), it zeroes the URB with `rep stosd` and leaves `UrbIsochronousTransfer.TransferFlags = 0x00000000` and `StartFrame = 0`.
     - On **Pipe 1 (Isochronous IN)** (`0x11b71`), it sets `TransferFlags = 0x00000003` (`USBD_TRANSFER_DIRECTION_IN | USBD_SHORT_TRANSFER_OK`) and `StartFrame = 0`.
   - Neither pipe sets **`USBD_START_ISO_TRANSFER_ASAP` (`0x00000004`)**, nor does the driver compute `USBD_QueryBusTime` `CurrentUSBFrame` offsets!
   - Early Windows XP `usbehci.sys` paired with NEC `uPD720100` tolerated `StartFrame = 0` without `ASAP`, whereas stricter host controller drivers and modern Windows `USBXHCI.SYS` immediately fail the URB with `USBD_STATUS_BAD_START_FRAME` (`0xC000000A`).
   - *(Ironically, Waldorf's firmware upload handler at `IOCTL 0x80002024` DID pass `TransferFlags = 4` [`USBD_START_ISO_TRANSFER_ASAP`], proving it was a simple oversight in `isostream.c`!)*
2. **Hardcoded 32-Bit Kernel-to-User Pointer Mapping (`WOW64` / `x64` Blocker)**:
   - IOCTLs `0x80002008` and `0x80002018` call `MmMapLockedPagesSpecifyCache(Mdl, UserMode, MmCached, NULL, FALSE, NormalPagePriority)` and require `OutputBufferLength == 4`, writing a 32-bit `PVOID` into `AssociatedIrp.SystemBuffer`.

Both bugs are permanently eliminated by our user-mode WinUSB runtime ([`afb16_winusb.c`](../driver_x64/src/afb16_winusb.c)), which uses `WinUsb_WriteIsochPipeAsap` and `WinUsb_ReadIsochPipeAsap`.

---

## 3. USB Descriptors & Endpoint Topology

| Parameter | Value | Notes |
| :--- | :--- | :--- |
| **USB Speed** | USB 2.0 High-Speed (`480 Mbps`) | `125 µs` microframes (`8` microframes per `1 ms` frame) |
| **Vendor / Product ID** | `VID_12E6` / `PID_0012` | Matches `USB\VID_12E6&PID_0012` in [`AFB16usb.inf`](../waldorf_official/System/System/afb_driver/afb_driver/AFB16usb.inf) |
| **Device Interface GUID** | `{8C060166-C600-455E-AA05-6F6019BB58DA}` | Registered by both `AFB16usb.sys` and `AFB16_WinUSB_x64.inf` |
| **String Descriptor 3** | 16-char ASCII Serial Number | e.g. `"A000000000000000"` |
| **String Descriptor 4** | ASCII Firmware Version | e.g. `"0.2"` |
| **Pipe 0 (Isochronous OUT)** | `1,580` (`0x62C`) bytes / `1 ms` | Sliced across 8 microframes (`50,560` = `0xC580` B per 32 ms URB) |
| **Pipe 1 (Isochronous IN)** | `1,536` (`0x600`) bytes / `1 ms` | `8` microframes × `192` (`0xC0`) bytes `wMaxPacketSize` (`49,152` = `0xC000` B per 32 ms URB) |

---

## 4. Legacy WDM Driver (`AFB16usb.sys`) IOCTL Table

All IOCTLs use `DEVICE_TYPE = 0x8000`, `METHOD_BUFFERED`:

| IOCTL Code | Function | Input / Output | Internal Behavior in `AFB16usb.sys` |
| :--- | :--- | :--- | :--- |
| `0x80002000` | Query Driver Version | Out: ASCII string | Copies `"1.0"` |
| `0x80002004` | Start Isoch Stream | None | Allocates `0x1860D0` NonPagedPool (`'AFBX'`), primes dual 32 ms Isoch URBs |
| `0x80002008` | Map DMA Buffer | Out: `4` B (`void*`) | Maps `0x1860D0` kernel DMA pool into calling 32-bit process |
| `0x8000200C` | Get Firmware Version | Out: `<= 64` B ASCII | Reads USB String Descriptor `4` |
| `0x80002010` | Unmap DMA Buffer | In: `4` B (`void*`) | Calls `MmUnmapLockedPages` |
| `0x80002014` | Stop Isoch Stream | None | Cancels active Isoch IRPs and frees `'AFBX'` pool |
| `0x80002018` | Start & Map Stream | Out: `4` B (`void*`) | Combined `0x80002004` + `0x80002008` (primary call used by `afb16.dll`) |
| `0x80002020` | Reset / Re-init Stream | None | Stops and restarts Isoch URBs |
| `0x80002024` | Upload `.afb` Firmware | In: `<= 16,384` B | Stops stream, transmits firmware over Pipe 0 with `USBD_START_ISO_TRANSFER_ASAP` (`4`) |

---

## 5. USB Isochronous Wire Protocol (100% Byte-Verified)

### 5.1 Isochronous OUT Frame (`1,580` bytes = `0x62C` every `1 ms`)

| Frame Offset | Size | Type | Value / Description |
| :--- | :---: | :---: | :--- |
| `+0x000` | `2` | `uint16_t` | **Sync Word**: `0xAFB0 \| (frameIdx & 7)` (`0xAFB0 .. 0xAFB7`) |
| `+0x002` | `2` | `uint16_t` | **Frame Sample Count**: `44` (`0x002C`) or `45` (`0x002D`) samples |
| `+0x004` | `2` | `uint16_t` | **Filter Slope Mask**: Bit `ch = 0` -> **24 dB/oct**, Bit `ch = 1` -> **12 dB/oct** |
| `+0x006` | `2` | `uint16_t` | **Reserved**: `0x0000` |
| `+0x008` | `2` | `uint16_t` | **Control Mode**: `0x0000` normal, `0x0001` tune/self-osc, `0x0003` cal triangle, `0x0007` latch trimpots |
| `+0x00A .. +0x629` | `1,568` | `16 × 98 B` | **16 Channel Sub-Blocks** (`ch = 0..15`, stride `0x62` = `98` bytes; see below) |
| `+0x62A` | `2` | `uint16_t` | **End-of-Frame Trailer**: `0xDEAD` |

#### Per-Channel OUT Sub-Block (`98` bytes = `0x62` at `frame + 0x00A + ch * 0x62`)

| Sub-Offset | Size | Type | Description |
| :--- | :---: | :---: | :--- |
| `+0x00` | `2` | `uint16_t` | **Channel Tag**: `0xDA00 + ch` (`0xDA00 .. 0xDA0F`, `"DA"` = DAC) |
| `+0x02` | `2` | `uint16_t` | **Cutoff CV DAC**: `0x0000 .. 0xFFFF` (`0xF000` during cal) |
| `+0x04` | `2` | `uint16_t` | **Resonance CV DAC**: `0x0000 .. 0xFFFF` (`0xF000` during self-oscillation tuning) |
| `+0x06` | `2` | `uint16_t` | **Overdrive VCA DAC**: `0x0000 .. 0xFFFF` (`~0x25E0` unity, `0x3000` tune, `0xFCAC` `+54 dB` max drive) |
| `+0x08 .. +0x61` | `90` | `int16_t[45]` | **44 or 45 signed 16-bit PCM DAC samples** *(Note: when `(ControlMode & 6) == 6`, `Ch0 +0x08..+0x2F` carries the `20 × uint16_t` packed serial trimpot words!)* |

---

### 5.2 Isochronous IN Frame (`1,536` bytes = `0x600` every `1 ms`)

Consists of **16 contiguous `96`-byte (`0x60`) ADC Channel Sub-Blocks** (`frame + ch * 0x60`):

| Sub-Offset | Size | Type | Description |
| :--- | :---: | :---: | :--- |
| `+0x00` | `2` | `uint16_t` | **Channel Sync**: `0xAD00 \| ch` (or `0xAC00 \| ch`; `(hdr & 0xFE00) == 0xAC00`, `"AC"` = ADC) |
| `+0x02` | `2` | `uint16_t` | **Telemetry Word**: On `ch == 1` (`frame + 0x062`) when `ch1Hdr == 0xAD03`, reports hardware FIFO fill level |
| `+0x04` | `2` | `uint16_t` | **Valid ADC Sample Count**: `44` (`0x002C`) or `45` (`0x002D`) |
| `+0x06 .. +0x5F` | `90` | `int16_t[45]` | **44 or 45 signed 16-bit PCM ADC samples** returned from analog filter `ch` |

---

### 5.3 Closed-Loop 44.1 kHz FIFO Phase-Locked Loop (PLL)

Because `44,100 Hz / 1,000 frames/sec = 44.1 samples/ms`, the host alternates nine `44`-sample frames and one `45`-sample frame using integer accumulator `fifoAcc` (target `0x384 = 900`):
- Each `1 ms` OUT frame:
  - If `fifoAcc > 900`: `fifoAcc -= 9`, emit `45` samples (`0x002D`).
  - Else (`fifoAcc <= 900`): `fifoAcc += 1`, emit `44` samples (`0x002C`).
- Every `256` IN frames (`256 ms`), the driver reads the AFB16's live hardware FIFO depth at `inFrame + 0x062`, scales by `1.25` (`val + (val >> 2)`), clamps to `[836, 990]`, and updates `fifoAcc` so host and hardware crystal clocks never drift or underrun!

---

## 6. Analog Calibration, Tuning & Trimpot Bit-Packing Math

### 6.1 32-Trimpot Serial DAC Bit-Packing (`afb16.dll` `0x10005cd0` & `0x10005e80`)
Each of the 16 filters has two 8-bit digital trimpots (`trimPotA` at `AFBFilterAdjust +0x1C` and `trimPotB` at `+0x1D`, factory default `0x80 = 128`). They are grouped into **4 banks of 8 channels**:
- **Bank 0**: Even filters (`0, 2, .. 14`) `trimPotB`
- **Bank 1**: Even filters (`0, 2, .. 14`) `trimPotA`
- **Bank 2**: Odd filters (`1, 3, .. 15`) `trimPotB`
- **Bank 3**: Odd filters (`1, 3, .. 15`) `trimPotA`

Each channel forms a 10-bit serial word $w_k = (\text{bank} \ll 8) \mid \text{val}_k$ ($k = 0 \dots 7$), and all eight 10-bit words (`80` bits) are packed MSB-first into five 16-bit words (`10` bytes per bank × `4` banks = `40` bytes = `20` `uint16_t` words).

### 6.2 7-Point Self-Oscillation Tuning & 12-Point Cutoff Interpolation
`AFB_TuneFilters()` sets `ControlMode = 0x0001` (`Resonance DAC = 0xF000`, `Drive DAC = 0x3000`, zero audio input), causing all 16 analog filters to self-oscillate as pure sine oscillators. Using zero-crossing period measurement on the returned 44.1 kHz ADC streams, `afb16.dll` binary-searches the 16-bit Cutoff CV DAC at **7 targets spaced by 16 semitones** (1 octave + major third):

| Table Index | MIDI Note | Target Frequency | Factory Default DAC |
| :---: | :---: | :---: | :---: |
| `cutoffDac[0..1]` | `-11`, `5` | Extrapolated sub-audio | `0x0000`, `0x0000` |
| `cutoffDac[2]` | `21` (A0) | `27.50 Hz` | `0x1128` (`4,392`) |
| `cutoffDac[3]` | `37` (C#2) | `69.30 Hz` | `0x25A2` (`9,634`) |
| `cutoffDac[4]` | `53` (F3) | `174.61 Hz` | `0x3A1C` (`14,876`) |
| `cutoffDac[5]` | `69` (A4) | `440.00 Hz` | `0x4E96` (`20,118`) |
| `cutoffDac[6]` | `85` (C#6) | `1,108.73 Hz` | `0x6310` (`25,360`) |
| `cutoffDac[7]` | `101` (F7) | `2,793.83 Hz` | `0x778A` (`30,602`) |
| `cutoffDac[8]` | `117` (A8) | `7,040.00 Hz` | `0x8C04` (`35,844`) |
| `cutoffDac[9..11]` | `133`, `149`, `165` | Extrapolated ultrasonic | `0xA07E`, `0xB4F8`, `0xC972` |

---

## 7. `.afb` Firmware Format & Stefan Stenzel's Easter Eggs

 Stefan Stenzel hid his birthday (**16 November 1964**) in two separate subsystems of `afb16.dll`:
1. **`AFBInit(0x16111964)`**: Passing `0x16111964` to `AFBInit()` unlocks exports `17..27` (`AFB_getConst` through `AFB_GetTuneAudio`) for `afb16.cpl`.
2. **`.afb` Firmware Serial Stamping (`0x10003f57..0x10004222`)**:
   - `.afb` firmware files are up to `16,384` bytes (`8,192` 16-bit little-endian words), where `word[2]` stores the payload word count $N$.
   - When `HKLM\Software\Waldorf\AFB16\Debug` has bit `2` (`0x04`) set, `AFB_UploadFirmware()` opens resource dialog `101` prompting for the 16-character unit serial number (`"A000000000000000"`), writes magic word **`0x1964`** + the 16 ASCII serial bytes at word offset $N - 18$, and adjusts the 16-bit MMX word-sum checksum so the entire firmware image sums to **`0x1611`** (`16.11` + `1964`)!

---

## 8. Original 2003 `"afbmem"` & Kernel DMA Memory Maps (Reference)

### `"afbmem"` Shared Section (`0x183EA8` = `1,588,904` bytes in 2003 `afb16.dll`)
- `+0x000000 .. +0x041A3F`: `16 × 0x41A4` (`16,804` B) active `FilterSlot[0..15]` structs (resampler delay lines, 512-entry `AFBParamEvent` queue, 12-point float DAC table at `+0x4150..+0x417F`).
- `+0x041A40 .. +0x08347F`: `16 × 0x41A4` shadow `StolenFadeoutFilter[0..15]` structs for click-free voice stealing.
- `+0x083480 .. +0x1839FF`: `16 × 0x10058` (`65,624` B) `ClientSlot[0..15]` structs (`sampleRate`, `blockSize`, client scratch buffers).
- `+0x183A44`: Next filter sequence counter (`0x1AFB0000`).
- `+0x183A4C`: Attached `processCount`.
- `+0x183A50`: `driverStreamActive` flag.
- `+0x183A58`: Cross-thread `CRITICAL_SECTION`.
- `+0x183A80`: `blocking` flag (`AFBSetBlocking` / `AFBGetBlocking`).
- `+0x183A84 .. +0x183EA3`: Live `AFBConst` (`0x420` = `1,056` bytes; `filter[0]` starts at `+0x183AA4`).

### `'AFBX'` Kernel DMA Buffer (`0x1860D0` = `1,597,648` bytes in 2003 `AFB16usb.sys`)
- `+0x000008 .. +0x0C5807`: `512 × 0x62C` (`1,580` B) Isochronous OUT ringbuffer (`808,960` B).
- `+0x0C5808 .. +0x185807`: `512 × 0x600` (`1,536` B) Isochronous IN ringbuffer (`786,432` B).
- `+0x185E08` / `+0x185E0C`: Kernel URB OUT / IN frame ring indices (`0..511`, advancing by `+32` per URB).
- `+0x185E24`: Hardware `controlMode` flags (`bit 0` tune, `bit 1` calibrate, `bit 2` latch trimpots).
- `+0x185E30`: Closed-loop 44.1 kHz `fifoAcc` (`900` nominal).
- `+0x185E64 .. +0x185FE3`: `16 × 0x18` (`24` B) live hardware channel status/CV blocks.
- `+0x185FE4 .. +0x18600B`: `20 × uint16_t` (`40` B) bit-packed 10-bit serial trimpot words.
- `+0x18600C`: `uint16_t` 16-bit `filterTypeMask` (`24 dB` vs `12 dB`).
