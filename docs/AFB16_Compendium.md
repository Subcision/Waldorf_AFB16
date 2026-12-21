# Waldorf AFB16 — Master Engineering Compendium & Preservation Wiki

> **Canonical single-source reference** for the **Waldorf AFB16 (Analog Filter Bank 16)** preservation archive, hardware & USB 2.0 wire-protocol reverse engineering, reconstructed 2003 C/C++ SDK, modern 64-bit/32-bit Windows 10/11 WinUSB runtime, unpacked 2003 Waldorf VST suite (**ROT**, **Messing**, **PPG Red**), and the modern **KUPFER** 64-bit VST3/VST2/Standalone workstation.

---

## Table of Contents

1. [Project History, Provenance & Credits](#1-project-history-provenance--credits)
2. [Hardware Architecture, PCB & Electrical Specifications](#2-hardware-architecture-pcb--electrical-specifications)
3. [Forensics: The 23-Year NEC / PCMCIA USB 2.0 Bug & Legacy WDM Driver](#3-forensics-the-23-year-nec--pcmcia-usb-20-bug--legacy-wdm-driver)
4. [USB Descriptors & Byte-Exact Isochronous Wire Protocol](#4-usb-descriptors--byte-exact-isochronous-wire-protocol)
5. [Analog Calibration, Trimpot Bit-Packing & 7-Point Tuning Math](#5-analog-calibration-trimpot-bit-packing--7-point-tuning-math)
6. [Firmware Format (`.afb`) & Stefan Stenzel's `0x16111964` Easter Eggs](#6-firmware-format-afb--stefan-stenzels-0x16111964-easter-eggs)
7. [Memory Maps: 2003 `"afbmem"` / `'AFBX'` vs. Modern WinUSB v2 Shared State](#7-memory-maps-2003-afbmem--afbx-vs-modern-winusb-v2-shared-state)
8. [Modern Windows 10/11 x64 & x86 WinUSB Runtime (`driver_x64/`)](#8-modern-windows-1011-x64--x86-winusb-runtime-driver_x64)
9. [Reconstructed Waldorf AFB16 C/C++ SDK Reference (`sdk/`)](#9-reconstructed-waldorf-afb16-cc-sdk-reference-sdk)
10. [Original 2003 Waldorf VST Suite & PPG Red Soundbanks (`plugins_unpacked/`)](#10-original-2003-waldorf-vst-suite--ppg-red-soundbanks-plugins_unpacked)
11. [AFB16 KUPFER — Modern 64-Bit VST3 / VST2 / Standalone Workstation (`plugin_kupfer/`)](#11-afb16-kupfer--modern-64-bit-vst3--vst2--standalone-workstation-plugin_kupfer)
12. [Windows 10/11 Installation, Calibration, DAW Setup & Build Guide](#12-windows-1011-installation-calibration-daw-setup--build-guide)
13. [Engineering Audit: Parity Status, Known Gaps & Tail Risks](#13-engineering-audit-parity-status-known-gaps--tail-risks)
14. [Complete Archival & Binary Inventory](#14-complete-archival--binary-inventory)

---

## 1. Project History, Provenance & Credits

### 1.1 Historical Timeline

The **Waldorf AFB16 (Analog Filter Bank 16)** was released in summer 2003 by **Waldorf-Music AG** (Schloss Ahrenthal, D-53489 Sinzig, Germany). It was the first commercial 19-inch rackmount hardware unit designed to stream **16 channels of real discrete analog lowpass filters and overdrive VCAs** directly into a DAW over **USB 2.0 High-Speed (480 Mbps) Isochronous** audio—with **zero analog audio jacks** on the chassis.

| Date | Milestone |
| :--- | :--- |
| **2003-01-10** | EU Declaration of Conformity signed by Wolfgang Düren (Sinzig, Germany; EN 50082-1, EN 50081-1, EN 60065). |
| **2003-03** | AFB16 User's Manual v1.0 published (Holger Steinbrink). |
| **2003-07-16** | `AFB16usb.inf` version stamped `1.1.1.1` (`DriverVer=07/16/2003,1.1.1.1`). |
| **2003-07-18** | Final 32-bit WDM driver suite compiled: `AFB16usb.sys` (`11:04 UTC`), `afb16.dll` (`11:06 UTC`), `afb16.cpl` (`11:07 UTC`). |
| **2003-09-13** | Final 32-bit VST suite compiled: `rot.dll` (`01:54 UTC`), `PPG red.dll` v1.21 (`01:56 UTC`), `messing.dll` v1.0 (`01:58 UTC`), packaged into MindVision Installer VISE `afb_plugins.exe`. |
| **2004-02-04** | Original **Waldorf-Music AG** files for insolvency—less than five months after the VST build and over 14 months before Windows XP Professional x64 Edition shipped (2005-04-25). |
| **2026-12-02** | Clean-room binary reverse engineering, SDK reconstruction, x64/x86 WinUSB driver runtime, and **AFB16 KUPFER** VST3/VST2/Standalone workstation built and archived. |

**Rarity & SDK Recovery**: Estimated surviving AFB16 hardware population is in the low dozens worldwide. Waldorf's official C/C++ SDK was never posted publicly—it was distributed exclusively via private email to `afbsdk@waldorf-music.de` (as documented in the bilingual `readme.txt`). The SDK in this repository was reconstructed byte-for-byte from `afb16.dll`, `afb16.cpl`, and the static `afblib.obj` / `CAFBFilter` wrapper linked into `rot.dll`, `messing.dll`, and `PPG red.dll`.

### 1.2 Original Waldorf Development Team (2003)

| Role | Credits |
| :--- | :--- |
| **Head / Idea & Concept** | Wolfgang Düren |
| **AFB16 Firmware & System Software** | Stefan Stenzel |
| **USB 2.0 WDM Driver (`AFB16usb.sys`)** | Dietmar Hoppe-Jagonak, Stefan Stenzel |
| **SDK (`afbsdk.h` / `afblib`)** | Wolfram M. Franke, Stefan Stenzel |
| **VST Plug-Ins (ROT, Messing, PPG Red)** | Wolfram M. Franke, Stefan Stenzel (Graphic Design for Messing: Wolfram M. Franke) |
| **Hardware Engineering** | Thomas Kircher |
| **Industrial Design & Housing** | Axel Hartmann, Holger Steinbrink (Design); Martin Neideck, Frank Schneider (Housing) |
| **Manuals, Layout & Beta Testing** | Holger "Tsching" Steinbrink, Jürgen Fornoff, Jörg Hüttner, Graham Hunter (English proofing) |

---

## 2. Hardware Architecture, PCB & Electrical Specifications

### 2.1 Physical & Electrical Specifications

Verified from the official English manual (`afb_manual_english.pdf`, p. 60):

| Specification | Value |
| :--- | :--- |
| **Form Factor** | 19-inch 2U rackmount chassis (non-standalone; requires USB 2.0 host) |
| **Dimensions (W × H × D)** | `482 mm × 89 mm × 208 mm` |
| **Weight** | `3.6 kg` |
| **Power Supply** | Internal universal AC (`100–240 V AC`), max current `0.8 A`, max power `12 W` |
| **Rear Panel I/O** | AC power socket + USB 2.0 High-Speed jack (max cable length `5 m`). **No analog audio jacks.** |
| **Front Panel Controls** | Power button + status LED, USB activity LED, **16 analog filter activity LEDs**, signature red acrylic inlay |
| **Power-On Calibration Sequence** | Power LED lights -> USB LED lights when host detected -> 16 filter LEDs illuminate during boot-time analog circuit calibration -> filter LEDs extinguish when ready. Reset by power-cycling the front-panel switch. |
| **Regulatory Compliance** | CE (`89/336/EC`, `EN 50082-1:1992`, `EN 50081-1:1992`, `EN 60065:1993`), FCC Part 15 Class B, Canadian DOC Class B |

### 2.2 Internal `REV 1.4` PCB Architecture

Verified from the official high-resolution internal board photograph ([`waldorf_official/Photos/Photos/afb_board.tif`](../waldorf_official/Photos/Photos/afb_board.tif), silkscreen `AFB 1.4` / `REV 1.4`):

```
                   +-------------------------------------------+
                   |         USB 2.0 High-Speed (480 Mbps)     |
                   |    Isoch OUT (1580 B/ms) / IN (1536 B/ms) |
                   +---------------------+---------------------+
                                         |
                   +---------------------v---------------------+
                   |   USB 2.0 Digital & CV DAC Daughterboard  |
                   | - AD7545AKR Multiplying DACs (Cutoff/Res/ |
                   |   Drive per channel)                      |
                   | - 4 x 8-ch 8-bit Serial Trimpot DAC Banks |
                   |   (32 trimpots: trimPotA & trimPotB x 16) |
                   +----------+--------------------+-----------+
                              |                    |
               +--------------v--------+  +--------v-----------------+
               |  CV / Demux Control   |  | 16-Ch 16-Bit ADC / DAC   |
               |  Card (S/H & Slopes)  |  | Audio Converter Card     |
               +--------------+--------+  | (Nominal 44.1 kHz PCM)   |
                              |           +--------+-----------------+
                              |                    |
        +---------------------+--------------------+---------------------+
        |                     |                    |                     |
  +-----v-----+         +-----v-----+        +-----v-----+         +-----v-----+
  | Filter    |         | Filter    |        | Filter    |         | Filter    |
  | SIMM #1   |         | SIMM #2   |        | SIMM #3   |         | SIMM #4   |
  | Ch 01..04 |         | Ch 05..08 |        | Ch 09..12 |         | Ch 13..16 |
  +-----------+         +-----------+        +-----------+         +-----------+
    Each channel: Discrete 24 dB / 12 dB Resonant Lowpass Filter -> +54 dB Overdrive VCA
```

Key hardware subsystems:
- **4 × Vertical 4-Voice Analog Filter SIMMs** (`16` discrete channels total), evolved directly from the **Waldorf Q+ Analog Filter Module (AFM)**.
- **Per-Channel Signal Path**: `16-bit 44.1 kHz DAC -> Discrete Analog Resonant Lowpass Filter (switchable 4-pole 24 dB/oct or 2-pole 12 dB/oct) -> Post-Filter Analog Overdrive VCA (0 to +54 dB / ~50,000% gain) -> 16-bit 44.1 kHz ADC`.
- **Self-Oscillation**: All 16 channels self-oscillate cleanly as pure analog sine waves across `27.5 Hz .. >7,040 Hz` when Resonance exceeds `~75%–82%` (analog component tolerances make exact onset channel-specific; `>82%` guarantees oscillation).
- **CV & Calibration DACs**: Analog Devices **`AD7545AKR`** CMOS multiplying DACs update Cutoff, Resonance, and VCA Drive every `1 ms`, paired with **32 digital trimpots** (`4 banks × 8 channels × 8 bits`, `trimPotA` and `trimPotB` per channel) for automated DC offset and gain calibration.

---

## 3. Forensics: The 23-Year NEC / PCMCIA USB 2.0 Bug & Legacy WDM Driver

### 3.1 Solving the NEC `uPD720100` / PCMCIA Compatibility Mystery

For over two decades, AFB16 owners observed that the rack **only streamed reliably on Windows XP SP1 with NEC `uPD720100` PCI or PCMCIA CardBus USB 2.0 controllers**, failing outright on SiS `7001` (explicitly listed as broken in Waldorf's 2003 `readme.txt`), VIA, Intel ICH, and every newer version of Windows.

Full disassembly of [`AFB16usb.sys`](../waldorf_official/System/System/afb_driver/afb_driver/AFB16usb.sys) (`v1.1.1.1`, compiled `2003-07-18`, internal source path `c:\projects\waldorf\afb16\afbdrv\win\source\isostream.c`) isolated two fatal defects:

1. **Missing `USBD_START_ISO_TRANSFER_ASAP` (`0x00000004`) in `isostream.c` (`0x000119e6 .. 0x00011ba0`)**:
   - `AFB16usb.sys` allocates continuous 32 ms (`256` High-Speed microframe, `sizeof(URB) = 0xC60`) `URB_FUNCTION_ISOCH_TRANSFER` (`0x000A`) URBs.
   - On **Pipe 0 (Isoch OUT)** (`0x11a6e..0x11acb`), it zeroes the URB via `rep stosd`, leaving `TransferFlags = 0x00000000` and `StartFrame = 0`.
   - On **Pipe 1 (Isoch IN)** (`0x11b71`), it sets `TransferFlags = 0x00000003` (`USBD_TRANSFER_DIRECTION_IN | USBD_SHORT_TRANSFER_OK`) and `StartFrame = 0`.
   - Neither pipe sets **`USBD_START_ISO_TRANSFER_ASAP` (`0x00000004`)**, nor queries `USBD_QueryBusTime` for a valid future `StartFrame`.
   - Early Windows XP SP1 `usbehci.sys` paired with NEC `uPD720100` silently forgave `StartFrame = 0` without `ASAP`; stricter EHCI stacks and modern Windows `USBXHCI.SYS` reject the URB immediately with `USBD_STATUS_BAD_START_FRAME` (`0xC000000A`).
   - *Smoking gun*: Waldorf's firmware upload handler (`IOCTL 0x80002024`) **did** pass `TransferFlags = 4` (`USBD_START_ISO_TRANSFER_ASAP`), confirming the omission in `isostream.c` was an accidental oversight.

2. **Hardcoded 32-Bit Kernel-to-User Pointer Mapping (`x64` / `WOW64` Blocker)**:
   - IOCTLs `0x80002008` and `0x80002018` call `MmMapLockedPagesSpecifyCache(Mdl, UserMode, MmCached, NULL, FALSE, NormalPagePriority)` and explicitly enforce `OutputBufferLength == 4` (`cmp outLen, 4`), copying a 32-bit `PVOID` into `AssociatedIrp.SystemBuffer`. This cannot work in 64-bit kernels or across WOW64.

### 3.2 Legacy `AFB16usb.sys` IOCTL Reference

All legacy IOCTLs use `DEVICE_TYPE = 0x8000`, `METHOD_BUFFERED` on device interface `{8C060166-C600-455E-AA05-6F6019BB58DA}` (INF class `{8368B959-321B-49C0-87FC-223182D706C4}`, `AFB16device`):

| IOCTL Code | Function | Input / Output | Internal Behavior in `AFB16usb.sys` |
| :--- | :--- | :--- | :--- |
| `0x80002000` | Query Driver Version | Out: ASCII string | Copies `"1.0"` |
| `0x80002004` | Start Isoch Stream | None | Allocates `0x1860D0` NonPagedPool (`'AFBX'`), primes dual 32 ms Isoch URBs |
| `0x80002008` | Map DMA Buffer | Out: `4` B (`void*`) | Maps `0x1860D0` kernel DMA pool into calling 32-bit process |
| `0x8000200C` | Get Firmware Version | Out: `<= 64` B ASCII | Reads USB String Descriptor `4` |
| `0x80002010` | Unmap DMA Buffer | In: `4` B (`void*`) | Calls `MmUnmapLockedPages` |
| `0x80002014` | Stop Isoch Stream | None | Cancels active Isoch IRPs and frees `'AFBX'` pool |
| `0x80002018` | Start & Map Stream | Out: `4` B (`void*`) | Combined `0x80002004` + `0x80002008` (primary call used by 2003 `afb16.dll`) |
| `0x80002020` | Reset / Re-init Stream | None | Stops and restarts Isoch URBs |
| `0x80002024` | Upload `.afb` Firmware | In: `<= 16,384` B | Stops stream, sends firmware over Pipe 0 with `USBD_START_ISO_TRANSFER_ASAP` (`4`) |

---

## 4. USB Descriptors & Byte-Exact Isochronous Wire Protocol

### 4.1 USB Identifiers & Endpoint Topology

| Parameter | Value | Notes |
| :--- | :--- | :--- |
| **USB Speed** | USB 2.0 High-Speed (`480 Mbps`) | `125 µs` microframes (`8` microframes per `1 ms` USB frame) |
| **Vendor ID / Product ID** | `VID_12E6` / `PID_0012` | Hardware ID: `USB\VID_12E6&PID_0012` |
| **Device Interface GUID** | `{8C060166-C600-455E-AA05-6F6019BB58DA}` | Shared by original `AFB16usb.sys` and `AFB16_WinUSB_x64.inf` |
| **String Descriptor 3** | 16-char ASCII Serial Number | e.g. `"A000000000000000"` |
| **String Descriptor 4** | ASCII Firmware Version | e.g. `"0.2"` |
| **Pipe 0 (Isoch OUT)** | `1,580` (`0x62C`) bytes / `1 ms` | 8 microframes/ms (`50,560` B per 32 ms legacy URB; `12,640` B per 8 ms WinUSB URB) |
| **Pipe 1 (Isoch IN)** | `1,536` (`0x600`) bytes / `1 ms` | `8` microframes × `192` (`0xC0`) B `wMaxPacketSize` (`49,152` B / 32 ms; `12,288` B / 8 ms) |

### 4.2 Isochronous OUT Frame (`1,580` bytes = `0x62C` every `1 ms`)

| Frame Offset | Size | Type | Value / Description |
| :--- | :---: | :---: | :--- |
| `+0x000` | `2` | `uint16_t` | **Sync Word**: `0xAFB0 \| (frameIdx & 7)` (`0xAFB0 .. 0xAFB7`) |
| `+0x002` | `2` | `uint16_t` | **Frame Sample Count**: `44` (`0x002C`) or `45` (`0x002D`) samples |
| `+0x004` | `2` | `uint16_t` | **Filter Slope Mask**: Bit `ch = 0` -> **24 dB/oct**, Bit `ch = 1` -> **12 dB/oct** |
| `+0x006` | `2` | `uint16_t` | **Reserved**: `0x0000` |
| `+0x008` | `2` | `uint16_t` | **Control Mode**: `0x0000` normal, `0x0001` tune/self-osc, `0x0003` cal triangle, `0x0007` latch trimpots |
| `+0x00A .. +0x629` | `1,568` | `16 × 98 B` | **16 Channel Sub-Blocks** (`ch = 0..15`, stride `0x62` = `98` bytes) |
| `+0x62A` | `2` | `uint16_t` | **End-of-Frame Trailer**: `0xDEAD` |

#### Per-Channel OUT Sub-Block (`98` bytes = `0x62` at `frame + 0x00A + ch * 0x62`)

| Sub-Offset | Size | Type | Description |
| :--- | :---: | :---: | :--- |
| `+0x00` | `2` | `uint16_t` | **Channel Tag**: `0xDA00 + ch` (`0xDA00 .. 0xDA0F`, `"DA"` = DAC) |
| `+0x02` | `2` | `uint16_t` | **Cutoff CV DAC**: `0x0000 .. 0xFFFF` (`0xF000` during trimpot cal) |
| `+0x04` | `2` | `uint16_t` | **Resonance CV DAC**: `0x0000 .. 0xFFFF` (`0x0000` during cal, `0xF000` during self-osc tuning) |
| `+0x06` | `2` | `uint16_t` | **Overdrive VCA DAC**: `0x0000 .. 0xFFFF` (`~0x25E3` unity, `0x3000` tune, `0xFCAC` `+54 dB` max; calibration uses triangle `(tri << 12) + 0x2600` where `tri = frameIdx & 7` mirrored by bit 3) |
| `+0x08 .. +0x61` | `90` | `int16_t[45]` | **44 or 45 signed 16-bit PCM DAC samples** (slot `[44]` zeroed when `numSamples == 44`). *Special*: When `(ControlMode & 6) == 6`, **Ch0 PCM (`frame + 0x012 .. +0x039`)** carries the `20 × uint16_t` packed serial trimpot words! |

### 4.3 Isochronous IN Frame (`1,536` bytes = `0x600` every `1 ms`)

Consists of **16 contiguous `96`-byte (`0x60`) ADC Channel Sub-Blocks** (`frame + ch * 0x60`):

| Sub-Offset | Size | Type | Description |
| :--- | :---: | :---: | :--- |
| `+0x00` | `2` | `uint16_t` | **Channel Sync**: `0xAD00 \| ch` or `0xAC00 \| ch` (validated via `(hdr & 0xFE00) == 0xAC00`, channel = `hdr & 0x0F`) |
| `+0x02` | `2` | `uint16_t` | **Telemetry Word**: On `ch == 1` (`frame + 0x062`) when `(ch1Hdr & 0x7F0F) == 0x2D03` (e.g. `0xAD03`), reports live hardware FIFO fill level |
| `+0x04` | `2` | `uint16_t` | **Valid ADC Sample Count**: `44` (`0x002C`) or `45` (`0x002D`) |
| `+0x06 .. +0x5F` | `90` | `int16_t[45]` | **44 or 45 signed 16-bit PCM ADC samples** returned from analog filter `ch` |

### 4.4 Closed-Loop 44.1 kHz FIFO Phase-Locked Loop (PLL)

Because `44,100 Hz / 1,000 frames/s = 44.1 samples/ms`, the host emits nine `44`-sample frames and one `45`-sample frame per `10 ms` using integer accumulator `fifoAcc` (nominal `900` = `0x384`):

- **Every `1 ms` OUT frame**:
  - If `fifoAcc > 900`: `fifoAcc -= 9`, emit `45` samples (`0x002D`).
  - Else (`fifoAcc <= 900`): `fifoAcc += 1`, emit `44` samples (`0x002C`).
- **Every `256` IN frames (`256 ms`, `(frameIdx & 0xFF) == 0`)** (`AFB16usb.sys` `0x1147e..0x114c1`):
  - Check `ch1Hdr = *(uint16_t *)(inFrame + 0x060)`. If `(ch1Hdr & 0x7F0F) == 0x2D03`:
  - Read `hwFifo = *(uint16_t *)(inFrame + 0x062)`, scale by `1.25` (`hwFifo + (hwFifo >> 2)`), clamp to `[0x344, 0x3DE]` (`[836, 990]`), and assign `fifoAcc = hwFifo`.
  - This locks the host streaming rate to the AFB16's physical crystal oscillator without underruns or clock drift.

---

## 5. Analog Calibration, Trimpot Bit-Packing & 7-Point Tuning Math

### 5.1 Parameter-to-DAC Transfer Curves (Binary-Verified)

1. **Hz to Linear MIDI Semitones** (`AFB_CUTOFF_HZ` mode, `afb16.dll`):
   $$\text{pitch} = 17.31234 \cdot \ln\left(0.12231221 \cdot \max(f_{\text{Hz}}, 8.1758)\right)$$
   *(Note: $12 / \ln 2 \approx 17.31234049$, and $1 / 8.1757989 \approx 0.12231221$ where MIDI note `0` = `8.1758 Hz`.)*

2. **Pitch to 16-Bit Cutoff CV DAC** (`12`-point piecewise-linear table spaced by `16` semitones):
   $$\text{pos} = \frac{\text{pitch} - 21.0}{16.0} + 2.0 \quad \text{(clamped to } [0, 11]\text{)}$$
   Linearly interpolated between `cutoffDac[idx]` and `cutoffDac[idx + 1]`.

3. **Resonance (`0.0 .. 1.0`) to 16-Bit Resonance CV DAC** (two-slope breakpoint at `0.893`):
   $$\text{DAC}_{\text{res}}(r) = \begin{cases} \dfrac{r}{0.893} \cdot 0.78 \cdot 65535 & r < 0.893 \\[8pt] \left(0.78 + \dfrac{r - 0.893}{0.107} \cdot 0.22\right) \cdot 65535 & r \ge 0.893 \end{cases}$$

4. **Drive (`0.0 .. 1.0`) to 16-Bit Overdrive VCA DAC** (quartic `0 .. +54 dB` curve):
   $$\text{DAC}_{\text{VCA}}(d) = \left(d^4 \cdot 0.84 + 0.148\right) \cdot 65536$$
   - `d = 0.0` -> `0x25E3` (`9,699`) = unity VCA gain (`0 dB`).
   - `d = 1.0` -> `0xFCAC` (`64,684`) = `+54 dB` (~`50,000%`) analog VCA overdrive.

5. **Cutoff Glide (`0.0 .. 0.99`)**:
   Per-millisecond 1-pole exponential smoother: $\text{coeff} = \text{clamp}(1.0 - \text{cutoffGlide},\ 0.01,\ 1.0)$, updated as `currentPitch += (targetPitch - currentPitch) * coeff`.

### 5.2 32-Trimpot 10-Bit Serial DAC Bit-Packing (`afb16.dll` `0x10005cd0` & `0x10005e80`)

Each of the 16 filters has two 8-bit serial trimpots (`trimPotA` at `AFBFilterAdjust +0x1C`, `trimPotB` at `+0x1D`, factory default `0x80 = 128`). They map into **4 serial DAC banks of 8 channels**:

| Bank | Channels Mapped |
| :---: | :--- |
| **Bank 0** | Even filters (`0, 2, 4, 6, 8, 10, 12, 14`) -> `trimPotB` |
| **Bank 1** | Even filters (`0, 2, 4, 6, 8, 10, 12, 14`) -> `trimPotA` |
| **Bank 2** | Odd filters (`1, 3, 5, 7, 9, 11, 13, 15`) -> `trimPotB` |
| **Bank 3** | Odd filters (`1, 3, 5, 7, 9, 11, 13, 15`) -> `trimPotA` |

Each channel forms a 10-bit word $w_k = ((\text{bank} \ \&\ 3) \ll 8) \mid \text{val}_k$ for $k = 0 \dots 7$. The 80 bits pack MSB-first into **five `uint16_t` words per bank** (`20` words = `40` bytes total, transmitted in OUT `frame + 0x012` when `ControlMode` has bits `0x06` set):

```c
out5[0] = (uint16_t)(((w7 << 14) | (w6 << 4)) >> 8);
out5[1] = (uint16_t)(((w6 << 20) | (w5 << 10) | w4) >> 8);
out5[2] = (uint16_t)(((w4 << 16) | (w3 << 6)) >> 8);
out5[3] = (uint16_t)(((w3 << 22) | (w2 << 12) | (w1 << 2)) >> 8);
out5[4] = (uint16_t)(((w1 << 18) | (w0 << 8)) >> 8);
```

### 5.3 7-Point Self-Oscillation Tuning & 12-Point Calibration Table

`AFB_TuneFilters()` sets `ControlMode = 0x0001` (`Resonance DAC = 0xF000`, `Drive DAC = 0x3000`, zero audio input), turning all 16 filters into pure sine oscillators. Measuring zero-crossing periods on the 44.1 kHz ADC return streams, the runtime binary-searches `cutoffDac[2..8]` at **7 frequencies spaced by 16 semitones** (1 octave + major third) and linearly extrapolates `cutoffDac[0..1]` and `cutoffDac[9..11]`:

| Table Index | MIDI Note | Target Frequency | Factory Default DAC | Decimal |
| :---: | :---: | :---: | :---: | :---: |
| `cutoffDac[0]` | `-11` | Extrapolated sub-audio | `0x0000` | `0` |
| `cutoffDac[1]` | `5` | Extrapolated sub-audio | `0x0000` | `0` |
| `cutoffDac[2]` | `21` (A0) | `27.50 Hz` | `0x1128` | `4,392` |
| `cutoffDac[3]` | `37` (C#2) | `69.30 Hz` | `0x25A2` | `9,634` |
| `cutoffDac[4]` | `53` (F3) | `174.61 Hz` | `0x3A1C` | `14,876` |
| `cutoffDac[5]` | `69` (A4) | `440.00 Hz` | `0x4E96` | `20,118` |
| `cutoffDac[6]` | `85` (C#6) | `1,108.73 Hz` | `0x6310` | `25,360` |
| `cutoffDac[7]` | `101` (F7) | `2,793.83 Hz` | `0x778A` | `30,602` |
| `cutoffDac[8]` | `117` (A8) | `7,040.00 Hz` | `0x8C04` | `35,844` |
| `cutoffDac[9]` | `133` | Extrapolated ultrasonic | `0xA07E` | `41,086` |
| `cutoffDac[10]` | `149` | Extrapolated ultrasonic | `0xB4F8` | `46,328` |
| `cutoffDac[11]` | `165` | Extrapolated ultrasonic | `0xC972` | `51,570` |

*(Factory spacing is a uniform `+0x147A` = `5,242` DAC counts per 16 semitones $\approx 327.625$ counts/semitone.)*

Calibration constants persist in Windows Registry under **`HKLM\Software\Waldorf\AFB16`** (with automatic fallback to **`HKCU\Software\Waldorf\AFB16`** in WinUSB v2.0 for non-admin users):
- `REG_DWORD`: `Version` (1), `LastTuneTime` (`time_t`), `Latency` (`0x40` = 64 -> 32 ms), `LookAhead` (1), `Debug` (0)
- `REG_BINARY` (64 bytes each): `Filter1` .. `Filter16` (`AFBFilterAdjust`)

---

## 6. Firmware Format (`.afb`) & Stefan Stenzel's `0x16111964` Easter Eggs

Lead engineer **Stefan Stenzel** encoded his birthday (**16 November 1964**) across two distinct mechanisms in the original 2003 `afb16.dll`:

1. **Private Control Panel API Gate (`AFBInit(0x16111964)`)**:
   - Calling `AFBInit(0)` binds only the 17 public VST SDK functions.
   - Passing `AFB_INTERNAL_MAGIC` (`0x16111964`) unlocks exports `18..28` (`AFB_getConst` through `AFB_GetTuneAudio`) used by `afb16.cpl`.
2. **`.afb` Firmware Image & Serial Stamping (`afb16.dll` `0x10003f57..0x10004222`)**:
   - `.afb` firmware binaries are up to `16,384` bytes (`8,192` little-endian `uint16_t` words), where `word[2]` stores the payload word count $N$.
   - When `HKLM\Software\Waldorf\AFB16\Debug` has bit `2` (`0x04`) enabled, `AFB_UploadFirmware()` opens Win32 resource dialog `101` prompting for the 16-character unit serial number (e.g. `"A000000000000000"`).
   - It writes magic word **`0x1964`** followed by the 16 ASCII serial bytes at word offset $N - 18$, then adjusts the checksum word so the 16-bit MMX word-sum of the entire firmware image equals **`0x1611`** (`16.11` + `1964`).
   - Legacy `AFB16usb.sys` transmits the image over Isochronous OUT Pipe 0 via `IOCTL 0x80002024` with `USBD_START_ISO_TRANSFER_ASAP`.

*(As a homage, KUPFER also embeds `0x16111964` in its VST3 Processor Class ID `CID_KupferProcessor` and its Xorshift32 RNG seed.)*

---

## 7. Memory Maps: 2003 `"afbmem"` / `'AFBX'` vs. Modern WinUSB v2 Shared State

### 7.1 Original 2003 `"afbmem"` Shared Section (`0x183EA8` = `1,588,904` bytes)

| Offset Range | Size | Contents |
| :--- | :---: | :--- |
| `+0x000000 .. +0x041A3F` | `16 × 0x41A4` | Active `FilterSlot[0..15]` (resampler delay lines, 512-entry `AFBParamEvent` queue, 12-point float DAC table at `+0x4150..+0x417F`) |
| `+0x041A40 .. +0x08347F` | `16 × 0x41A4` | Shadow `StolenFadeoutFilter[0..15]` structs for click-free voice stealing |
| `+0x083480 .. +0x1839FF` | `16 × 0x10058` | `ClientSlot[0..15]` (`sampleRate`, `blockSize`, client scratch buffers) |
| `+0x183A44` | `4` B | Next filter sequence counter (`0x1AFB0000`) |
| `+0x183A4C` | `4` B | Attached `processCount` |
| `+0x183A50` | `4` B | `driverStreamActive` flag |
| `+0x183A58` | `24` B | Cross-thread `CRITICAL_SECTION` |
| `+0x183A80` | `4` B | `blocking` flag (`AFBSetBlocking` / `AFBGetBlocking`) |
| `+0x183A84 .. +0x183EA3` | `0x420` | Live `AFBConst` (`1,056` bytes; `filter[0]` at `+0x183AA4`) |

### 7.2 Original 2003 `'AFBX'` Kernel DMA Buffer (`0x1860D0` = `1,597,648` bytes)

| Offset Range | Size | Contents |
| :--- | :---: | :--- |
| `+0x000008 .. +0x0C5807` | `808,960` B | `512 × 0x62C` (`1,580` B) Isochronous OUT ringbuffer |
| `+0x0C5808 .. +0x185807` | `786,432` B | `512 × 0x600` (`1,536` B) Isochronous IN ringbuffer |
| `+0x185E08` / `+0x185E0C` | `4` + `4` B | Kernel URB OUT / IN frame ring indices (`0..511`, stepping `+32` per URB) |
| `+0x185E24` | `4` B | Hardware `controlMode` flags (`bit 0` tune, `bit 1` calibrate, `bit 2` latch trimpots) |
| `+0x185E30` | `4` B | Closed-loop 44.1 kHz `fifoAcc` (`900` nominal) |
| `+0x185E64 .. +0x185FE3` | `16 × 0x18` | Live hardware channel status/CV blocks |
| `+0x185FE4 .. +0x18600B` | `40` B | `20 × uint16_t` bit-packed 10-bit serial trimpot words |
| `+0x18600C` | `2` B | `uint16_t` 16-bit `filterTypeMask` (`24 dB` vs `12 dB`) |

### 7.3 Modern Cross-Bitness Shared State (`Local\WaldorfAFB16_WinUSB_v2`)

Designed with `#pragma pack(push, 8)`, **explicit fixed-width integer types**, and **zero raw pointers** so `x64\afb16.dll` and `x86\afb16.dll` map the identical binary struct simultaneously across 64-bit DAWs, 32-bit VST bridges, and `afb16.cpl`:
- **Named Objects**: File mapping `Local\WaldorfAFB16_WinUSB_v2`, mutex `Local\WaldorfAFB16_Mutex_v2`, magic `0xAFB16002`.
- **Leader Election for USB Pump**: Each attached process runs `afb_winusb_pump_thread` (`THREAD_PRIORITY_TIME_CRITICAL`). If another process holds `pumpOwnerPid` with a fresh `pumpHeartbeatMs` (`< 1500 ms`), secondary processes stay passive and share the active process's USB Isochronous pipe. If the owner exits or crashes, another process automatically promotes itself within 1.5 s.
- **Per-Channel Audio Ringbuffers**: `32,768`-sample (`AFB_PCM_RING_SAMPLES`) float TX/RX rings per filter channel at 44.1 kHz.

---

## 8. Modern Windows 10/11 x64 & x86 WinUSB Runtime (`driver_x64/`)

Replaces both `AFB16usb.sys` and 2003 `afb16.dll` using Microsoft's **WHQL-signed inbox `winusb.sys`** kernel stack—no custom ring-0 `.sys` code and no need to disable Secure Boot when paired with Zadig.

### 8.1 Key Components

- [`driver_x64/AFB16_WinUSB_x64.inf`](../driver_x64/AFB16_WinUSB_x64.inf): Binds `USB\VID_12E6&PID_0012` on `NTamd64`, `NTarm64`, and `NTx86` to inbox `winusb.inf`, registers canonical GUID `{8C060166-C600-455E-AA05-6F6019BB58DA}`, and disables USB Selective Suspend (`DeviceIdleEnabled=0`, `DefaultIdleState=0`, `UserSetDeviceIdleEnabled=0`) so analog filter bias/CV clocks never glitch.
- [`driver_x64/src/afb16_winusb.c`](../driver_x64/src/afb16_winusb.c) (1,720 lines, C11):
  - **3-Tier Device Discovery**: (1) Canonical Waldorf GUID `{8C060166-C600-455E-AA05-6F6019BB58DA}`, (2) standard `GUID_DEVINTERFACE_USB_DEVICE` (`{A5DCBF10-6530-11D2-901F-00C04FB951ED}`) filtered by `VID_12E6&PID_0012`, (3) registry scan of `HKLM\SYSTEM\CurrentControlSet\Enum\USB\VID_12E6&PID_0012\*\Device Parameters` for any custom `DeviceInterfaceGUID`/`DeviceInterfaceGUIDs` created by Zadig.
  - **High-Speed Isochronous Pump**: Queues **4 overlapping 8 ms URBs** (`64` microframes/URB = `32 ms` total flight depth) using `WinUsb_RegisterIsochBuffer`, `WinUsb_WriteIsochPipeAsap`, and `WinUsb_ReadIsochPipeAsap`—permanently resolving the missing `ASAP` flag bug on modern Intel, AMD, ASMedia, and Renesas xHCI (`USBXHCI.SYS`) controllers.
  - **Sample Rate Conversion**: Catmull-Rom 4-point cubic Hermite interpolator between arbitrary host rates (`8–200 kHz`) and hardware `44.1 kHz` (direct pass-through when `hostRate == 44100.0`).
- [`driver_x64/src/afb16.def`](../driver_x64/src/afb16.def): Exports all 28 `__cdecl` functions verbatim.
- Pre-built binaries: `bin/x64/{afb16.dll, afb16_tool.exe}` and `bin/x86/{afb16.dll, afb16_tool.exe}`.

---

## 9. Reconstructed Waldorf AFB16 C/C++ SDK Reference (`sdk/`)

### 9.1 Integration Pattern

Client plug-ins **do not** link statically to an import `.lib` (which would prevent plug-in loading on machines without AFB16 drivers). Instead, compile [`sdk/src/afblib.c`](../sdk/src/afblib.c) directly into the binary and include [`sdk/include/afbsdk.h`](../sdk/include/afbsdk.h):
- First call to `AFBGetInfo()` or `AFBLogIn()` auto-invokes `AFBInit(0)` (`LoadLibraryA("afb16.dll")`).
- If `afb16.dll` is absent, `AFBGetInfo()` returns a safe static fallback (`dllVersion="1.0"`, `driverVersion="not present"`, `firmwareVersion="-"`, `apiRevision=1`, `numFilters=0`) and all other calls safely return `-1` (`AFB_ERR_GENERAL`).
- **Canonical online check** (identical to `rot.dll`, `messing.dll`, `PPG red.dll`): `AFBGetInfo()->numFilters > 0`.

### 9.2 Constants, Handles & Error Codes

- **Hardware Limits**: `AFB_NUM_FILTERS = 16`, `AFB_MAX_CLIENTS = 16`, `AFB_HARDWARE_SAMPLE_RATE = 44100.0`, sample rate `[8000.0 .. 200000.0]`, `AFB_MAX_BLOCK_SIZE = 4096`, `AFB_MAX_EVENTS_PER_BLOCK = 512`.
- **Handle Encoding**:
  - Client handle: `0x0AFB0000 | ((seq & 0xFFF) << 4) | (slot & 0xF)` -> `AFB_CLIENT_SLOT(h) = h & 0x0F`.
  - Filter handle: `0x1AFB0000 | ((seq & 0xFFF) << 4) | (channel & 0xF)` -> `AFB_FILTER_CHANNEL(h) = h & 0x0F`.

| Error Constant | Value | Meaning |
| :--- | :---: | :--- |
| `AFB_OK` | `0` | Success |
| `AFB_ERR_GENERAL` | `-1` | DLL missing, hardware disconnected, or USB stream stopped |
| `AFB_ERR_NO_FREE_FILTER` | `-2` | All 16 hardware filters locked at priority `14` or `15` |
| `AFB_ERR_MAX_CLIENTS` | `-3` | All 16 client login slots occupied |
| `AFB_ERR_INVALID_CLIENT` | `-4` | Invalid or logged-out client handle |
| `AFB_ERR_INVALID_FILTER` | `-5` | Invalid or freed filter handle |
| `AFB_ERR_OUT_OF_RANGE` | `-8` | `sampleRate`, `blockSize`, `mode`, `type`, or `deltaFrames` out of range |
| `AFB_ERR_FILTER_STOLEN` | `-9` | Filter stolen by another `AFBGetFilter()` call (returned once after anti-click fadeout) |

### 9.3 Public SDK Exports (17 Functions — `AFBInit(0)`)

| # | Export | Signature & Behavior |
| :---: | :--- | :--- |
| 1 | `AFBGetInfo` | `AFBInfo *AFBGetInfo(void)` — Returns runtime descriptor (`dllVersion`, `driverVersion`, `firmwareVersion`, `apiRevision`, `numFilters`, `sharedMem`, `dmaBuffer`, `processCount`). Size: `40 B` on x86, `64 B` on x64 (`#pragma pack(push, 4)`). |
| 2 | `AFBLogIn` | `int AFBLogIn(void)` — Allocates client slot (defaults: `44100.0 Hz`, `blockSize = 1024`). |
| 3 | `AFBSetSampleRate` | `int AFBSetSampleRate(int client, double sampleRate)` — Configures host-to-44.1 kHz SRC (`8000..200000 Hz`). Call in VST `setSampleRate()` / `resume()`. |
| 4 | `AFBSetBlockSize` | `int AFBSetBlockSize(int client, int blockSize)` — Sets max block size (`0..4096`). Call in VST `setBlockSize()`. |
| 5 | `AFBGetLatency` | `int AFBGetLatency(int client)` — Exact round-trip PDC latency in host frames (pass to `setInitialDelay()`): $\left\lfloor \frac{2 \cdot \text{blockSize} \cdot r + \lfloor\text{latency}_{\text{cfg}}/2\rfloor \cdot 88.2 + 160}{r} \right\rfloor$ where $r = 44100 / f_s$. |
| 6 | `AFBLogOut` | `int AFBLogOut(int client)` — Releases client slot and auto-frees all owned filters. |
| 7 | `AFBGetFilter` | `int AFBGetFilter(int client)` — Allocates idle filter first (default priority `13`, `AFB_CUTOFF_HZ`, `24 dB/oct`); otherwise steals oldest filter at lowest priority `< 14`. |
| 8 | `AFBFreeFilter` | `int AFBFreeFilter(int filter)` — Immediately returns filter to pool. |
| 9 | `AFBSetFilterCutoffMode` | `int AFBSetFilterCutoffMode(int filter, int mode)` — `AFB_CUTOFF_SEMITONES (0)` (MIDI pitch; used by PPG Red & KUPFER) or `AFB_CUTOFF_HZ (1)` (`12.29..20000 Hz`; used by ROT & Messing). |
| 10 | `AFBSetFilterType` | `int AFBSetFilterType(int filter, int type)` — `AFB_FILTER_24DB (0)` (4-pole) or `AFB_FILTER_12DB (1)` (2-pole). |
| 11 | `AFBSetFilterParameters` | `int AFBSetFilterParameters(int filter, float cutoff, float resonance, float drive, float cutoffGlide, float outputGain, int deltaFrames)` — Queues timestamped CV/gain update. |
| 12 | `AFBSetFilterPriority` | `int AFBSetFilterPriority(int filter, int priority)` — `0` frees filter; `1..13` stealable (`13` default); `14..15` locked/non-stealable. |
| 13 | `AFBProcess` | `int AFBProcess(int filter, const float *in, float *out, int sampleFrames)` — Streams mono 32-bit float audio (in-place safe). |
| 14 | `AFBSetBlocking` | `int AFBSetBlocking(int blocking)` — Set `1` during DAW offline export (`kVstProcessLevelOffline == 4`) to throttle host to 1x real-time USB speed; `0` for real-time ASIO. |
| 15 | `AFBGetBlocking` | `int AFBGetBlocking(void)` — Returns current blocking flag (`0` or `1`). |
| 16 | `afblog` | `void afblog(const char *fmt, ...)` — Diagnostic printf hook (no-op in release). |
| 17 | `afblogflush` | `void afblogflush(void)` — Diagnostic log flush (no-op in release). |

### 9.4 Private / Control Panel Exports (11 Functions — `AFBInit(0x16111964)`)

| # | Export | Signature | Purpose |
| :---: | :--- | :--- | :--- |
| 18 | `AFB_getConst` | `int AFB_getConst(AFBConst *c)` | Reads `1,056`-byte `AFBConst` from registry (`1` = loaded, `2` = factory defaults written). |
| 19 | `AFB_setConst` | `int AFB_setConst(const AFBConst *c)` | Saves `AFBConst` to registry, updates live DAC tables, repacks trimpots. |
| 20 | `AFB_UploadFirmware` | `int AFB_UploadFirmware(const char *filename)` | Sends `.afb` image (`<= 16 KB`) over Isoch OUT Pipe 0. |
| 21 | `AFB_FirmwareVersion` | `const char *AFB_FirmwareVersion(void)` | Returns live firmware string from USB String Descriptor `4`. |
| 22 | `AFB_LedMask` | `int AFB_LedMask(void)` | Returns `0x10000 \| 16-bit active filter mask` when online, `0` when offline. |
| 23 | `AFB_TuneFilters` | `int AFB_TuneFilters(void)` | Launches background 7-point self-oscillation frequency-counter tuning (`27.5 Hz .. 7.04 kHz`). |
| 24 | `AFB_Calibrate` | `int AFB_Calibrate(void)` | Launches background 32-trimpot DAC calibration. |
| 25 | `AFB_StopTuning` | `int AFB_StopTuning(void)` | Aborts active tuning/calibration and restores pre-run `AFBConst` snapshot. |
| 26 | `AFB_TuneState` | `int AFB_TuneState(void)` | `0` idle, `1` calibrating, `2..8` tuning steps `1..7`. |
| 27 | `AFB_TuneMeasuredFrq` | `float AFB_TuneMeasuredFrq(int filterIdx)` | Live measured self-oscillation frequency (Hz) for channel `0..15`. |
| 28 | `AFB_GetTuneAudio` | `int AFB_GetTuneAudio(int16_t *buf, int maxSamples)` | Copies live summed 16-bit PCM tuning monitor waveform for scope/audition. |

---

## 10. Original 2003 Waldorf VST Suite & PPG Red Soundbanks (`plugins_unpacked/`)

Extracted byte-perfectly from Waldorf's MindVision Installer VISE `afb_plugins.exe` (which stored payloads as 16-bit word-swapped raw Deflate streams). All three binaries are 32-bit `x86` VST2 plug-ins compiled `2003-09-13` and run natively on 64-bit Windows 10/11 via REAPER's x86 bridge or jBridge when paired with `C:\Windows\SysWOW64\afb16.dll`.

### 10.1 Waldorf **ROT** (`rot.dll`) — Analog Filter Step Sequencer
- **Signal Path & Modes**: Insert effect (reserves 1 filter mono, 2 filters stereo). Offers 4 filter types:
  - **12/24 dB Lowpass**: Direct external AFB16 analog filter.
  - **12/24 dB Highpass**: Pure host CPU digital filter (reserves zero AFB16 channels).
  - **12/24 dB Bandpass**: Hybrid serial combination of host digital HP + AFB16 analog LP (`Cutoff 2` adjusts bandwidth).
  - **12/24 dB Notch**: Hybrid digital/analog band-stop (`Cutoff 2` adjusts bandwidth).
- **Step Sequencer**: Dual 16-step matrices (**Cutoff** and **Resonance**, bipolar `-64..+64` mod depth), `Length` `1..16`, host-synced `Clock` (`1/64t .. 8 bars`, triplets & dotted), `Swing` (`0..100%`), `Smooth` vs `Env` (`Rise`/`Fall`) step interpolation, 8 instant-recall pattern slots per program, 10 preset shapes (`Ctrl` positive-only, `Ctrl+Shift` negative-only, `Alt` vertical mirror), Grid Mode & Resolution snap, and automatic **Clock Offset** latency compensation for legacy hosts (Cubase VST/SX v1.x, Nuendo v1.x).

#### ROT MIDI Controller Map (Manual p. 61–62)
| CC | Parameter | CC | Parameter | CC | Parameter |
| :---: | :--- | :---: | :--- | :---: | :--- |
| `1` | Pattern | `72` | Type | `87` | Resonance Mod |
| `7` | Volume | `73` | Slope | `88` | Resonance Rise |
| `12` | Bypass | `74` | Cutoff | `89` | Resonance Fall |
| `13` | Clock | `75` | Cutoff Offset | `16..31` | Cutoff Steps `01..16` |
| `14` | Swing | `76` | Cutoff Mod Mode | `48..63` | Resonance Steps `01..16` |
| `15` | Length | `77` | Cutoff Mod | | |
| `70` | Drive | `78` | Cutoff Rise | | |
| `71` | Resonance | `79` | Cutoff Fall | | |
| | | `86` | Resonance Mod Mode | | |

### 10.2 Waldorf **Messing** (`messing.dll`, v1.0) — Analog Overdrive
- **Signal Path**: `Input Gain (-∞..0 dB)` -> **PRE** AFB16 24 dB Analog Lowpass (`12.29..20000 Hz`, Resonance `0..100%`, self-oscillates above `~75–80%`; "Pre Active Off" opens cutoff to max / resonance to min since the hardware filter is physically fixed before the VCA) -> **Drive** AFB16 Analog Overdrive VCA (`0..+54 dB`, up to `50,000%` gain; audible analog noise floor at max drive is normal—use a post gate) -> **POST** 12 dB Digital Guitar-Amp EQ (`Tone` `2..10 kHz`, `Emphasis` `0..100%`) -> `Volume (-∞..0 dB)`.
- **Fictional Pre-Clip VU Meter**: Below `0 dB` shows actual input level; above `0 dB` shows the *fictional* gain before analog clipping (`+12 dB` soft warmth, `+24 dB` recognizable overdrive, `+48 dB+` full saturation meltdown).
- **UI**: Displays parameter values inside the red acrylic stripe on hover/drag; `Bypass` neutralizes parameters (non-true hardware bypass) while retaining `Volume` control.

### 10.3 Waldorf **PPG Red** (`PPG red.dll`, v1.21) — Analog-Filtered PPG Wave VSTi
- PPG Wave 2.V wavetable engine (64-wave wavetables, dual oscillators, 3 envelopes, LFO, arpeggiator, True PPG mode) with each polyphonic voice routed through a dedicated AFB16 analog filter.
- **v1.21 Additions** (from `afb_plugins_chnglog.txt`): Added **AFB Filter Drive** knob and **AFB 12 dB Filter Type** switch directly on the GUI.
- **Latency Tip**: For legacy hosts lacking VSTi PDC, open the **About box** to read exact round-trip latency in ms and apply a negative MIDI track delay.
- **11 Preserved `.fxb` Soundbanks** (`plugins_unpacked/PPG Red Banks/`):
  - *Historic 1984–1985 PPG Wave 2.3 Transcriptions* (expanded 101–128 by Michael Johnson): `Factories 1984.fxb`, `Factory 1984.fxb`, `Andrew Thomas 1985.fxb`, `Volker Barber 1984.fxb`, `Volker Barber 1985.fxb`.
  - *2000 Programmed Banks*: `DKDent.fxb` (Dirk Krause / Armageddon Dildos), `Michael Johnson.fxb`, `Photic.fxb` (Wolfgang Thums), `Till Kopper.fxb`, `Volker Barber 2000.fxb`, `Misc.fxb` (signed `jh` Jörg Hüttner, `S` Stefan Stenzel, `T` Holger "Tsching" Steinbrink, `WMF` Wolfram Franke).

#### PPG Red MIDI Controller Map (Manual p. 63–64)
| CC | Parameter | CC | Parameter | CC | Parameter | CC | Parameter |
| :---: | :--- | :---: | :--- | :---: | :--- | :---: | :--- |
| `1` | Modwheel | `22` | ENV2 Attack | `42` | Arp Range | `63` | Mod > Loudness |
| `7` | Volume | `23` | ENV2 Decay | `43` | Detune | `64` | Sustain Pedal |
| `8` | Basis | `24` | ENV2 Sustain | `44` | Mod > Osc | `70` | Touch > Waves |
| `10` | Panning | `25` | ENV2 Release | `45` | Mod > Sub | `71` | VCF Emphasis |
| `12` | LFO Delay | `26` | Waves-Osc | `46` | ENV3 > Osc | `72` | Touch > Filter |
| `13` | LFO Shape | `27` | Waves-Sub | `47` | ENV3 > Sub | `73` | Touch > Loudness |
| `14` | LFO Rate | `28` | ENV1 > VCF | `48..55` | Semitone `1..8` | `74` | VCF Cutoff |
| `15` | ENV3 Attack | `29` | ENV2 > Loudness | `56` | Key > Waves | `75` | Touch > Mod |
| `16` | ENV3 Decay | `30` | ENV1 > Waves | `57` | Key > Filter | `76` | Bend > Pitch |
| `17` | ENV3 Att | `31` | LFO Sync | `58` | Key > Loudness | `77` | Bend > Filter |
| `18` | ENV1 Attack | `33` | True PPG | `59` | Vel > Filter | `78` | Bend > Waves |
| `19` | ENV1 Decay | `34` | Out 3-4 | `60` | Vel > Loudness | `79` | Bend Interval |
| `20` | ENV1 Sustain | `35` | Wavetable | `61` | Mod > Waves | | |
| `21` | ENV1 Release | `36` | Upper Waves | `62` | Mod > Filter | | |
| | | `37` | Sub-Waves | | | | |
| | | `38` | Keyb Mode | | | | |
| | | `39` | Arp Active | | | | |
| | | `40` | Arp Mode | | | | |
| | | `41` | Arp Rate | | | | |

---

## 11. AFB16 KUPFER — Modern 64-Bit VST3 / VST2 / Standalone Workstation (`plugin_kupfer/`)

Named in Waldorf's 2003 metallurgical/color tradition (**ROT** = Red, **Messing** = Brass, **KUPFER** = Copper), KUPFER is a zero-dependency C++17 native 64-bit workstation exposing **all 16 AFB16 channels simultaneously** plus capabilities Waldorf's 2003 software never implemented.

### 11.1 Build Targets & Binary Identifiers

| Target | Artifact | Technical ABI Details |
| :--- | :--- | :--- |
| **VST 3.7 Single-Component** | `bin/VST3_Bundle/Waldorf_AFB16_Kupfer.vst3` (and flat `bin/Waldorf_AFB16_Kupfer.vst3`) | Clean-room Windows COM-compatible VST3 ABI (`FUnknown`, `IComponent`, `IAudioProcessor`, `IEditController`, `IPlugView`). Class ID: `{AFB16026, 16111964, 57414C44, 4B555046}` (`WALD` `KUPF`). |
| **VST 2.4 (x64)** | `bin/Waldorf_AFB16_Kupfer_VST2_x64.dll` | Clean-room VST2 ABI exporting `VSTPluginMain` & `main`. Unique ID: `'AK16'`. Offline render detection via `audioMasterGetCurrentProcessLevel == 4`. |
| **Standalone Desktop App** | `bin/AFB16_Kupfer_Standalone.exe` | Win32 Direct2D GUI + 48 kHz / 256-frame WinMM `waveOut` (4 buffers) + auto-connected WinMM `midiInOpen` (device 0). |
| **State Serialization** | `KupferStateChunk` | Magic `0x4B555046` (`'KUPF'`), version `1`, `64` normalized float params + `20×18` pin matrix byte array. |

### 11.2 Dual-Mode Engine: Real AFB16 USB Hardware + 2x-Oversampled ZDF Analog Twin

- **Auto Hardware Mode**: Logs into `afb16.dll`, claims all 16 filters in `AFB_CUTOFF_SEMITONES` mode (leveraging each channel's 7-point calibrated DAC curve), switches 24/12 dB slopes per channel, respects `PARAM_LOCK_FILTERS` (Priority `15` vs `13`), paces offline renders via `AFBSetBlocking(1)`, and reports exact multi-stage PDC (`m_hwSinglePassLatency * passDepth`).
- **ZDF Analog Twin (`A/B Compare` / Offline Fallback)**: 16-channel **2x-oversampled Topology-Preserving Transform (TPT) Zero-Delay Feedback** 4-pole ladder (`24 dB/oct`, feedback $k_4 \in [0, 4.82]$ entering sine self-oscillation at `res >= 0.82` seeded by `1e-6` thermal floor) and 2-pole Sallen-Key/SVF (`12 dB/oct` with soft-clipped BP) + quartic `+54 dB` asymmetric VCA saturator (`1 + d^4 * 320`, even+odd `asym` shaper, `fast_tanh`, 10 Hz DC blocker).

### 11.3 The 8 Routing & Synthesis Topologies (`KupferEngineMode`)

| # | Engine Mode | Signal Architecture & Capabilities |
| :-: | :--- | :--- |
| 0 | **Parallel 16 Spectral Bank** | Stereo In + Exciter across all 16 filters in parallel, scale/formant-tuned, stereo pan spread, optional ring/phase FM and neighbor ring feedback. |
| 1 | **Poly-16 MIDI Analog Synth** | 16-voice polyphonic MIDI allocation (oldest-voice stealing). At `Resonance >= 82%`, filters act as 16 envelope-gated pure analog self-oscillating VCOs; below `82%`, voice envelopes gate external input + internal exciter. |
| 2 | **Series Multi-Pole Cascade** | `slopeMode < 0.8`: **4×4 Quad-Series** (`96 dB/oct`, `+216 dB` 4-stage VCA saturation, `4×` PDC). `slopeMode >= 0.8`: **1×16 Full Hyper-Cascade** (`384 dB/oct` analog dispersion line, `16×` PDC). |
| 3 | **16-Ch Granular Filter Cloud** | 4-second rolling stereo capture buffer with `FREEZE`. Spawns `1..80` Hann-windowed grains/sec (`5..450 ms`, `-24..+24 st`, spray, reverse grains at `spray > 0.55`), dispatching each grain to its own dedicated AFB16 hardware filter with scale-quantized locked cutoff. |
| 4 | **Hybrid 8×8 Analog Thru-Zero FM** | Filters `0..7` forced into analog self-oscillation (`res >= 0.93`) at `Carrier × FM_Ratio`; their returned analog waveforms Thru-Zero FM/PM-modulate 8 carriers routed through Filters `8..15`, plus `1 kHz` Cutoff CV FM. |
| 5 | **Diff SVF Morph (LP/BP/HP/Notch)** | Subtracts PDC-aligned dry and neighbor filter taps (`HP = Dry - LP`, `BP = LP(ch) - 0.85 * LP(ch+1)`, `Notch = Dry - 0.75 * BP`) for continuous analog LP -> BP -> HP -> Notch morphing despite LP-only hardware. |
| 6 | **16-Tap Dub Feedback Comb Net** | 16 fractional-delay pitch-tuned comb lines (`period = f_s / (f_ch * 0.25)`) cross-coupled `F1 -> F2 -> ... -> F16 -> F1` through real analog filters and VCAs. |
| 7 | **Free 20×18 Modular Pin Matrix** | Clickable `20 Sources (InL, InR, Exciter, FM, F01..F16) × 18 Destinations (F01..F16, OutL, OutR)` patchbay. Pin states cycle: `Off (0)` -> `Ruby Full (+1.0)` -> `Copper Half (+0.5)` -> `Cyan Invert (-1.0, 180° phase invert)`. Right-click clears pin. |

### 11.4 Scales, Exciters, 64 Parameters & 16 Factory Presets

- **10 Tuning Scales (`KupferScaleMode`)**: `Free Spread`, `12-TET Chromatic`, `Harmonic Series (1f..16f)`, `Odd Harmonics`, `Major 9th Voicing`, `Minor 11th Voicing`, `Fifths & Octaves (3:2 = 7.01955 st)`, `5-Limit Just Intonation`, `Vowel Formants (A/E/I/O/U, 4 bands × 4 detuned voices morphed by SPREAD)`, `Bohlen-Pierce (13-step 3:1 tritave)`.
- **5 Internal Exciters (`KupferExciterType`)**: `External Input Only`, `PPG Wavetable Scan` (64-step phase-quantized & 8-bit DAC tribute), `Analog Saw+Pulse+Sub`, `Pink Dust & Modal Pings` (Paul-Kellet pink + velvet impulses), `6-Osc Shimmer Drone`.
- **64 Automatable Parameters**:
  - `0..7`: `Engine Mode`, `Hardware/Twin Mode`, `Master Cutoff (MIDI 16..124)`, `Spread/Morph (-24..+24 st)`, `Resonance (0..100%)`, `VCA Drive (0..+54 dB)`, `Slope (24 / Alt / 12 dB)`, `CV Glide`
  - `8..11`: `Tuning Scale`, `Root Note (C..B)`, `MIDI Keytrack`, `SVF Morph (LP->BP->HP->Notch)`
  - `12..17`: `Grain Density (1..80/s)`, `Grain Size (5..450 ms)`, `Grain Pitch (-24..+24 st)`, `Buffer Scrub`, `Grain Spray`, `Freeze Cloud`
  - `18..20`: `Hybrid FM Depth`, `FM Ratio (0.25x..8.0x)`, `Matrix Feedback`
  - `21..27`: `Internal Exciter`, `Exciter Level`, `Swirl LFO Rate (0.02..20 Hz)`, `Swirl LFO Depth`, `Env Attack`, `Env Decay`, `Env -> Cutoff`
  - `28..31`: `Stereo Pan Spread`, `Dry/Wet Mix`, `Output Gain (-24..+12 dB)`, `Lock 16 Filters`
  - `32..47`: `Ch 01..16 Cutoff Semitone Trim (-24..+24 st)`
  - `48..63`: `Ch 01..16 Output Level & Phase (-100%..+100%)`
- **16 Showcase Presets**: `01. Harmonic Overtone Cathedral`, `02. Kupfer Granular Filter Nebula`, `03. Stenzel 8x8 Analog Self-Osc FM`, `04. Poly-16 Pure Self-Oscillators`, `05. PPG Wave 2.3 Meets 16x AFB`, `06. 96dB Quad Cascade Messing Melt`, `07. 16-Pole Talking Vowel Choir`, `08. True Differential Analog HP/BP`, `09. 16-Tap Analog Dub Delay Matrix`, `10. Octave+12 Granular Ice Crystals`, `11. Minor 11th Modal Percussion Bank`, `12. Bohlen-Pierce Tritave Cross-FM`, `13. 20x18 Modular Cross-Feedback Web`, `14. Odd-Harmonic Hollow Tube Bank`, `15. Stereo Analog Bus Warmth & Grit`, `16. 16-Filter 384dB Dispersion Line`.
- **Direct2D Hardware UI (`1180×740`, 60 FPS)**: Drag spectrum `X/Y` for Cutoff/Resonance (`Shift+Drag` for Spread/Vowel Morph); knobs support vertical drag, `Shift+Drag` fine trim, mouse wheel, and double-click reset; 16 bottom strips allow per-channel pitch trim drag + right-click cycle (`+100% -> -100% Invert -> Mute`); 24-note bottom ribbon + QWERTY piano (`A W S E D F T G Y H U J K O L P`).

---

## 12. Windows 10/11 Installation, Calibration, DAW Setup & Build Guide

### 12.1 Bind `USB\VID_12E6&PID_0012` to WinUSB

Connect the AFB16 directly to a **USB 2.0 High-Speed** or **USB 3.x motherboard port** (never an unpowered USB 1.1 hub):
- **Option A — Secure Boot ON (Zadig, Recommended)**: Run [Zadig](https://zadig.akeo.ie/) as Administrator -> **Options -> List All Devices** -> select **AFB16 (`12E6:0012`)** -> target **`WinUSB`** -> **Install Driver**.
- **Option B — Direct `.inf` Install** (requires unsigned driver install / Test Signing):
  ```powershell
  pnputil /add-driver "C:\dev\AFB16\driver_x64\AFB16_WinUSB_x64.inf" /install
  ```

### 12.2 Install Dual-Bitness `afb16.dll` Runtimes & Control Panel (Admin PowerShell)

```powershell
# 64-bit runtime (native 64-bit DAWs, KUPFER VST3/VST2/Standalone, x64 CLI)
Copy-Item "C:\dev\AFB16\driver_x64\bin\x64\afb16.dll" "C:\Windows\System32\afb16.dll" -Force

# 32-bit runtime + original 2003 Control Panel (bridged ROT, Messing, PPG Red, afb16.cpl)
Copy-Item "C:\dev\AFB16\driver_x64\bin\x86\afb16.dll" "C:\Windows\SysWOW64\afb16.dll" -Force
Copy-Item "C:\dev\AFB16\waldorf_official\System\System\afb_driver\afb_driver\afb16.cpl" "C:\Windows\SysWOW64\afb16.cpl" -Force
```

### 12.3 Verify, Warm Up, Calibrate & Tune

Warm up the analog filter SIMMs for **10–15 minutes**, then verify and tune:

```powershell
# Diagnostic & stereo test sweep
C:\dev\AFB16\driver_x64\bin\x64\afb16_tool.exe

# CLI calibration & 7-point self-oscillation tuning
C:\dev\AFB16\driver_x64\bin\x64\afb16_tool.exe --calibrate
C:\dev\AFB16\driver_x64\bin\x64\afb16_tool.exe --tune

# Original 2003 Waldorf Control Panel GUI on 64-bit Windows
C:\Windows\SysWOW64\control.exe "C:\Windows\SysWOW64\afb16.cpl"
```

### 12.4 DAW Plug-In Installation
- **KUPFER VST3**: Copy `C:\dev\AFB16\plugin_kupfer\bin\VST3_Bundle\Waldorf_AFB16_Kupfer.vst3` into `C:\Program Files\Common Files\VST3\`.
- **KUPFER VST2**: Copy `C:\dev\AFB16\plugin_kupfer\bin\Waldorf_AFB16_Kupfer_VST2_x64.dll` into your 64-bit VST2 directory.
- **2003 Waldorf VSTs** (`rot.dll`, `messing.dll`, `PPG red.dll` + `PPG Red Banks/`):
  - **REAPER (x64)**: Add `C:\dev\AFB16\plugins_unpacked` directly—REAPER's native x86 bridge works out of the box with PDC enabled.
  - **Cubase / Nuendo / Ableton Live / Bitwig / FL Studio (x64)**: Wrap with **jBridge** (`x86 -> x64`). All bridged 32-bit and native 64-bit instances share the 16 filters seamlessly via `Local\WaldorfAFB16_WinUSB_v2`.

### 12.5 Rebuilding Everything from Source (Visual Studio 2022)

```powershell
# Rebuild x64 + x86 WinUSB afb16.dll & afb16_tool.exe
C:\dev\AFB16\driver_x64\build_all.bat

# Rebuild KUPFER VST3, VST2, and Standalone (.exe)
C:\dev\AFB16\plugin_kupfer\build_plugin.bat
```

CMake alternatives: `cmake -S C:\dev\AFB16\driver_x64 -B build_drv -A x64` and `cmake -S C:\dev\AFB16\plugin_kupfer -B build_kupfer -A x64`.

---

## 13. Engineering Audit: Parity Status, Known Gaps & Tail Risks

High-signal code audit of [`driver_x64/src/afb16_winusb.c`](../driver_x64/src/afb16_winusb.c) and [`plugin_kupfer/src/kupfer_dsp.cpp`](../plugin_kupfer/src/kupfer_dsp.cpp) against the reverse-engineered 2003 runtime reveals several subtle implementation gaps worth tracking before relying on edge-case hardware flows:

| Area | Current Behavior in Modern Codebase | Parity Gap / Tail Risk | Recommended Fix |
| :--- | :--- | :--- | :--- |
| **`AFB_Calibrate()` in `afb16_winusb.c`** (`L1494–1505`) | Sets `AFB_CTRL_TUNE_MODE \| AFB_CTRL_CAL_MODE` and re-latches existing `trimPotA`/`trimPotB` 16 times over ~1.9 s without measuring or updating trimpot bytes. | **Active convergence is stubbed**—it exercises the calibration frame mode and saves existing trimpots, but does not measure ADC DC offset/amplitude to adjust `trimPotA`/`trimPotB`. | Measure returned ADC DC offset and triangle-wave peak-to-peak amplitude during `CAL_MODE` and binary-search `trimPotA`/`trimPotB` per channel. |
| **`AFB_UploadFirmware()` in `afb16_winusb.c`** (`L1383–1434`) | Opens a second handle to the WinUSB device and sends the raw `.afb` buffer over Pipe 0 without pausing the active `afb_winusb_pump_thread`, and omits the `Debug & 4` serial-stamping / `0x1611` checksum logic. | **High tail risk**: Concurrent WinUSB Isoch pipe writes while the pump thread is streaming can fail or corrupt a firmware flash! | Stop/quiesce the Isoch pump across all processes (or require exclusive pump lock), validate `.afb` word count & `0x1611` checksum before flashing, and never flash while streaming audio. |
| **Per-Block `AFBParamEvent` Queue in `afb16_winusb.c`** (`L531–540`, `L1122–1130`) | `AFBSetFilterParameters()` appends events to `f->events[]`, but `afb_pack_out_frame()` reads `f->targetPitch`/`resonance`/`drive` directly and `AFBProcess()` clears `f->eventCount = 0`. | Sample-accurate intra-block `deltaFrames` stepping is collapsed to block-rate (1 ms USB frame rate still applies on hardware). | Drain `f->events[]` against elapsed 44.1 kHz sample count inside `afb_pack_out_frame()` for sub-block automation accuracy. |
| **SRC Filter Kernel in `afb16_winusb.c`** (`L1154–1161`) | Uses 4-point Catmull-Rom cubic Hermite interpolation instead of 2003 `afb16.dll`'s polyphase windowed-sinc kernel. | At `88.2 / 96 / 192 kHz`, cubic interpolation has weaker stopband rejection than polyphase sinc; zero impact at `44.1 kHz` (direct bypass). | Replace with a 16-to-32-tap Kaiser-windowed polyphase sinc resampler if running high-SR sessions heavily. |
| **Hardware Single-Pass vs Multi-Pass Series Feedback in `kupfer_dsp.cpp`** (`L1087–1103`, `L1185–1190`) | Stage 1 reads `m_prevFilterOut[ch]` from the prior block's `m_chOutBuf` rather than running sequential hardware round-trips inside one block. | In `ENGINE_SERIES_CASCADE` with real hardware, each cascaded stage adds `1 block` (plus hardware latency) of inter-stage delay; `m_reportedLatencySamples` multiplies `m_hwSinglePassLatency * passDepth` while dry alignment uses `m_reportedLatencySamples`. | Verify exact stage-to-stage sample alignment against live AFB16 hardware loopback with an impulse test. |
| **Voice-Steal Fadeout on Stolen Filter** (`afb16_winusb.c` `L1183–1190`) | Scales incoming `in[i]` by a linear ramp (`* 0.25f`) when `stolenFlag` is set rather than fading out the shadow filter's actual ADC tail. | Minor timbral jump during voice stealing compared to 2003's shadow `StolenFadeoutFilter[16]` slots. | Snapshot the last `rxRing` tail on steal and ramp it down cleanly. |

---

## 14. Complete Archival & Binary Inventory

### 14.1 Compiled Binaries (PE Metadata & SHA-256 Prefixes)

| File | Size | Arch | PE Timestamp (UTC) | SHA-256 (12) | Role |
| :--- | ---: | :---: | :--- | :---: | :--- |
| `waldorf_official/.../AFB16usb.sys` | `29,056 B` | x86 | `2003-07-18 11:04` | `963f05b07ef0` | Original 32-bit WDM kernel driver (v1.1.1.1) |
| `waldorf_official/.../afb16.dll` | `106,496 B` | x86 | `2003-07-18 11:06` | `e718b767d9f3` | Original 32-bit API runtime (v0.2) |
| `waldorf_official/.../afb16.cpl` | `507,904 B` | x86 | `2003-07-18 11:07` | `6c554cf51ab1` | Original Control Panel applet (works on Win10/11 with x86 WinUSB DLL) |
| `plugins_unpacked/rot.dll` | `2,060,288 B` | x86 | `2003-09-13 01:54` | `ed37c415cb08` | Waldorf ROT Analog Filter Step Sequencer VST2 |
| `plugins_unpacked/PPG red.dll` | `6,008,832 B` | x86 | `2003-09-13 01:56` | `81053c3abbfc` | Waldorf PPG Red v1.21 Wavetable VSTi |
| `plugins_unpacked/messing.dll` | `4,079,616 B` | x86 | `2003-09-13 01:58` | `23c1bc137f06` | Waldorf Messing v1.0 Analog Overdrive VST2 |
| `driver_x64/bin/x64/afb16.dll` | `178,688 B` | x64 | `2026-12-02 20:32` | `e604460ffbce` | Modern 64-bit WinUSB runtime (`System32\afb16.dll`) |
| `driver_x64/bin/x86/afb16.dll` | `143,360 B` | x86 | `2026-12-02 20:32` | `94550f026db9` | Modern 32-bit WinUSB runtime (`SysWOW64\afb16.dll`) |
| `driver_x64/bin/x64/afb16_tool.exe` | `153,600 B` | x64 | `2026-12-02 20:32` | `a271249c8d2c` | 64-bit CLI diagnostic / calibrate / tune tool |
| `driver_x64/bin/x86/afb16_tool.exe` | `142,848 B` | x86 | `2026-12-02 20:32` | `f061e887a923` | 32-bit CLI diagnostic / calibrate / tune tool |
| `plugin_kupfer/bin/Waldorf_AFB16_Kupfer.vst3` | `274,432 B` | x64 | `2026-12-02 21:25` | `7c496a7f3ee4` | KUPFER 64-bit VST 3.7 plug-in (also in `VST3_Bundle/`) |
| `plugin_kupfer/bin/Waldorf_AFB16_Kupfer_VST2_x64.dll` | `267,264 B` | x64 | `2026-12-02 21:25` | `7cbe98d936c8` | KUPFER 64-bit VST 2.4 plug-in |
| `plugin_kupfer/bin/AFB16_Kupfer_Standalone.exe` | `267,776 B` | x64 | `2026-12-02 21:25` | `ed439ee7c7bf` | KUPFER Standalone desktop synth/FX workstation |

### 14.2 Source, Documentation & Media Map

- **Compendium & Technical Docs**: `docs/AFB16_Compendium.md` (this file), `docs/AFB16_Compendium_Wiki.html` (interactive standalone HTML wiki), `docs/build_wiki.py` (wiki generator), `docs/AFB16_Technical_Manual.md`, `driver_x64/README_x64_Driver.md`, `sdk/AFB16_SDK_Reference.md`, `plugin_kupfer/README_Kupfer_Plugin.md`.
- **Reconstructed SDK**: `sdk/include/afbsdk.h`, `sdk/src/afblib.c`, `sdk/examples/afb_vst_example.c`.
- **Modern WinUSB Driver**: `driver_x64/AFB16_WinUSB_x64.inf`, `driver_x64/src/afb16_winusb.c`, `driver_x64/src/afb16.def`, `driver_x64/CMakeLists.txt`, `driver_x64/build_all.bat`.
- **KUPFER Source**: `plugin_kupfer/src/{kupfer_params.h, kupfer_dsp.h, kupfer_dsp.cpp, kupfer_gui.h, kupfer_gui.cpp, kupfer_vst3.cpp, kupfer_vst2.cpp, kupfer_standalone.cpp}`, `CMakeLists.txt`, `build_plugin.bat`.
- **Official Waldorf Archives** (`waldorf_official/`): English & German PDF manuals (`afb_manual_english.pdf`, `afb_manual_deutsch.pdf`, `messing_manual_eng.pdf`), high-res press & `REV 1.4` PCB photos (`afb_board.tif`, `afb_rendering.jpg`, `afb_logo.jpg`), original `afb_driver.zip` (`AFB16usb.sys`, `AFB16usb.inf`, `afb16.dll`, `afb16.cpl`, `readme.txt`) and `afb_plugins.zip` (`afb_plugins.exe`, `messing_premanual.txt`, `afb_plugins_chnglog.txt`, `read_me.txt`, `lies_mich.txt`).
