# PolyMaestro — Lush 8-Voice Polymoog 203a / 280a Emulation for M-VAVE FM-1

**PolyMaestro** is a lush, expressive 8-voice **Polymoog (203a / 280a)** synthesizer firmware for the **M-VAVE FM-1** (JieLi AC791N / WL82), designed to be as warm, orchestral, cinematic, and effortless to play as possible.

Built on [fm1-base](https://github.com/charlesvestal/fm1-base) with zero proprietary JieLi Bluetooth blobs (`ble_stack = "own"`), dual-flash (`0x856014` / `0xB36014`) and newer ST7789V display support, USB Audio, USB-MIDI, TRS MIDI IN, and BLE-MIDI.

## Screenshots

| Home & Live Filter/Resonator | 3-Band Polymoog Resonator | 3-Phase Solina Lush FX | Save User Patch (`U00..U63`) |
| :---: | :---: | :---: | :---: |
| ![Home](docs/img/screen-home.png) | ![Resonator](docs/img/screen-reso.png) | ![Lush FX](docs/img/screen-lush.png) | ![Save](docs/img/screen-save.png) |

## The Lushness Engine (`dsp/pm_dsp.c`)

- **Dual-Rank Oscillators + Sub-Octave + Analog Card Drift**:
  - Per-voice PolyBLEP **Sawtooth Rank** + detuned **Variable-Width Pulse (PWM) Rank** + warm **-1 Octave Sub Rank** across **8 polyphonic voices** (`POLY 8`, `UNI 4`, `MONO` with glide).
  - **Per-Voice Analog Card Drift (`DRIFT`)** emulates the subtle pitch and filter variance across 71 discrete Polymoog voice cards so large chords breathe organically.
- **Per-Voice 24 dB/oct Moog Transistor Ladder VCF + 203a Direct Blend**:
  - Authentic 4-pole saturated Moog Ladder filter with bass-preserving Emphasis (resonance), per-voice filter envelope, keyboard tracking, velocity sensitivity, and polyphonic aftertouch.
  - **Direct/VCF Blend (`VCF/DIR`)** mixes raw vibrant strings/formants with velvety Ladder filter sweep, just like the Polymoog 203a.
- **Iconic Stereo 3-Band Polymoog Resonator Filter Bank**:
  - Three parallel stereo State Variable Filter bands (**LOW**, **MID**, **HIGH**) in `OFF`, `LP 3B`, `BP VOX` (*Vox Humana* vocal formants!), or `HP 3B` mode.
- **Quad-Stage Lushness FX Rack**:
  1. **6-Stage Stereo Analog Phaser** (quadrature L/R sweep with warm feedback — instant *Oxygene* / *Cars* liquid motion).
  2. **Dual-LFO 3-Phase Solina / Polymoog BBD String Ensemble** (`OFF` / `DUO` / `ENSEM` / `SYMPH`) — authentic 0°/120°/240° triple-BBD modulation combining slow sweep + fast vibrato LFOs, plus a 4th deep symphonic halo tap in `SYMPH`.
  3. **Warm Stereo Ping-Pong Tape Echo** (golden 3:4 stereo offset with analog roll-off).
  4. **Velvet Cathedral Modulated Reverb + Angelic Octave Shimmer Halo (`SHIMMER`)** — huge Dattorro stereo cathedral tank with a built-in silky dual-window `+12 st` octave shimmer fed into the diffuser.

## 120 Presets: 16 Original Polymoog + 40 New Varied + 64 User Slots

- **`P00–P15` — 16 Authentic Original Polymoog 203a & 280a Classics** (`ORIG` badge):
  *Vox Humana, Strings 1, Strings 2, Strings 3, Brass, Piano, Honky Tonk, Elec Piano, Clav, Harpsichord, Pipe Organ, Rock Organ, Vibes, Funk, Var Mode, Reed / Flute*
- **`P16–P23` — 8 Lush Cinematic Choirs & Orchestral Strings**:
  *Angel Choir, Mellovox, Symphony, Cello Sect, Viola Mist, Glass Choir, Velvet Sea, Gothic Vox*
- **`P24–P31` — 8 Classic 70s/80s Synth-Pop, Prog & Krautrock**:
  *Oxygene Pad, Berlin Seq, Genesis Pad, Cars Lead, Blade Brass, Solina Silk, Prog Organ, Analog Horn*
- **`P32–P39` — 8 Dreamy Ambient, Cosmic & Cathedral Shimmer Textures**:
  *Nebula Drft, Aurora Bore, Deep Abyss, Stardust, Cloud Nine, Solar Wind, Tape Memory, Cathedral*
- **`P40–P47` — 8 Keys, Plucks, Mallets & World Instruments**:
  *Moog Wurli, Celesta Box, Marimba Wod, Harp Gliss, Lute Pluck, Accordion, Pipe Flute, Glass Bell*
- **`P48–P55` — 8 Fat Moog Basses, Leads, Funk & Init**:
  *Moog Bass, Taurus Pedl, Reso Clav, Phaser Funk, Silk Lead, Brass Stab, Formant Wah, Init Maestr*
- **`U00–U63` — 64 Saveable User Internal Slots** in dual A/B flash banks (`OBJ_USER_A` / `OBJ_USER_B`), keeping all 56 factory ROM presets permanently protected.

## Intuitive Controls

| Control | Function |
| --- | --- |
| **PRESET** encoder | Browse all 120 slots (`P00..P55` Factory + `U00..U63` User) |
| **SEQ** button | Instant Bank Toggle: `PRESET (P00..P55)` ↔ `USER (U00..U63)` |
| **ALGO** encoder | Directly switch **Ensemble Lushness** (`OFF` / `DUO` / `ENSEM` / `SYMPH`) from any screen |
| **HOME** (Amber) | Live 3-Band Resonator + 24 dB Ladder Graph + `K1 Cutoff`, `K2 Resonator`, `K3 Ensemble`, `K4 Reverb` |
| **EDIT** (Orange) | Toggle `OSC 1/2` (Saw, Pulse, Sub, Detune) ↔ `OSC 2/2` (PWM Depth, PWM Rate, Voice, Drift) |
| **SEL** (Gold) | Cycle `VCF 1/3` (Ladder) → `RESO 2/3` (Resonator Mode/Mix/Lo/Mid) → `RESO 3/3` (Hi/Kbd/Vel/Drift) |
| **ENV** (Sky) | Toggle `AMP ENV` (ADSR) ↔ `FLT ENV` (Filter ADS + Glide) |
| **FX** (Emerald) | Toggle `LUSH 1/2` (Ensemble, Phaser, Phs Rate, Reverb) ↔ `LUSH 2/2` (Rev Size, Shimmer, Echo Mix/Time) |
| **LFO** | Vibrato (`Rate`, `Depth`, `Delay`, `Spread`) |
| **GLO** | Global (`MIDI Ch`, `Vel Curve`, `Pitch Bend`, `Aftertouch Dest`) |
| **ARP** | A/B Compare (`ORIG` ↔ `EDIT`) |
| **PLAY** | Built-in lush 1978 Polymoog audition demo |
| **SAVE** | 2-step Write to User Bank (`U00..U63`): turn `PRESET` for slot, `K1` for name, press `SAVE` again |
| **REC** | Short press: All Notes Off; Hold 1s: Toggle Bluetooth MIDI ON/OFF |

## MIDI Implementation

- **Program Change `0–55`**: Load Factory Presets `P00–P55` · **Program Change `56–119`**: Load User Slots `U00–U63`
- **CC 1**: Mod Wheel (Vibrato) · **CC 64**: Sustain Pedal
- **CC 74**: Moog Ladder Cutoff · **CC 71**: Emphasis (Resonance) · **CC 73**: Amp Attack · **CC 72**: Amp Release
- **CC 93**: Ensemble Mode · **CC 94**: 6-Stage Phaser Depth · **CC 91**: Cathedral Reverb Mix · **CC 92**: Octave Shimmer Halo

## Flashing

> **SAFETY**: Always back up your FM-1's original factory flash first with **M-Flasher** before flashing any custom firmware.
> Hold **REC** while powering on to enter USB download/recovery mode, then flash `polymaestro-1.0.0.fwsc` (BLE + USB) or `polymaestro-usb-1.0.0.fwsc` (USB-only).

## License

MPL-2.0
