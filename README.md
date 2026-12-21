# Waldorf AFB16 — Complete Preservation Archive, C/C++ SDK & 64-Bit WinUSB Driver

Complete archival recovery, binary reverse-engineering documentation, reconstructed C/C++ SDK, and pre-built **64-bit (`x64`) + 32-bit (`x86`) Windows 10/11 WinUSB driver & runtime** for the **Waldorf AFB16 (Analog Filter Bank 16)** (2003).

---

## Directory Map

### 0. [`plugin_kupfer/`](plugin_kupfer) — NEW: `AFB16 KUPFER` 64-Bit VST3, VST2 & Standalone Workstation
Modern 16-channel hybrid analog/digital plug-in showcasing all capabilities of the AFB16 (`1180x740` 60 FPS Direct2D hardware UI, 8 routing architectures, 10 tuned resonance scales/vowel formants, 16-channel per-grain analog filter cloud, 8×8 analog self-oscillator Thru-Zero FM, differential LP/BP/HP/Notch morphing, and clickable `20×18` pin matrix):
- [`bin/VST3_Bundle/Waldorf_AFB16_Kupfer.vst3`](plugin_kupfer/bin/VST3_Bundle/Waldorf_AFB16_Kupfer.vst3) & [`bin/Waldorf_AFB16_Kupfer.vst3`](plugin_kupfer/bin/Waldorf_AFB16_Kupfer.vst3) — Native 64-bit VST 3.7 plug-in.
- [`bin/Waldorf_AFB16_Kupfer_VST2_x64.dll`](plugin_kupfer/bin/Waldorf_AFB16_Kupfer_VST2_x64.dll) — Native 64-bit VST 2.4 plug-in.
- [`bin/AFB16_Kupfer_Standalone.exe`](plugin_kupfer/bin/AFB16_Kupfer_Standalone.exe) — Standalone desktop synth/FX app with live Windows Audio & USB MIDI input.
- [`README_Kupfer_Plugin.md`](plugin_kupfer/README_Kupfer_Plugin.md) — Complete user & routing guide.

---

### 1. [`driver_x64/`](driver_x64) — Modern Windows 10/11 x64 & x86 Driver + Pre-Built Runtimes
Eliminates the 2003 `AFB16usb.sys` kernel driver's two fatal limitations—its 32-bit WDM kernel pointer mapping and its missing `USBD_START_ISO_TRANSFER_ASAP` (`0x00000004`) flag that restricted the AFB16 to NEC `uPD720100` PCMCIA/PCI USB 2.0 cards on Windows XP:
- [`AFB16_WinUSB_x64.inf`](driver_x64/AFB16_WinUSB_x64.inf) — Binds `USB\VID_12E6&PID_0012` to Microsoft's inbox WHQL-signed `winusb.sys` High-Speed Isochronous driver (`{8C060166-C600-455E-AA05-6F6019BB58DA}`). Also auto-detects one-click **Zadig** WinUSB installs with Secure Boot enabled.
- [`bin/x64/afb16.dll`](driver_x64/bin/x64/afb16.dll) & [`bin/x64/afb16_tool.exe`](driver_x64/bin/x64/afb16_tool.exe) — Pre-compiled **64-bit** runtime (`C:\Windows\System32\afb16.dll`) and CLI diagnostic/calibration/tuning utility for native 64-bit DAWs and VST3 plug-ins.
- [`bin/x86/afb16.dll`](driver_x64/bin/x86/afb16.dll) & [`bin/x86/afb16_tool.exe`](driver_x64/bin/x86/afb16_tool.exe) — Pre-compiled **32-bit** drop-in replacement (`C:\Windows\SysWOW64\afb16.dll`) enabling the original 2003 32-bit Waldorf VSTs (`rot.dll`, `messing.dll`, `PPG red.dll`) and `afb16.cpl` Control Panel to run natively on 64-bit Windows 10/11 and share filters simultaneously with 64-bit hosts!
- [`src/afb16_winusb.c`](driver_x64/src/afb16_winusb.c), [`src/afb16.def`](driver_x64/src/afb16.def), [`CMakeLists.txt`](driver_x64/CMakeLists.txt), [`build_all.bat`](driver_x64/build_all.bat) — Complete C11 source and build scripts.
- [`README_x64_Driver.md`](driver_x64/README_x64_Driver.md) — Step-by-step Windows 10/11 setup, calibration, and DAW bridging instructions.

---

### 2. [`sdk/`](sdk) — Reconstructed Waldorf AFB16 C/C++ SDK
Historically never posted online (distributed only via private email to `afbsdk@waldorf-music.de` prior to Waldorf-Music AG's February 4, 2004 insolvency); 100% reconstructed from `afb16.dll`, `afb16.cpl`, and the static `afblib.obj` linked into Waldorf's VSTs:
- [`include/afbsdk.h`](sdk/include/afbsdk.h) — Complete C/C++ header (`x86` & `x64`) defining all 17 public functions, `AFBInit`, `AFB_INTERNAL_MAGIC` (`0x16111964`), all 11 Control Panel calibration/tuning/firmware functions, `AFBInfo`, `AFBFilterAdjust`, and `AFBConst`.
- [`src/afblib.c`](sdk/src/afblib.c) — Portable C reconstruction of Waldorf's lazy-loading `afblib.c` dispatch wrapper.
- [`examples/afb_vst_example.c`](sdk/examples/afb_vst_example.c) — Stereo analog filter processor & hardware calibration/tuning CLI tool.
- [`AFB16_SDK_Reference.md`](sdk/AFB16_SDK_Reference.md) — Complete API programmer's reference.

---

### 3. [`docs/`](docs) — Master Compendium Wiki, Hardware & USB Wire Protocol Manual
- [**`AFB16_Compendium_Wiki.html`**](docs/AFB16_Compendium_Wiki.html) — Standalone, zero-dependency interactive HTML Wiki compiled from `AFB16_Compendium.md` (sidebar TOC, instant full-text search, dark/light toggle, interactive 1 ms USB Isochronous byte-map inspector, and live 16-bit CV DAC / `AFBGetLatency()` PDC calculator). Rebuild via `python docs/build_wiki.py`.
- [**`AFB16_Compendium.md`**](docs/AFB16_Compendium.md) — Single-file canonical Markdown compendium consolidating all project intelligence: history & team credits, REV 1.4 PCB & electrical specs, NEC/PCMCIA `ASAP` bug forensics, USB wire protocol & 44.1 kHz PLL, calibration/trimpot math, `.afb` firmware & `0x16111964` easter eggs, 2003 vs. WinUSB v2 memory maps, all 28 SDK/CPL exports, ROT/Messing/PPG Red specs & full MIDI CC maps, KUPFER DSP/64-param/16-preset reference, parity/tail-risk audit, and full binary inventory.
- [`AFB16_Technical_Manual.md`](docs/AFB16_Technical_Manual.md) — Original focused hardware, WDM IOCTL & wire protocol manual.

---

### 4. [`plugins_unpacked/`](plugins_unpacked) — Unpacked 2003 Waldorf AFB16 VST Suite & PPG Red Soundbanks
Extracted byte-perfectly from the MindVision Installer VISE `afb_plugins.exe` archive (16-bit word-swapped raw Deflate streams):
- [`rot.dll`](plugins_unpacked/rot.dll) — Waldorf **ROT** Analog Filter VST (`2003-09-13`)
- [`messing.dll`](plugins_unpacked/messing.dll) — Waldorf **Messing** Pre-Filter + `+54 dB` Analog Overdrive VST (`2003-09-13`)
- [`PPG red.dll`](plugins_unpacked/PPG%20red.dll) — Waldorf **PPG Red v1.21** Analog-Filtered PPG Wave VSTi (`2003-09-13`)
- [`readme.txt`](plugins_unpacked/readme.txt) — Bilingual installer notes & `afbsdk@waldorf-music.de` notice
- [`PPG Red Banks/`](plugins_unpacked/PPG%20Red%20Banks) — All 11 classic PPG `.fxb` preset banks (`Factory 1984.fxb`, `Volker Barber 1984/1985/2000.fxb`, `Till Kopper.fxb`, `Andrew Thomas 1985.fxb`, `Michael Johnson.fxb`, `DKDent.fxb`, `Photic.fxb`, `Factories 1984.fxb`, `Misc.fxb`) + [`Soundbanks.txt`](plugins_unpacked/PPG%20Red%20Banks/Soundbanks.txt).

---

### 5. [`waldorf_official/`](waldorf_official) — Original Surviving Waldorf Archives & Manuals
- [`afb_manual_english.pdf`](waldorf_official/Documentation_EN/Documentation%20EN/afb_manual_english.pdf) & [`afb_manual_deutsch.pdf`](waldorf_official/Documentation_DE/Documentation%20DE/afb_manual_deutsch.pdf) — Official AFB16 Owner's Manuals
- [`messing_manual_eng.pdf`](waldorf_official/Documentation_EN/Documentation%20EN/messing_manual_eng.pdf) — Official Waldorf Messing Analog Overdrive Manual
- [`afb_board.tif`](waldorf_official/Photos/Photos/afb_board.tif), [`afb_rendering.jpg`](waldorf_official/Photos/Photos/afb_rendering.jpg), [`afb_logo.jpg`](waldorf_official/Photos/Photos/afb_logo.jpg) — High-resolution internal `REV 1.4` PCB photograph & press imagery
- [`System/System/afb_driver/afb_driver/`](waldorf_official/System/System/afb_driver/afb_driver) — Original 32-bit WDM driver (`AFB16usb.sys` v1.1.1.1, `AFB16usb.inf`, `afb16.dll`, `afb16.cpl`)
- [`System/System/afb_plugins/afb_plugins/`](waldorf_official/System/System/afb_plugins/afb_plugins) — Original `afb_plugins.exe` installer & release notes
