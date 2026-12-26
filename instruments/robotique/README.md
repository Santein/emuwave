# ROBOTIQUE

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=robotique)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-robotique/releases/latest)**

https://github.com/user-attachments/assets/8dc57d0a-0d4c-4f73-8970-0778bf39bb46

A French-touch robot synth for the FM-1 (an fm1-dock module), made for Emuwave. Inspired by late-90s Paris filter
house and its robots: the gear those records were made on (a Juno-106, a TB-303, 909 drums, phasers, a cheap
compressor pumping on the kick, talk boxes and vocoders), not any one record.

- **The synth**: six voices (saw, square, PWM, a detuned SUPER saw, a sub), or one with glide (GLIDE above 0)
- **One big filter** over all of it: the filter-house sweep. ALGORITHM (MPK knob 7) turns it on any page
- **The talk box**: three formant filters sweeping U O A E I. SELECT (MPK knob 5) or the mod wheel opens the mouth;
  MOVE makes it talk on each note (ENV), wobble (LFO) or chatter on the steps (STEP)
- **Effects**: drive, a slow phaser, a Juno-style chorus, and PUMP, the side-chain duck on every beat
- **The arpeggio** (ARP button cycles it): UP, OCTAVE (disco octave bass), SEQ (a 16th-note line), STAB (chord stabs)
- **The beat**: PLAY starts a 909-style kick, hats and clap that drive the pump. REC is HOLD (latch the chord)
- **The screen**: a helmet whose LED visor talks (the mouth follows the vowel), shows the voices as bars or scrolls
  the sound's name; a disco floor lights up with the steps. Gold and chrome helmets take turns

**The opening** (about 4.5 s, each time ROBOTIQUE starts; any key, button or knob skips it): a red line wakes up
where the visor will be, the gold helmet comes down with light rays turning behind it while a chord rises out of a
closed filter, the robot says its name (the mouth shapes RO-BO-TI-QUE as the letters appear), the visor turns to a
rainbow wave and the disco floor lights from the middle out, the whole picture holds a moment, then a kick, a white flash, and the synth.

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | OSC | WAVE | DETUNE | SUB | GLIDE (0 = poly) |
| GLO | FILTER | CUTOFF | RESO | ENV | DECAY |
| ENV | AMP | ATTACK | DECAY | SUSTAIN | RELEASE |
| LFO | TALK BOX | TALK | VOWEL | MOVE | RATE |
| FX | FX | PHASER | CHORUS | DRIVE | PUMP |
| SEQ | BEAT | ARP | TEMPO | KICK | PERC |

Thirteen sounds on PRESETS: FILTER DISCO, ROBOT VOX, TALK SOLO, ACID FUNK, OCTAVE DISCO, SEQUENCE 77, DIGI SOLO,
HELMET BRASS, PHASE CHORDS, CRUNCH RIFF, STRINGS 79, PYRAMID, LA BOUCHE; then USER 1-4 (SAVE stores the sound there).
MIDI: CC 1 vowel, CC 74 cutoff, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound; MIDI clock and start/stop run the beat.

`demo.wav` is the emulator playing the first twelve (a chord, a riff, then the beat) at the FM-1's own 240 MHz.

On the chip it takes 39% of the 240 MHz at worst (eight-note chords with the beat running, on all thirteen sounds),
measured in fm1-emu's realistic mode (`FM1_STRICT=1`).

## Install it on an FM-1

ROBOTIQUE is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `robotique.dock` from [the latest release](https://github.com/Santein/fm1-robotique/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `robotique.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy robotique.dock`.
3. Hold HOME on the FM-1 and pick ROBOTIQUE.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=robotique) (Chrome or Edge, nothing to install): pick ROBOTIQUE and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> robotique.dock
```

This repository is also `instruments/robotique/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh robotique` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
