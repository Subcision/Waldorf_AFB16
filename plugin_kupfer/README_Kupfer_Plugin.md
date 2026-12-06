# Waldorf AFB16 — `KUPFER` (16-Channel Analog Matrix, Tuned Resonator, Granular & FM Plug-In)

Named in Waldorf's 2003 AFB16 plug-in tradition (**ROT** = Red, **Messing** = Brass, **KUPFER** = Copper), **AFB16 KUPFER** is a modern 64-bit hybrid VST3 / VST2 / Standalone workstation designed from the ground up to unlock **every capability** of the 16-channel Waldorf AFB16 analog filter bank—including capabilities Waldorf's 2003 software never exposed.

---

## Pre-Built Binaries (`plugin_kupfer/bin/`)

| Target | Path | Usage |
| :--- | :--- | :--- |
| **VST 3.7 Bundle** | [`bin/VST3_Bundle/Waldorf_AFB16_Kupfer.vst3`](../plugin_kupfer/bin/VST3_Bundle/Waldorf_AFB16_Kupfer.vst3) *(or flat [`bin/Waldorf_AFB16_Kupfer.vst3`](../plugin_kupfer/bin/Waldorf_AFB16_Kupfer.vst3))* | Copy into `C:\Program Files\Common Files\VST3\` for Ableton Live, Cubase, Nuendo, Bitwig, Studio One, REAPER, FL Studio |
| **64-Bit VST 2.4** | [`bin/Waldorf_AFB16_Kupfer_VST2_x64.dll`](../plugin_kupfer/bin/Waldorf_AFB16_Kupfer_VST2_x64.dll) | Copy into any 64-bit VST2 plug-in directory |
| **Standalone App** | [`bin/AFB16_Kupfer_Standalone.exe`](../plugin_kupfer/bin/AFB16_Kupfer_Standalone.exe) | Double-click to run immediately with Windows Audio + USB MIDI input |

---

## Seamless Dual-Mode Engine: Real AFB16 USB Hardware + 2x-Oversampled ZDF Analog Twin

- **Auto Hardware Mode (`AFB16 USB ONLINE`)**: Automatically logs into [`afb16.dll`](../driver_x64/bin/x64/afb16.dll), allocates all **16 physical analog filters** in `AFB_CUTOFF_SEMITONES` mode (using your unit's 7-point self-oscillation DAC calibration table!), dynamically switches each channel between **24 dB/oct** (`AFB_FILTER_24DB`) and **12 dB/oct** (`AFB_FILTER_12DB`), drives the `+54 dB` quartic analog overdrive VCAs, paces DAW offline rendering via `AFBSetBlocking(1)`, and reports exact multi-stage PDC latency (`getLatencySamples()`).
- **Zero-Delay Feedback (ZDF) Analog Twin (`A/B Compare` & Offline Fallback)**: Click the top-right hardware badge anytime—or run without the rack powered on—to engage a **16-channel 2x-oversampled Topology-Preserving Transform (TPT) self-oscillating ladder & 2-pole filter + `+54 dB` asymmetric VCA saturation model** calibrated to the exact AFB16 hardware curves.

---

## 8 Routing & Synthesis Topologies

1. **`1. Parallel 16 Spectral Bank`**: Routes Stereo Input + Internal Exciter across all 16 analog filters in parallel, tuned to harmonic series, chords, microtonal scales, or morphing vocal formants with wide stereo pan spread.
2. **`2. Poly-16 MIDI Analog Synth`**: Full 16-voice polyphonic MIDI tracking! At `Resonance >= 82%`, the 16 physical AFB16 channels become **16 pure analog sine/VCA-saturated oscillators**; below `82%`, each note gates external audio + the built-in **PPG Wavetable / Analog Saw+Sub / Noise** exciter with per-voice envelopes.
3. **`3. Series Multi-Pole Cascade`**: Chains analog filters in series—**4×4 Quad-Series (`96 dB/oct` + `+216 dB` 4-stage VCA saturation)** or **1×16 Full Hyper-Cascade (`384 dB/oct` analog dispersion line!)**—with automatic multi-pass PDC latency reporting.
4. **`4. 16-Ch Granular Filter Cloud`**: Captures a rolling **4-second stereo audio buffer** (with one-click **`GRAIN: FREEZE`**). Spawns `1..80` Hann-windowed grains/sec (`5..450 ms`, `-24..+24 st` pitch shift, spray, reverse grains) and **dispatches each individual grain to its own dedicated hardware AFB16 analog filter (`Ch 1..16`)** with scale-quantized tuned cutoff and resonant ringing!
5. **`5. Hybrid 8x8 Analog Thru-Zero FM`**: Drives **Filters 1–8 into real analog self-oscillation** at `Carrier × FM_Ratio`, then uses their returned drifting, VCA-clipped analog waveforms to **Thru-Zero Phase/Frequency-Modulate** 8 stereo carriers routed through **Filters 9–16**—plus `1 kHz`-rate Cutoff CV FM!
6. **`6. Diff SVF Morph (LP / BP / HP / Notch)`**: Although the physical AFB16 hardware only has lowpass circuits, KUPFER subtracts latency-aligned dry and neighbor filter taps (`HP = Dry - LP`, `BP = LP_a - LP_b`, `Notch = Dry - BP`) to create **true continuous analog LP -> BP -> HP -> Notch state-variable morphing**!
7. **`7. 16-Tap Dub Feedback Comb Net`**: Couples 16 pitch-tuned fractional delay lines into a cross-coupled `F1 -> F2 -> ... -> F16 -> F1` regeneration ring where every echo saturates and darkens through real analog filters and VCAs.
8. **`8. Free 20x18 Modular Pin Matrix`**: Click any pin in the **20 Sources (`In L`, `In R`, `Exciter`, `FM`, `F01..F16`) × 18 Destinations (`F01..F16`, `Out L`, `Out R`)** patchbay:
   - **Ruby Pin**: `+100%` (`0 dB`)
   - **Copper/Amber Pin**: `+50%` (`-6 dB`)
   - **Cyan `—` Pin**: `-100%` (`180°` Phase Invert — patch instant custom differential bandpass/highpass/phaser topologies!)
   - **Right-Click**: Clear pin (`Off`).

---

## 10 Tuned Resonance Scales & Formants
- `Free Spread`, `12-TET Chromatic`, `Harmonic Series (1f..16f)`, `Odd Harmonics (1f, 3f, 5f..)`, `Major 9th Voicing`, `Minor 11th Voicing`, `Fifths & Octaves (3:2)`, `5-Limit Just Intonation`, **`Vowel Formants (A-E-I-O-U)`** (continuous 5-vowel choir morph via `SPREAD`!), and `Bohlen-Pierce (3:1 Tritave)`.

---

## UI Controls & Shortcuts
- **Spectrum Analyzer**: Drag `X/Y` for `Master Cutoff` & `Resonance`; `Shift + Drag` for `Spread / Vowel Morph`.
- **Knobs**: Vertical drag (`Shift + Drag` for fine `0.1` cent/dB precision; `Mouse Wheel` to step; `Double-Click` to reset).
- **16 Bottom Channel Strips (`CH 01 .. CH 16`)**: Drag center fader for `-24..+24 st` per-channel pitch trim (`Double-Click` to zero); `Right-Click` strip to cycle `+100%` -> `-100% (180° Invert)` -> `Mute`.
- **On-Screen Ribbon / Computer Keyboard**: Click/glide across the 24-note bottom ribbon or press `A W S E D F T G Y H U J K O L P` to play polyphonic notes.
