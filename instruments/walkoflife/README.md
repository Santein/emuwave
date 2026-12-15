# Walk of Life

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=walkoflife)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-walkoflife/releases/latest)**

https://github.com/user-attachments/assets/ea8e7bfc-7f5e-4533-ae1d-9196d8a57306

<img src="screen_walkoflife.png" width="480" alt="Walk of Life on the FM-1's screen: a spring landscape with hills, trees, flowers, stars and clouds, four small walkers on a path, and under it four rows of cells, one for each walker's loop">

A generative garden on your FM-1 (an fm1-dock module), made for Emuwave.

The music writes itself. You set the harmony and steer the walk.

## How it works

1. **Press a key under middle C.** It sets the key and the walk starts. Hold two or more keys together and the
   walkers walk on that chord instead of the scale.
2. **Turn the four knobs.** They change what the walkers play, not which notes you play.
3. **Play from middle C up**, if you like. Your notes are plucked, and each one is written into the PETALS' loop,
   where it stays until it changes away.

## The four walkers

Each walker plays a loop of cells. A cell is a height (a step on the scale, near the one before it), a chance to sound
and a force. Each time a loop comes round, some of its cells are born again near their neighbours. So the tune
repeats, and slowly changes.

| Walker | What it plays | Its loop |
| --- | --- | --- |
| ROOTS | A round bass, mostly the root and the fifth | 16 eighths (two bars) |
| PETALS | Plucked strings | 16 sixteenths (one bar) |
| STARS | FM bells | 20 sixteenths: it drifts against the bar and meets it again every five bars |
| CLOUDS | A pad: three notes of the harmony | 8 half notes (four bars) |

## The knobs

| Knob | What it does |
| --- | --- |
| KNOB1 **GROWTH** | How many cells sound: few, on the strong beats, up to nearly all of them |
| KNOB2 **MUTATION** | How fast the loops change. At 0 they repeat forever |
| KNOB3 **SEASON** | Register and brightness: WINTER (low and dark), AUTUMN, SPRING, SUMMER (high and bright). The landscape changes with it |
| KNOB4 **WIND** | Swing, space (more reverb), and from about 30 the wind itself |

## All the controls

| Control | What it does |
| --- | --- |
| Keys under middle C | One key: the key of the scale. Several held together: the chord |
| Keys from middle C up | Pluck the PETALS yourself; each note goes into their loop |
| KNOB1 to KNOB4 | GROWTH, MUTATION, SEASON, WIND |
| ALGORITHM | Tempo, 40 to 180 |
| SELECT | The scale: MAJOR, LYDIAN, MIXOLYDIAN, DORIAN, MINOR, PENTATONIC, MINOR PENTA, IN SCALE (Japanese) |
| PLAY | The walk starts or stops |
| REC | FREEZE: the loops stop changing (press again to let them grow) |
| SEQ | NEW SEED: a new garden |
| SCL | LEAP: every loop changes a lot, once |
| EDIT | The orchestra: GARDEN, NIGHT (darker, an electric piano for bells), GLASS (glassy bells, bright strings) |
| FX | The place: MEADOW (dry), WOODS, VALLEY (a long echo), CAVE (a big reverb) |
| LFO | Footsteps on the beat, on or off |
| ENV | HOLD: the chord under middle C keeps sounding after you let go |
| PRESETS | Ten scenes, then USER 1 to 4 |
| SAVE | Store the scene **and its garden as it is now** in a USER slot |

The same seed always grows the same garden: the seed is on the screen, and a scene keeps it.

MIDI: notes, the pitch wheel, CC 1 a gust of wind, CC 64 sustain, CC 7 volume, program change for the scene. MIDI
clock and start/stop drive the walk.

The ten scenes: STROLL, DAWN, NOCTURNE, TRAIL, SNOW, LEAVES, SEASIDE, ANTS, ZEN, FIREFLIES.

## The screen

At the top, the landscape the walkers cross. Each walker crosses it once a loop, so a cell is a place: where a note
falls, something grows there. ROOTS grow trees on the hills, PETALS grow flowers (the colour is the note), STARS light
up in the sky, CLOUDS drift with the wind. Things bloom when they are played again, and wither when they are not.

Under it, the harmony and the seed. Then the four loops, one row each: the cells that sound now, with their heights,
and where each walker is. At the bottom, the four knobs.

## How it was made

Everything is synthesized, nothing is sampled. The PETALS are plucked strings (Karplus-Strong: a delay line for each
string). The STARS are two-operator FM. The CLOUDS are two detuned saws through a filter. The landscape is drawn
line by line, nothing is a picture.

On the chip it takes up to 42 % of the 240 MHz, in fm1-emu's realistic mode (`FM1_STRICT=1`), with an eight-note
chord, six plucked notes, the bells and the reverb all at once. `-DWALK_PROFILE` in `module.cfg`'s cflags prints
render's share on the screen.

## Install it on an FM-1

It is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the FM-1
first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `walkoflife.dock` from [the latest release](https://github.com/Santein/fm1-walkoflife/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `walkoflife.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy walkoflife.dock`.
3. Hold HOME on the FM-1 and pick WALK OF LIFE.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=walkoflife) (Chrome or Edge, nothing to install): pick it and
press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> walkoflife.dock
```

This repository is also `instruments/walkoflife/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh walkoflife` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
