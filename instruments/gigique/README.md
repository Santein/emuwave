# LA DISCO GIGIQUE

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=gigique)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-gigique/releases/latest)**

https://github.com/user-attachments/assets/94e5b7d2-d77c-41d7-bfaf-485da490a70f

An Italodisco machine for the FM-1 (an fm1-dock module), made for [Emuwave](https://github.com/Santein/emuwave).
Everything a 1983 Italo record needs from one keyboard, after the gear of the time (a Juno-style poly, sequenced
bass, LinnDrum and Simmons drums, the syndrum), not any one record.

- **The synth**: six voices (saw, square, PWM, a detuned SUPER saw, a square an octave below), or one with glide
  (GLIDE above 0), through a resonant low-pass. ALGORITHM (MPK knob 7) turns CUTOFF on any page
- **The AUTO BASS**: a sequenced bass line under the lowest key you hold: OCTAVE, GALLOP, ROLL (sixteenths), OFFBEAT
  (Hi-NRG), WALK, SEQUENZA. SELECT (MPK knob 5) picks the line
- **The arpeggio** (ARP cycles it): UP, DOWN, OCTAVE, STAB (chord stabs)
- **The drums**: PLAY starts them: DISCO, ITALO, HI-NRG, SIMMONS (the electronic toms) and LENTO, with a gated snare
  and a clap. SCL fires the syndrum laser. REC is HOLD (latch the chord)
- **Effects**: a Juno-style stereo chorus, a ping-pong echo in dotted eighths, vibrato
- **The screen**: at power-on a seventies disco logo (a mirror ball drops on its string, LA DISCO slides in in chrome,
  GIGIQUE's bubble letters fall onto a rainbow, a dance floor lights up, the marquee bulbs chase; any key skips it).
  Then a stage: the mirror ball turning over its rays, the voices as rainbow bars, the steps as a floor. Everything
  is drawn in code

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | OSC | WAVE | DETUNE | OCTAVE | GLIDE (0 = poly) |
| GLO | FILTER | CUTOFF | RESO | ENV | DECAY |
| ENV | AMP | ATTACK | DECAY | SUSTAIN | RELEASE |
| LFO | AUTO BASS | BASS (0 = off) | LINE | TONE | SNAP |
| FX | FX | CHORUS | ECHO | FEEDBACK | VIBRATO |
| SEQ | BEAT | ARP | TEMPO | DRUMS | KIT |

Thirteen sounds on PRESETS: GIGI DISCO, HI-NRG, SEQUENZA, SPACE LEAD, STRINGS 83, BRASS STAB, LASER ARP, GALOPPO,
CRISTALLO, NOTTE ROSA, LEAD 1984, AMORE MIO, CAPTAIN; then USER 1-4 (SAVE stores the sound there; edits are kept by
themselves).
MIDI: CC 1 vibrato, CC 74 cutoff, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound; MIDI clock and start/stop run
the drums.

On the chip it takes 40% of the 240 MHz at worst (eight-note chords with the beat running, on all thirteen sounds),
measured in fm1-emu's realistic mode (`FM1_STRICT=1`).

## Install it on an FM-1

LA DISCO GIGIQUE is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `gigique.dock` from [the latest release](https://github.com/Santein/fm1-gigique/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `gigique.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy gigique.dock`.
3. Hold HOME on the FM-1 and pick LA DISCO GIGIQUE.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=gigique) (Chrome or Edge, nothing to install): pick LA DISCO GIGIQUE and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> gigique.dock
```

This repository is also `instruments/gigique/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh gigique` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
