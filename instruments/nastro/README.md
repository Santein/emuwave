# NASTRO

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=nastro)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-nastro/releases/latest)**

https://github.com/user-attachments/assets/60db554b-d590-4d50-9908-36077daa0a59

A tape-loop instrument for the FM-1 (an fm1-dock module), made for Emuwave. A 1970s reel-to-reel deck on a desk in
the afternoon sun: play the little synth, record it into a loop of tape, play over it or layer more on, and let the
tape wear.

- **The synth**: six voices: PIANO (a tine electric piano), FELT, ORGAN, STRINGS, BELL; TONE, ATTACK, RELEASE
- **The loop**: 7.3 s of tape at 14.7 kHz. **REC** starts the first take, **REC** again closes the loop (or **PLAY**),
  then **REC** turns overdub (sound on sound) on and off
- **The wear**: WEAR (ALGORITHM, MPK knob 7, on any page) ages the loop every pass: the top end goes, hiss creeps in,
  the sound drops out here and there. **ARP** is FREEZE: the loop stays as it is
- **The deck**: **PLAY** stops the motor (the tape slows down, and spins back up), **SEQ** plays it backwards,
  **SEL** at half speed; SPEED (SELECT, MPK knob 5) from 25% to 200%, and the joystick an octave either way.
  Wow, flutter, hiss, saturation, a tape echo, AGE (the playback's top end). **LFO** twice erases the tape
- **Pages**: EDIT SOURCE, GLO TAPE, ENV DECK, FX SPACE; twelve presets and four USER slots (SAVE)
- **The screen**: the reels turn at the tape's speed, the packs move from one reel to the other as the loop plays,
  the tape at the heads shows the loop going by and gets dirtier as it wears; a REC lamp, two needle meters, the
  counter. FREEZE turns it sepia. The intro painting was made with ChatGPT's image generator (art/make_art.py)

On the chip: 37% of the audio block at worst, in fm1-emu's strict mode (eight notes held over a loop being recorded).

**Version 4**: SAVE goes on to the next USER slot after a restart too, instead of starting again from USER 1; two sounds
whose names were cut on the screen have shorter ones, CASSETTE ORG and LOFT STRINGS.

**Version 3**: the notes last as long as they should (every decay, attack and release over 30 ms used to come out as
30 ms, so the pianos and the bell were a short pluck); the dropouts really happen, and add up pass after pass; no click
where the loop closes or as recording goes on and off; LFO twice always erases; FREEZE in the first take closes the
loop and keeps it.

## Install it on an FM-1

NASTRO is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `nastro.dock` from [the latest release](https://github.com/Santein/fm1-nastro/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `nastro.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy nastro.dock`.
3. Hold HOME on the FM-1 and pick NASTRO.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=nastro) (Chrome or Edge, nothing to install): pick NASTRO and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> nastro.dock
```

The picture: `python3 art/make_art.py` turns `art/`'s painting into `nastro_art.h` (only when it changes).

This repository is also `instruments/nastro/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh nastro` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
