# EFFIN GUITARS

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=effin)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-effin/releases/latest)**

<img src="screen_effin.png" width="480" alt="EFFIN GUITARS on the FM-1's screen">

An electric guitar for the FM-1 (an fm1-dock module), made for Emuwave. It opens on a painted electric guitar:
the painting lights up zone by zone with the lick it plays, electric arcs run over it, then the title
drops in on the big chord. Any key skips it.

- **Six strings**: plucked-string models (a delay line a period long, a loop filter, the pick's shape and where it
  hits), heard through real pickup positions: NECK, N+M, MIDDLE, M+B, BRIDGE, and two humbuckers. A note played again
  re-plucks its own string
- **BEND on ALGORITHM, on every page**: hold a note and turn it up, a quarter tone a click (a whole step in 8), or down
  for the whammy (up to an octave either way). Let go of every key and the string springs back. Turn it before you
  play for a pre-bend. The screen shows how far you are bent
- **Play modes**: POLY (with STRUM: the notes of a chord come one string after another), LEGATO (one string: a new key
  while one is held is a hammer-on, letting go a pull-off), POWER (root, fifth, octave from one key), OCTAVES
- **The pedalboard**: COMP, WAH (SELECT is the pedal, TOUCH makes it an auto-wah), DRIVE (overdrive, a fuzz past 75),
  PHASER, FLANGER, CHORUS, TREMOLO, DELAY (ping-pong, SCL taps its time), REVERB
- **The amp**: GAIN (one stage, two past 52), BASS MID TREBLE, PRESENCE, a power stage, the CAB (DI, 1X12, 2X12, 4X12)
  and a noise GATE
- **Playing it**: REC held is the palm mute (chugs), PLAY the solo BOOST, VIBRATO shakes a held note after a moment;
  the mod wheel and how hard you press a key do it too
- **The screen**: the guitar lit by the notes you play, with arcs as hot as the gain; the pedalboard with each
  pedal's LED as far as it is turned up

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | GUITAR | PICKUP | PICK | SUSTAIN | MUTE |
| SEQ | PLAY | MODE | STRUM | RING | VIBRATO |
| GLO | AMP | GAIN | BASS | MID | TREBLE |
| ENV | CAB | CAB | PRESENCE | GATE | LEVEL |
| FX | STOMP | COMP | DRIVE | WAH | TOUCH |
| LFO | MOD | CHORUS | FLANGER | PHASER | TREMOLO |
| ARP | SPACE | DELAY | TIME | FEEDBACK | REVERB |

Twelve styles on PRESETS: CLEAN, CRUNCH, ROCK, HEAVY METAL, BLUES, FUNK, JAZZ, SURF, GRUNGE, 80S LEAD, DREAM POP,
MONEY WAH; then USER 1-4 (SAVE stores the sound there). The keys start on F2 (OCT- / OCT+ move them), near the
guitar's low E.

MIDI: notes, the pitch wheel (+-2), CC 1 vibrato, CC 4 or CC 11 the wah (an expression pedal), CC 64 let ring,
CC 7 volume, channel pressure vibrato, PC the style.

In Emuwave's browser version, from the computer keyboard: `,` and `.` turn ALGORITHM (BEND), the left and right
arrows SELECT (WAH), up and down PRESETS.

## On the chip

- 76 KB of flash (43 KB of it the picture, read in place) and 222 KB of the 272 KB of module RAM.
- On the emulated FM-1 at 240 MHz it takes 15-23% of the chip while playing, 27% at most; with every pedal turned up
  and six strings ringing, about 35%. The audio budget is 5.8 ms a block, and fm1-dock's rule is to stay under half.
- Settings go to flash only after 2 s without a change and when nothing is sounding, because a flash erase stops the
  sound.

`demo.wav` is the intro and then all twelve styles (an open E chord strummed, a lick with a whole-step bend, palm-muted
chugs). It was rendered by the same C code run natively on a Mac, not by the emulator.

## Install it on an FM-1

EFFIN GUITARS is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `effin.dock` from [the latest release](https://github.com/Santein/fm1-effin/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `effin.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy effin.dock`.
3. Hold HOME on the FM-1 and pick EFFIN GUITARS.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=effin) (Chrome or Edge, nothing to install): pick EFFIN GUITARS and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> effin.dock
```

The picture: `python3 art/make_art.py` turns `art/`'s painting into `effin_art.h` (only when it changes).

This repository is also `instruments/effin/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh effin` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
