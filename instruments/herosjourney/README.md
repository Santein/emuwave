# HERO'S JOURNEY

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=herosjourney)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-herosjourney/releases/latest)**

https://github.com/user-attachments/assets/6edfc8c6-1782-4d70-b2ac-54a05d9401aa

An instrument for medieval music on the FM-1 (an fm1-dock module), made for Emuwave. Its presets are the twelve stages
of the hero's journey, and each is a page of an illuminated manuscript: an instrument of the time, a church mode, a
dance, a room, a miniature.

| | Stage | Instrument | Mode | Dance |
| --- | --- | --- | --- | --- |
| I | **Ordinary World** | a lute | C Ionian | ductia |
| II | **The Call** | a horn, in parallel fourths | G Mixolydian | march |
| III | **The Refusal** | a harp, and its canon three beats later | A Aeolian | fifth rhythmic mode |
| IV | **The Mentor** | monks in organum | D Dorian | procession |
| V | **The Threshold** | a hurdy-gurdy, its bridge buzzing | D Dorian | trotto |
| VI | **The Trials** | a shawm | G Mixolydian | estampie |
| VII | **The Cave** | a portative organ, with discant | E Phrygian | fifth rhythmic mode |
| VIII | **The Ordeal** | bagpipes | E Phrygian | saltarello |
| IX | **The Reward** | a psaltery, in gymel and canon | F Lydian | first rhythmic mode |
| X | **The Road Back** | a flute | D Dorian | saltarello |
| XI | **Resurrection** | bells in fifths and canon | C Ionian | procession |
| XII | **The Return** | a vielle, in gymel | G Mixolydian | estampie |

## Playing it

- **Just play.** Every key falls in the mode, so there are no wrong notes; the keys of the mode glow. A key outside it
  plays its neighbour with a grace. (KEYS on FICTA: every key as written)
- **ORGANUM** adds the voices of the time to your melody: parallel fifths, fourths below, COMPOS (the fourth and the
  octave below), GYMEL (thirds), FAUXBRD (fauxbourdon: the fourth and the sixth below), DISCANT (a voice that moves
  against yours, always on a consonance)
- **CANON** sings your line again, 1 to 8 beats later, at the unison, the fifth (AT V) or the octave (VIII): play a
  round by yourself, in time with the dance
- **PLAY** starts the band: a tabor, a pair of nakers, jingles, a bell, in one of the six rhythmic modes of Notre Dame or
  a dance (estampie, saltarello, trotto, ductia, march, procession)
- **ARP** calls the minstrel. He makes up estampies: each phrase twice, first with an open ending, then with a closed
  one, on the finalis. While you play he stops and listens; when you stop he goes on near your last note. The keys he
  plays light up, so you can play along
- **The drone** sounds under your notes and the band; **SEL** holds it. BUZZ is the hurdy-gurdy's loose bridge, which
  rattles on the strong beats
- **GRACES**: a plica (a slide from the step below), a mordent, a trill, a turn, and how OFTEN
- **TUNING**: PYTHAG stacks pure fifths from the finalis, as they tuned then; or EQUAL, to play with other instruments
- **SELECT** gives the stage to another instrument; **ALGORITHM** is the breath, the bow, the touch: louder and brighter

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | VOICE | TONE | ATTACK | RELEASE | VIBRATO |
| ENV | GRACES | GRACE | OFTEN | SPEED | BREATH |
| GLO | MODE | MODE | FINALIS | KEYS | TUNING |
| LFO | ORGANUM | ORGANUM | VOICES | CANON | C.LEVEL |
| FX | ABBEY | ABBEY | DRONE | D.LEVEL | BUZZ |
| SEQ | DANCE | DANCE | TEMPO | DRUMS | BUSY |

REC holds the notes. PRESETS: the twelve stages, then USER 1-4 (SAVE stores the sound there). MIDI: notes, the pitch
wheel, CC 1 vibrato, CC 7 volume, CC 11 the breath, CC 64 sustain, PC the stage; MIDI start, stop and clock run the band.

**The screen** is the page. The gold leaf of the miniature catches the light as you play; your notes are written as
square neumes on a four-line staff (a lozenge for a grace, blue for the minstrel's); in the lower margin the beast that
plays the stage's instrument hops along (an ape with a lute, a pig with bagpipes, a cat with a vielle, three geese
singing), and a rabbit knight jousts with a snail, one charge for every bar of the dance.

**The sound** is all made on the chip, nothing sampled. The lute, harp and psaltery are plucked strings (a tuned delay
with its own damping), in pairs where the instrument has courses; the bowed and blown ones, and the monks, are
band-limited waves through a body of three resonances; the bells are four partials.

On the chip: just under 50% of the FM-1's CPU at worst (RESURRECTION's bells; eight-note chords with the band running,
on every stage), measured in fm1-emu's realistic mode (`FM1_STRICT=1`).

The miniatures, the beasts and the page were painted with ChatGPT's image generator (`art/*_source.png`);
`art/make_art.py` brings them down to 16 colours each as `herosjourney_art.h`. The blackletter is KaTeX Fraktur Bold,
under the SIL Open Font License 1.1 (`art/KaTeX_Fraktur-Bold.ttf`, `art/OFL.txt`).

## Install it on an FM-1

HERO'S JOURNEY is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on
the FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `herosjourney.dock` from [the latest release](https://github.com/Santein/fm1-herosjourney/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `herosjourney.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout:
   `python3 tools/dock.py deploy herosjourney.dock`.
3. Hold HOME on the FM-1 and pick HERO'S JOURNEY.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> herosjourney.dock
```

In [Emuwave](https://github.com/Santein/emuwave), `tools/build_instrument.sh herosjourney` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
