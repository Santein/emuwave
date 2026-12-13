# HOLLY JOLLY XMAS

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=hollyjolly)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-hollyjolly/releases/latest)**

<img src="screen_hollyjolly.png" width="480" alt="HOLLY JOLLY XMAS on the FM-1's screen: the Christmas village under the title, the preset and the WAVE page">

A Christmas machine for the FM-1 (an fm1-dock module), made for Emuwave: everything a Christmas song needs, under
one hand. Hold a chord and you get an orchestra, a bass line under it, a bell on the top note, snow twinkling over it
and sleigh bells on the beat. The patterns, presets and sounds are its own; the intro plays the refrain of Jingle Bells
(James Lord Pierpont, 1857, long in the public domain).

- **The orchestra**: eight voices, WAVE: CELESTA (a struck bar, its hammer's bright partial gone fast), CHOIR (a
  breathing pulse choir), STRINGS (two detuned saws), BRASS (a saw and a square, with a filter that swells) or ORGAN
  (church drawbars 8', 4', 2 2/3' with a percussion click). OCTAVE adds a 16' saw, a 4' saw or both to the choir, the
  strings and the brass. ENSEMBLE is a three-phase chorus. A resonant four-pole low-pass; ALGORITHM sweeps CUTOFF
- **CHORD** (the ARP button cycles it): one key plays MAJOR, MAJ6, MAJ7, DOM7 or MINOR. REC is HOLD
- **THE TOP** (LFO page): one voice on the top key you hold. VOICE: a FLUTE (it glides, the vibrato comes in late),
  a GLOCKENSPIEL an octave up, or the CHIMES. The bells are struck again on every new key
- **THE BASS** (ENV page): a saw and a square through their own filter (a tuba when TONE is low, a string bass when
  high), playing a LINE under the lowest key: OOM-PAH (the root and the fifth below), WALKING (up the chord and back
  down), POLKA, BOOGIE (the rock-and-roll eighths), OCTAVES, PEDAL. It hears a minor chord and takes its third. In
  the waltz it plays one a bar. SELECT turns the line, DECAY how long each note rings
- **SNOW** (SEQ page): a celesta twinkling the notes you hold two octaves up, on random sixteenths, panned
- **The beat**: PLAY starts it. SLEIGH (the bells on the eighths, the hooves trotting, brushes), JINGLE (a pop beat,
  the bells in sixteenths), ROCKIN (rock and roll, the eighths swung), SWING (brushes, the ride's ding ding-a), WALTZ
  (in three: oom, pah, pah), MARCH (the toy soldiers' snare, a roll into each bar). The sleigh bells are four small
  resonators struck at random, thicker at first; the hooves a woodblock
- **MAGIC** (SCL): a whip's swish and crack, a shake of the sleigh bells and a bell tree running down two octaves
- **FX**: a church REVERB, a ping-pong ECHO in dotted eighths (the top voice, the snow and the bells go into it),
  VINYL (an old record's clicks and hiss) and WARMTH (the mix darker and pushed into a valve)
- **The screen**: the snow falls in the dark, a bell tree runs down and "Holly Jolly" comes in gold; at the whip's
  crack a Christmas village fades in and the machine plays Jingle Bells on the sleigh beat (any key skips it). Then
  the painting over the panel: the snow falls, the windows and the tree's lights glow under the notes you play, the
  ribbons pulse and the tree's star flashes on the beat, SNOW sparkles, MAGIC sends a comet across the sky. The bar
  is a string of Christmas lights, the step that sounds lit white

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | ORCHESTRA | WAVE | DETUNE | OCTAVE | ENSEMBLE |
| GLO | SHAPE | CUTOFF | RESO | ATTACK | RELEASE |
| ENV | THE BASS | BASS (0 = off) | LINE | TONE | DECAY |
| LFO | THE TOP | TOP (0 = off) | VOICE | GLIDE | VIBRATO |
| FX | FX | REVERB | ECHO | VINYL | WARMTH |
| SEQ | BEAT | TEMPO | DRUMS | KIT | SNOW |

Twelve sounds on PRESETS: SLEIGH RIDE, SUGAR PLUM, ROCKIN TREE, JINGLE POP, SILENT NIGHT, ANGEL CHOIR, TOY SOLDIERS,
FIRESIDE, SNOW WALTZ, CHURCH BELLS, NORTH POLE, SANTA SWING; then USER 1-4 (SAVE stores the sound there).
MIDI: CC 1 vibrato, CC 74 cutoff, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound; MIDI clock and start/stop run
the beat.

The picture was made with ChatGPT's image generator (`art/village_source.png`); `art/make_art.py` brings it down to
360 x 240 in 16 colours, marks its reds and its golds, and sets the titles (Snell Roundhand, Bodoni and Copperplate,
from macOS) as 16-level masks, all into `hollyjolly_art.h` (about 51 KB of the module's flash).

On the chip it takes 17-42% of the 240 MHz across the twelve sounds (ROCKIN TREE, the organ with MAJ6 chords on all
eight voices, is the heaviest; 44% at most, with the intro), measured with `-DHOLLY_PROFILE` in module.cfg's cflags,
which prints render's share on the screen.

## Install it on an FM-1

HOLLY JOLLY XMAS is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `hollyjolly.dock` from [the latest release](https://github.com/Santein/fm1-hollyjolly/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `hollyjolly.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy hollyjolly.dock`.
3. Hold HOME on the FM-1 and pick HOLLY JOLLY XMAS.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=hollyjolly) (Chrome or Edge, nothing to install): pick HOLLY JOLLY XMAS and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> hollyjolly.dock
```

The picture: `python3 art/make_art.py` turns `art/`'s painting into `hollyjolly_art.h` (only when it changes).

This repository is also `instruments/hollyjolly/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh hollyjolly` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
