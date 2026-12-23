# HARDER BETTER **FARTER** STRONGER

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=farter)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-farter/releases/latest)**

https://github.com/user-attachments/assets/8b7a309a-d591-4b9c-b330-df43f73a1572

A fart synthesizer for the FM-1 (an fm1-dock module, FARTER in the module list), made for Emuwave. Every fart
is played, not sampled, so every one comes out different.

- **The flap**: each voice is a train of air puffs that open smoothly and slam shut. TIGHT sets how short each
  puff is (tight: a squeak; loose: a braap), ROUGH jitters them period by period, RATTLE makes every other one
  weaker and longer (the flapping goes subharmonic)
- **The body**: a resonant low-pass the puffs ring through. TONE is where it rings (ALGORITHM turns it on any
  page), CHEEKS how hard
- **The juice**: AIR is breath on each opening (all the way up and the tone fades out: silent but deadly), WET
  kicks crackles into the body and blows bubbles, FLUTTER makes the pressure waver unevenly (the brrr-rr-r),
  BRAAP drives the lot
- **The pressure**: PUSH is the attack, LUNGS how long the air lasts while you hold the key (100: forever),
  TAIL how it dies after you let go, SPUTTER how much it chops into pfft-pt-pt as it goes. The pitch drops as
  the pressure does
- **The shape**: the pitch moves along a SHAPE (FLAT, RISE, FALL, ARCH, WOBBLE, DRUNK) by BEND semitones
  (SELECT turns it) at SPEED. SIZE moves the whole thing from XS to XXL; GLIDE above 0 makes it one voice
  that slides
- **The room**: OPEN, TILES (a bathroom), TUB (under water, all bubbles), CHAIR (leather: it squeaks),
  CHURCH (the echo you dread); MIX how much of it
- **The fart machine** (PLAY): a fart kick, a wet slap and a squeak, in ROBOT, FUNK, MARCH and TRAP.
  STUTTER (ARP cycles it) chops the held farts in time: 8TH, 16TH, TRIPLET, ROBO
- **Harder**: on keys that sense force, pressing harder blows harder (louder, sharper). **SCL** lets one rip at
  random

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | CHEEKS | TIGHT | TONE | CHEEKS | RATTLE |
| GLO | PRESSURE | PUSH | LUNGS | TAIL | SPUTTER |
| ENV | SHAPE | SHAPE | BEND | SPEED | ROUGH |
| LFO | JUICE | FLUTTER | AIR | WET | BRAAP |
| FX | ROOM | ROOM | MIX | SIZE | GLIDE |
| SEQ | BEAT | BEAT | TEMPO | LEVEL | STUTTER |

PLAY runs the beat (with no beat picked it picks ROBOT), REC holds the notes, ARP the next STUTTER, SCL a
surprise. MIDI: notes, the pitch wheel, aftertouch (harder), CC 1 bend, CC 74 tone, CC 71 cheeks, CC 64 hold,
CC 7 volume, PC the sound; start, stop and the clock run the beat.

Twelve presets: **FARTIE** (the namesake: friendly, arching up and sputtering out), SQUEAKER, THE BRAAP,
SNEAKY SBD, WET ONE, BATHTUB, MACHINE GUN (stuttered in 16ths), WHOOPEE (the cushion), LEATHER SEAT, TUBA
(XXL, gliding, in a church), ROBOFARTER (the robot beat and ROBO stutter), STRONGER (the funk). Then USER 1-4:
SAVE stores the sound there.

## The look

Flat shapes in electric blue, pink, coral, black and cream, with zebra stripes and halftone dots: gooey
metaballs worked out on a 4-pixel grid and read between the grid points for every pixel, so the edges stay
round. Pink and the dots throw a coral shadow, down and to the right.

**The opening** (about 5 s; any key, button or knob skips it): the shapes cover the whole screen, pink on top,
swirling. Pfft: pink splits and slides off to the edges, then the dots and the black, the zebra, the blue, one
after another, and the picture opens on a cream middle, where the name arrives a word at a time, a fart a word:
**HARDER** pops in on a short high one, **BETTER** on another; a pink pair of cheeks rises at the foot and
**FARTER** pops in big on a long FARTIE, its letters hopping one by one on the flaps while the word swells and
wobbles and a cloud blows out of the cheeks behind it; **STRONGER** stamps in, in coral, on a deep low one with
the fart kick, and the picture shakes.

**While you play**: the same shapes drift around the picture, the zebra stripes scrolling like wind. The cheeks
sit at its foot and squish and jiggle with the sound (faster with FLUTTER, bouncing on the beat's kick). Every
fart puffs a cloud out of them, blue, zebra, black or dotted by turns (dotted more often when it's WET): it
swells while the note lasts, rises faster the higher the note, wobbles sideways with the flutter, and when you
let go it drifts up, shrinks and melts into the shapes around it (metaballs merge like goo). STUTTER makes a
string of small puffs, one per chop. A loud BRAAP shakes the picture.

On the chip: 26% of the FM-1's CPU at worst (eight-note chords with the beat running, on all twelve presets), measured
in fm1-emu's realistic mode (`FM1_STRICT=1`). The room runs at half rate.

## Install it on an FM-1

FARTER is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on
the FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `farter.dock` from [the latest release](https://github.com/Santein/fm1-farter/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `farter.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy farter.dock`.
3. Hold HOME on the FM-1 and pick FARTER.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=farter) (Chrome or Edge, nothing to install): pick HARDER BETTER FARTER
STRONGER and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> farter.dock
```

The lettering: `python3 art/make_art.py` turns New York Extra Large Black and Futura into `farter_art.h` (only when
it changes). The shapes are drawn in code.

This repository is also `instruments/farter/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh farter` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock. The name is a joke on a song title; no part of the song is in it.
