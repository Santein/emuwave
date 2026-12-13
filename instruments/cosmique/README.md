# COSMIQUE

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=cosmique)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-cosmique/releases/latest)**

<img src="screen_cosmique.png" width="480" alt="COSMIQUE on the FM-1's screen">

A space disco machine for the FM-1 (an fm1-dock module), made for Emuwave. Inspired by the late-seventies records
that put a string machine, a sequenced octave bass and a whistling lead synth over a four-on-the-floor kick and sent
it all into orbit. The gear and the habits, not any one record: every pattern, preset and the intro's music are its own.

- **The orchestra**: eight voices, WAVE: STRINGS (a divide-down string machine, two detuned saws), BRASS (a saw and
  a square, with a filter that swells), GLASS (an FM crystal, a carrier and its twin on a modulator at 3.5) or VOX (a
  breathing pulse choir). OCTAVE adds a 16' saw, a 4' saw or both. ENSEMBLE is the string machine's chorus, three
  taps swinging 120 degrees apart. A resonant four-pole low-pass; ALGORITHM sweeps CUTOFF from anywhere
- **THE LEAD** (LFO page): a mono FM whistle that sings the top key you hold, over the orchestra. GLIDE between
  notes, a VIBRATO that comes in late, TONE from a pure whistle to a reed
- **THE BASS** (ENV page): a saw and a square through their own filter, playing a LINE under the lowest key you
  hold: OCTAVES, SEQUENCE (root, octave, fifth, octave in sixteenths), GALLOP, OFFBEAT, ORBIT (the keys you hold, up
  two octaves), PEDAL. SELECT turns the line, TONE its brightness, DECAY how long each note rings
- **STARS** (SEQ page): a bell that twinkles the notes you hold two octaves up, on random sixteenths, panned
- **CHORD** (the ARP button cycles it): one key plays an OCTAVE, a FIFTH, MIN7, MAJ7 or SUS4. REC is HOLD
- **The beat**: PLAY starts the drums: GALAXY (four on the floor, the open hat on the off-beat, a syndrum fill every
  fourth bar), HUSTLE, SYNDRUM (the pew on every off-beat), STARSHIP, SLOW
- **LIFTOFF** (SCL): a riser of noise climbing for 1.6 s into a boom, a laser and a crash
- **Space** (FX page): a big hall, a ping-pong echo in dotted eighths (the lead, the stars and the syndrums go into
  it), and a four-stage phaser on the orchestra with its SWEEP rate
- **The screen**: the stars rush past, COSMIQUE comes at you in chrome over a riser, and at the boom a space disco
  fades in under it, to the machine's own four bars (A minor, F, G, E minor, the lead singing on top; any key skips
  it). Then the painting over the panel: the stars drift by, the floor lights up under the notes in the bar's colour,
  the neon pulses and the mirror ball flashes on the kick, STARS sparkle; LIFTOFF shakes it and the stars go to warp

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | ORCHESTRA | WAVE | DETUNE | OCTAVE | ENSEMBLE |
| GLO | SHAPE | CUTOFF | RESO | ATTACK | RELEASE |
| ENV | THE BASS | BASS (0 = off) | LINE | TONE | DECAY |
| LFO | THE LEAD | LEAD (0 = off) | GLIDE | VIBRATO | TONE |
| FX | SPACE | REVERB | ECHO | PHASER | SWEEP |
| SEQ | BEAT | TEMPO | DRUMS | KIT | STARS |

Twelve sounds on PRESETS: MAGIC ORBIT, STARSHIP, NEBULA, COSMO HUSTLE, ZERO GRAVITY, LASER LOVE, SATELLITE, LUNAR
DANCE, ANDROMEDA, ION DRIVE, SUPERNOVA, DEEP SPACE; then USER 1-4 (SAVE stores the sound there).
MIDI: CC 1 vibrato, CC 74 cutoff, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound; MIDI clock and start/stop run
the beat.

The picture was made with ChatGPT's image generator (`art/space_source.png`); `art/make_art.py` brings it down to
360 x 240 in 16 colours and sets the titles in Futura Condensed ExtraBold as 16-level masks, all into
`cosmique_art.h` (about 48 KB of the module's flash).

On the chip it takes 23-36% of the 240 MHz across the twelve sounds (SUPERNOVA, all octave layers with MAJ7 chords,
is the heaviest), measured with `-DCOSMIQUE_PROFILE` in module.cfg's cflags, which prints render's share on the screen.

## Install it on an FM-1

COSMIQUE is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `cosmique.dock` from [the latest release](https://github.com/Santein/fm1-cosmique/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `cosmique.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy cosmique.dock`.
3. Hold HOME on the FM-1 and pick COSMIQUE.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=cosmique) (Chrome or Edge, nothing to install): pick COSMIQUE and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> cosmique.dock
```

The picture: `python3 art/make_art.py` turns `art/`'s painting into `cosmique_art.h` (only when it changes).

This repository is also `instruments/cosmique/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh cosmique` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
