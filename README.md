<h1 align="center">EMUWAVE</h1>

<p align="center"><b>The M-VAVE FM-1 on your computer: 37 synths running on the real firmware, played from an Akai MPK Mini.</b></p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--3.0--only-blue" alt="Licence: GPL-3.0-only"></a>
  <img src="https://img.shields.io/badge/runs%20in-Chrome%20%C2%B7%20Edge-4c8bf5" alt="Runs in Chrome and Edge">
  <img src="https://img.shields.io/badge/native-macOS%20(Apple%20silicon)-black" alt="Native macOS app">
  <img src="https://img.shields.io/badge/MIDI-Web%20MIDI%20%C2%B7%20CoreMIDI-orange" alt="Web MIDI and CoreMIDI">
</p>

<p align="center">
  <a href="https://santein.github.io/emuwave/"><b>▶ Play it in your browser</b></a> (Chrome or Edge, nothing to install)
  ·
  <a href="https://github.com/Santein/emuwave/releases/latest"><b>⬇ Download for Mac</b></a> (Apple silicon)
</p>

<p align="center">
  <img src="docs/media/hero.png" alt="Emuwave playing FM-106, a Juno-106 for the FM-1: the panel, the MPK Mini mapping and the sound library">
</p>

Emuwave turns your computer into an FM-1 sound station. It doesn't imitate the sounds: it boots the **real
firmware** on an emulated FM-1 chip ([fm1-emu](https://github.com/joakimeriksson/fm1-emu)), so every synth sounds,
looks and behaves exactly as it does on the device. Pick a synth from the library, press **POWER** and play it from
your MPK Mini, your computer keyboard or the panel itself.

No FM-1? Hear what the community has built for it. Have one? Try a synth before you flash it, or keep playing when
the FM-1 is in the bag.

## Highlights

- **37 instruments, one click each**: M-VAVE's stock FM synth, every synth in the [fm1-dock](https://github.com/joakimeriksson/fm1-dock) catalog and ROBOTIQUE, Emuwave's own.
- **The real thing**: the original firmware on an emulated FM-1, down to the screen, the keys and the eight effects.
- **Made for the Akai MPK Mini**: knobs, pads, keys, joystick and sustain mapped out of the box, with MIDI learn for everything.
- **Two ways to run it**: in Chrome or Edge (nothing to install), or as a native Mac app at the FM-1's own 240 MHz.
- **Your sounds stay**: whatever a synth SAVEs is kept, per synth, between sessions.

## The library

<table>
  <tr>
    <td align="center"><img src="app/shots/screen_fm106.png" width="120"><br><b>FM-106</b><br><sub>PatttF</sub></td>
    <td align="center"><img src="app/shots/screen_prophet.png" width="120"><br><b>PROPHET</b><br><sub>Kerem Kilic</sub></td>
    <td align="center"><img src="app/shots/screen_fm1sid.png" width="120"><br><b>FM-1 SID</b><br><sub>Joakim Eriksson</sub></td>
    <td align="center"><img src="app/shots/screen_monk.png" width="120"><br><b>MONK-1</b><br><sub>Charles Vestal</sub></td>
    <td align="center"><img src="app/shots/screen_gator.png" width="120"><br><b>GATOR</b><br><sub>npi3pak</sub></td>
    <td align="center"><img src="app/shots/screen_vector37.png" width="120"><br><b>VECTOR37</b><br><sub>genkigenki</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="app/shots/screen_cs1.png" width="120"><br><b>CS-1</b><br><sub>twochannels</sub></td>
    <td align="center"><img src="app/shots/screen_klingklang.png" width="120"><br><b>KLINGKLANG</b><br><sub>Joakim Eriksson</sub></td>
    <td align="center"><img src="app/shots/screen_atek303.png" width="120"><br><b>ATEK303</b><br><sub>Animatek</sub></td>
    <td align="center"><img src="app/shots/screen_b3.png" width="120"><br><b>B3 ORGAN</b><br><sub>R-Jeb</sub></td>
    <td align="center"><img src="app/shots/screen_niagara.png" width="120"><br><b>Niagara Drift</b><br><sub>Evan Yerburgh</sub></td>
    <td align="center"><img src="app/shots/screen_flat20.png" width="120"><br><b>FLAT-20</b><br><sub>thenewwazoo</sub></td>
  </tr>
</table>

| Kind | Instruments |
| --- | --- |
| **Stock** | FM-1 Stock V15, M-VAVE's DX7-style FM synth, as the FM-1 ships (it listens on MIDI channel 2; Emuwave moves your keys there) |
| **Analog** | ROBOTIQUE, CS-1, Scintilla, OberVave, FM-106 (Juno-106), PROPHET, FMINI-1, ATEK303, BASSLINE, FLAT-20, JT-80X0, ARP 2600, EMINENT, MINIPOPS, ENSEMBLE, ORRERY, S1Vave, VARIA, KLINGKLANG, MINIMOOG, VOCODER |
| **Digital** | FM-1 SID, GATOR, FM6, ARTIHIVE, VECTOR37 (with its wavetable pack), ESQ-1 |
| **Keys** | TOKYO TWILIGHT, FiMba-1, B3 ORGAN, KEYS |
| **Ambient** | AMB-1, FoMni, MONK-1, DUB-1, Niagara Drift |
| **Utility** | SINE |

Each synth boots **fm1-dock 1.1.2** with that synth and **all eight effects** already installed in flash, exactly as
installing them from the fm1-dock page would leave a real FM-1. On the device: **hold HOME** for the synth picker;
**OPTIONS → EFFECT** picks CHORUS, FLANGER, DELAY, TRIO, PHASER, TREMOLO, DRIVE or CRUSH; the EQ and other options
are there too.

## Quick start

**Right now, nothing to install**: open **[santein.github.io/emuwave](https://santein.github.io/emuwave/)** in Chrome
or Edge, press **POWER** and play (plug in your MPK Mini first, or use the computer keyboard).
On a Mac you can also [download the app](https://github.com/Santein/emuwave/releases/latest).

**In the browser, from your own copy** (macOS, Windows or Linux):

1. Plug in the MPK Mini (optional: the computer keyboard plays too).
2. On a Mac, double-click **`run.command`** (if macOS blocks it the first time: right-click → Open). Anywhere else:
   ```bash
   cd app && python3 -m http.server 8765
   ```
   and open http://localhost:8765 in **Chrome or Edge**. Safari has no Web MIDI, so the MPK won't
   work there.
3. Press **POWER**. When the browser asks for MIDI access, allow it.

**As a Mac app**: [download Emuwave for Mac](https://github.com/Santein/emuwave/releases/latest), unzip it, drag it to Applications and right-click → Open the first time (see [the Mac app](#the-mac-app)).

**Computer keyboard**: A W S E D F T G Y H U J K O L P play notes, Z / X change octave, Space is PLAY, 1–0 are FX …
SEQ, and the arrow keys and , . turn the encoders.

## The MPK Mini

Mapped for the MPK mini's factory program (keys on channel 1, pads on channel 10, knobs CC 70–77), as fm1-emu's
own MPK mini 3 profile does:

| MPK | FM-1 |
| --- | --- |
| Knobs 1–4 | KNOB1–KNOB4 |
| Knob 5 / 6 / 7 | SELECT / PRESETS / ALGORITHM |
| Knob 8 | MASTER volume |
| Pads bank A, top row | FX · ENV · LFO · GLO |
| Pads bank A, bottom row | PLAY · REC · SEQ · ARP |
| Pads bank B, top row | SCL · EDIT · SAVE · HOME |
| Pads bank B, bottom row | OCT− · OCT+ · keys mode · panic |
| Keys, joystick, sustain | the FM-1's MIDI IN (each synth's own MIDI handling) |

- **MIDI learn**: click a knob or pad in the MPK panel, then move or hit the control on your MPK. **Right-click** one to
  choose what it does (any FM-1 button or encoder, MASTER, keys mode, panic, previous / next synth).
- **KEYS TO**: *MIDI IN* sends the keys to the synth's MIDI input (velocity and all). *FM-1 keys* presses the FM-1's
  own 27 keys instead. Use it for a synth that ignores MIDI notes.
- **KNOBS**: the MPK's knobs are absolute by default, so they stop at each end of their travel. For endless turning,
  set knobs 1–7 to *Relative* in Akai's MPK editor and pick the matching relative mode here.

Any other MIDI controller works too: pick it under **INPUT** and map it with MIDI learn.

Anything a synth **SAVEs** (presets, settings) is kept in the browser, separately for each synth. **RESET SAVES**
erases it.

## If the sound breaks up

Lower **CLOCK** (the real chip runs at 240 MHz; 200 is the default). The **LOAD** meter shows how much of the audio
thread the emulator takes. Keep the Emuwave tab in front: browsers slow down background tabs. Or use the Mac app,
which runs at 240 MHz with room to spare.

## The Mac app

<a href="https://github.com/Santein/emuwave/releases/latest"><b>⬇ Download Emuwave for Mac</b></a> (Apple silicon, macOS 14 or later)

Emuwave as a real Mac app: the same emulator compiled to native Apple silicon code, running at the FM-1's own
240 MHz with room to spare. There's no browser and no server, it finds the MPK Mini by itself, and it keeps playing
in the background.

1. Download `Emuwave-macOS-AppleSilicon.zip` from the [latest release](https://github.com/Santein/emuwave/releases/latest) and unzip it.
2. Drag **Emuwave.app** to Applications.
3. The first time, **right-click it → Open**, then **Open** again (the app isn't signed with an Apple Developer ID,
   so macOS blocks a plain double-click once). If macOS still refuses, click **Open Anyway** in
   **System Settings → Privacy & Security**.

- **CLOCK**: 240 MHz (the real chip) by default. **LATENCY**: Low (≈12 ms), Normal (≈23 ms) or Safe (≈46 ms).
- Same library, same MPK mapping and MIDI learn (right-click a knob or pad to choose its target), same keyboard keys.
  **⌘[ / ⌘]** step through the instruments, **⌘.** is all notes off, **⌘R** reboots.
- Saves live in `~/Library/Application Support/Emuwave/saves/`, one file per instrument.

## How it works

```
 MPK Mini / keyboard ──► Web MIDI or CoreMIDI ──► the FM-1's MIDI IN, keys and encoders
                                                        │
   app/firmware/*.fwsc  (the firmware package) ─────────┤
   app/carts/<synth>.flash (its flash, synth installed) ┤
                                                        ▼
                         fm1-emu: the FM-1's chip, emulated (WebAssembly, or native with a JIT)
                                                        │
                         screen ──► the panel           └──► audio ──► your speakers
```

`app/` is everything the browser version runs: plain HTML, CSS and JavaScript, the emulator as WebAssembly in
`app/engine/`, and an AudioWorklet that runs it on the audio thread. Nothing is sent anywhere; it all runs on your
computer.

## Getting the sources

fm1-dock and fm1-emu are git submodules in `vendor/`, pinned to the commits Emuwave was built from:

```bash
git clone --recursive https://github.com/Santein/emuwave.git
# or, in a clone made without --recursive:
git submodule update --init --recursive
```

You only need them to rebuild the carts or the native app; `app/` runs as it is.

## Rebuilding the library

To rebuild the synth images from a newer fm1-dock catalog:

```bash
git -C vendor/fm1-dock pull && python3 tools/build_carts.py
```

`tools/build_carts.py` uses fm1-dock's own deploy layout (`tools/tryit.py`). The emulator in `app/engine/` was built
from fm1-emu (`vendor/fm1-emu`, `web/build.sh`). ROBOTIQUE's source is in `instruments/robotique/`.

## Building the Mac app

Only needed to change the app: everyone else can [download it](#the-mac-app). You need the sources of the emulator
(see [Getting the sources](#getting-the-sources)), Xcode and Rust (`rustup`). Open `native/Emuwave.xcodeproj` and
press **Run** (⌘R); the first build compiles the Rust core (`native/core`) as a pre-build step. Or from a terminal:

```bash
cd native && xcodebuild -project Emuwave.xcodeproj -scheme Emuwave -configuration Release -derivedDataPath build build
```

and the app is `native/build/Build/Products/Release/Emuwave.app`.

- The project is generated from `native/project.yml` with XcodeGen (`cd native && xcodegen generate`). The app
  carries `app/library.json`, `app/carts`, `app/firmware` and `app/shots` as resources, so rebuild the library
  first (`tools/build_carts.py`) and the app picks it up on its next build. Its icon is `native/Emuwave/Assets.xcassets`.
- `native/core` is the Rust side: the FM-1 machine on its own thread a little ahead of the audio device, the panel
  drawing, and a C API (`native/core/include/emuwave_core.h`). `cargo run --release --example smoke -- ../../app
  firmware/fm1-dock-1.1.2.fwsc carts/cs1.flash` boots a synth without the app and reports its sound and load.

## Contributing

Issues and pull requests are welcome: bugs, mappings for other MIDI controllers, new panels, a Windows or Linux native
build. To get **a new synth** into Emuwave, write it for the FM-1 and submit it to
[fm1-dock's catalog](https://github.com/joakimeriksson/fm1-dock): Emuwave picks up the catalog on its next rebuild.

## Credits and licences

Emuwave is free software: **GPL-3.0-only** ([LICENSE](LICENSE)). It stands on the work of the FM-1 community; what it
bundles keeps its own licence, and [NOTICE.md](NOTICE.md) lists each part, its licence and where its source is.

- **Emulator**: [fm1-emu](https://github.com/joakimeriksson/fm1-emu) v0.6.0 by Joakim Eriksson, MIT.
- **Firmware and synths**: [fm1-dock](https://github.com/joakimeriksson/fm1-dock) 1.1.2, GPL-3.0-only, and its
  modules by twochannels, zvenson, PatttF, Charles Vestal, Adam Sowers, npi3pak, sbegueria, Kerem Kilic (Melodee),
  R-Jeb, Evan Yerburgh, KHAV, Ruppert, Animatek, Mighty-stack444, Brandon Matthews, bk40-home, M. Geisler
  (genkigenki), Andrew GG, bonszaimusic and Joakim Eriksson. fm1-dock's [LICENSING.md](https://github.com/joakimeriksson/fm1-dock/blob/main/LICENSING.md)
  credits everyone in detail.
- **FM-1 stock firmware V15**: M-VAVE, Apache-2.0 (the recovery image in
  [m-vave/fm1_open](https://github.com/m-vave/fm1_open); its terms in `app/firmware/THIRD_PARTY-M-VAVE.md`).
- **Font**: Archivo (SIL OFL).

Emuwave isn't affiliated with, made or endorsed by M-VAVE or Akai. "M-VAVE" and "FM-1" are M-VAVE's names, "MPK
Mini" is Akai Professional's.

## Emuwave's own instruments

`instruments/` holds synths made for Emuwave as fm1-dock modules: the first is **ROBOTIQUE**, a French-touch robot
synth (see `instruments/robotique/README.md`). **EFFIN GUITARS** is an electric guitar: six plucked strings, real
pickups, a pedalboard, an amp and a cab, with ALGORITHM as the bend (see `instruments/effin/README.md`). **TOKYO TWILIGHT** is Japanese City Pop: a DX-style FM electric piano, one-key ninth and
thirteenth chords, a slapping FM auto bass and LinnDrum-style grooves (see `instruments/citypop/README.md`). `tools/build_instrument.sh NAME` compiles one (it needs JieLi's
toolchain, `vendor/fm1-dock/tools/get_toolchain.sh`, and Docker on a Mac); `tools/build_carts.py` puts every
instrument with an `instrument.json` at the top of the library.
