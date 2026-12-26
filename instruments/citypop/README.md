# TOKYO TWILIGHT

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=citypop)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-citypop/releases/latest)**

https://github.com/user-attachments/assets/ca75a455-c2aa-4e8a-b1b3-4cd099b79a1b

A Japanese City Pop machine for the FM-1 (an fm1-dock module), made for Emuwave. Inspired by the Tokyo records of
the early eighties and the gear they were made on (a DX7's electric piano, slap bass, a LinnDrum, chorus on
everything, chords with ninths and thirteenths in them), not any one record.

- **The FM piano**: eight voices, each a carrier and a modulator at RATIO (X0.5 to X14) whose depth (INDEX) falls
  as the note sounds, the way a DX electric piano's brightness does, plus TINE, the high ping on top. Harder keys are
  brighter. LAYER adds two detuned saws under it for brass, strings and pads. ALGORITHM (MPK knob 7) turns INDEX
- **CHORD** (the ARP button cycles it): one key plays MAJ7, MAJ9, MIN7, MIN9, DOM13 or SUS4, strummed upwards
- **The auto bass**: an FM bass under the lowest key you hold, on the steps: ROOT, FUNK, SLAP (thumb and pop),
  WALK, OCTAVE, 3-3-2. SELECT (MPK knob 5) turns the line, TONE its brightness, SNAP its attack
- **The beat**: PLAY starts LinnDrum-style drums: CITY, FUNK, DISCO, SHUFFLE (half time, swung, with ghost
  notes), BALLAD, FUSION (with a tom fill every fourth bar). SCL plays a tom fill. REC is HOLD (latch the chord)
- **Effects**: a stereo chorus and a ping-pong echo in dotted eighths
- **The screen**: a resort at sunset that pans from the villa to the city across the bay while TOKYO drops in,
  TWILIGHT slides after it and シティ・ポップ types itself under them, to a IV-iii-ii-V-I on the piano. Then the
  bay over the panel: the water ripples, the city's windows light up with what you play, the notes rise as light on
  the water, the sun warms on the beat; the steps glow from the sun's gold down to the pool's blue

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | FM PIANO | RATIO | INDEX | TINE | LAYER |
| GLO | FILTER | CUTOFF | RESO | ENV | DECAY (the FM depth's too) |
| ENV | AMP | ATTACK | DECAY | SUSTAIN | RELEASE |
| LFO | AUTO BASS | BASS (0 = off) | LINE | TONE | SNAP |
| FX | FX | CHORUS | ECHO | FEEDBK | VIBRATO |
| SEQ | BEAT | CHORD | TEMPO | DRUMS | KIT |

Twelve sounds on PRESETS: TWILIGHT EP, MIDNIGHT FM, SLAP KING, SUMMER BRASS, STRINGS 1984, GLASS BELL, RESORT PAD,
CITY LIGHTS, SEA BREEZE, TOKYO 1985, CRYSTAL, LATE SHOW; then USER 1-4 (SAVE stores the sound there).
MIDI: CC 1 vibrato, CC 74 cutoff, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound; MIDI clock and start/stop run
the beat.

On the chip it takes 36% of the 240 MHz at worst (eight-note chords with the beat running, on all twelve sounds),
measured in fm1-emu's realistic mode (`FM1_STRICT=1`).

The picture was made with ChatGPT's image generator (`art/citypop_source.png`); `art/make_art.py` brings it down
to 360 x 240 in 16 colours as `citypop_art.h` (43 KB of the module's flash).

## Install it on an FM-1

TOKYO TWILIGHT is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the
FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `citypop.dock` from [the latest release](https://github.com/Santein/fm1-citypop/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `citypop.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy citypop.dock`.
3. Hold HOME on the FM-1 and pick TOKYO TWILIGHT.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=citypop) (Chrome or Edge, nothing to install): pick TOKYO TWILIGHT and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> citypop.dock
```

The picture: `python3 art/make_art.py` turns `art/`'s painting into `citypop_art.h` (only when it changes).

This repository is also `instruments/citypop/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh citypop` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
