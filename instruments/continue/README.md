# Continue?

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=continue)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-continue/releases/latest)**

https://github.com/user-attachments/assets/1c7c444d-8ce9-41fc-a821-59080865c133

<img src="screen_continue.png" width="480" alt="Continue? on the FM-1's screen: a pixel-art level whose bricks are the notes of a tune, with a knight, a cat and a robot running over them, a mole under the ground and green bugs eating the blocks">

A chiptune game for your FM-1 (an fm1-dock module), made for Emuwave. **Your song is the level.**

It starts in silence. There are no presets, no chords to pick and no band.

## How it works

1. **Press a key.** It sounds at once, the hero starts to run, and the note is left behind as a block.
2. **Keep playing.** The level is two bars long and goes round. Every lap the hero lands on your blocks, and they play.
   Hold a key and its block becomes a platform. Press several keys together and the block is a fast arpeggio.
3. **Change hero with SELECT.** There are four, one for each channel of an old console, and they all run together.
4. **Mind the bugs.** The first bite moves a note to a near one your song already uses. The second eats it. Play that
   note, in any octave (its keys blink), and you squash the bug and mend the block.
5. **Stop, and you lose it.** The bugs empty the level and **CONTINUE?** counts down from nine while the song winds
   down. Play any note and all of it comes back at once. At zero it's GAME OVER (PLAY still brings the song back).

## The four heroes

| Hero | Channel | Suits (ALGORITHM) |
| --- | --- | --- |
| KNIGHT | A pulse wave, the lead | LEAD, COIN, GHOST, LASER |
| CAT | A second pulse wave | LEAD, COIN, GHOST, LASER |
| MOLE | A stepped triangle, two octaves down | DIGGER, HOPPER (octaves), DRUMMER, POCKET (a 4-bit saw) |
| ROBOT | Noise and a drum | CLASSIC, METAL, HUGE, TINY |

The ROBOT's keys: C kick, C# big kick, D snare, D# clap, E hat, F open hat, F# metal, G G# A toms, A# zap, B crash.

## Power is sound

Notes and squashed bugs fill the bar at the top right; eaten blocks empty it. **BIG** gives the pulses a second voice,
**ECHO** an echo in time, **MAX** lifts the echo an octave.

## The knobs

| Knob | What it does |
| --- | --- |
| KNOB1 **GRAVITY** | In the middle, nothing. Left: notes float up and sway. Right: they fall |
| KNOB2 **DANGER** | How many bugs. At 0 there are none, and the level goes round forever |
| KNOB3 **SPEED** | 60 to 220 beats a minute |
| KNOB4 **GLITCH** | A badly seated cartridge: the heroes read the wrong part of the level, and the picture goes with them |

## All the controls

| Control | What it does |
| --- | --- |
| SELECT, ALGORITHM | The hero, and its suit |
| PRESETS | The world, 1-1 to 1-4: four levels for the parts of a song, changed on the next lap |
| PLAY | Pause. On the title: your last game, or a level to listen to |
| REC | BUILD on or off. Off, the keys sound but leave nothing |
| SCL | The world upside down: the tune is inverted, about the axis that keeps it closest to its own key |
| ARP | The heroes turn round: the tune backwards |
| GLO | The STAR: twice as fast, at full power, and bugs die when they touch you |
| SEQ | The SWARM: the level is eaten in about two bars. Play a note to stop it |
| EDIT | The BOMB: all of this hero's blocks go |
| FX | Mends everything the bugs have done |
| OCT- / OCT+ | The keys' octave |
| SAVE | The four worlds and the suits, into the cartridge |

MIDI: notes, the pitch wheel, CC 1 vibrato, CC 7 volume, CC 64 sustain, program change for the world. MIDI clock and
start / stop drive the run.

## Install it on an FM-1

It is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the FM-1
first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `continue.dock` from [the latest release](https://github.com/Santein/fm1-continue/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `continue.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy continue.dock`.
3. Hold HOME on the FM-1 and pick CONTINUE?.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=continue) (Chrome or Edge, nothing to install): pick it and
press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> continue.dock
```

This repository is also `instruments/continue/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh continue` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock. The characters, pictures and tunes are original.
