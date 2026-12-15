# Pazziate Pazzià<br>Pazziatatà

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=pazziate)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-pazziate/releases/latest)**

https://github.com/user-attachments/assets/d9d8d8e6-b36b-4ed5-8074-ffe9df3177f1

<img src="screen_pazziate.png" width="480" alt="Pazziate Pazzià Pazziatatà on the FM-1's screen: a painted gulf with a volcano, the chord that sounds in big letters, the next four chords, and the four musicians with their levels">

A street band on your FM-1 (an fm1-dock module), made for Emuwave. *Pazzià* means to play and to fool about.

You play the tune. The band plays around you.

## How it works

1. **Press a key under middle C.** That key is the key of the song, and the band comes in.
2. **Play the tune from middle C up.** The band follows its chords, bar by bar. The screen shows the chord that sounds,
   big, and the next three in boxes below it.
3. **Press REC for the FINALE.** The band plays one bar on the dominant, then ends on four strokes: ta-ta-ta-TA.

Or press **SCL** for the **PAZZIATA**: the castanets roll, the band plays faster and faster for four bars, then
crashes into the finale.

## Your voice

EDIT picks what your right hand plays. Each one is built differently:

| Voice | What it is |
| --- | --- |
| MANDOLINO | Two plucked strings a note. Hold a note and it goes into tremolo by itself, as a mandolin player does. |
| CANTO | A singing voice: three vowel formants that open from "o" to "a". One note at a time; it slides between notes. |
| FISARMONICA | An accordion: three reeds, one a little sharp and one a little flat. |
| CLARINETTO | The feast's band clarinet: hollow, one note at a time, legato. |
| PIANINO | The street's barrel piano: in octaves, and it hammers on a held note. |
| VIOLINO | Two bowed strings with a slow vibrato. |

## The band

The four knobs are four musicians. Each goes from 0 (out) to 100 (wild). Low values play little: the beat and not
much else. High values play everything: rolls, fills and extra instruments.

| Knob | Musician |
| --- | --- |
| KNOB1 | **CHITARRA**: a guitar that strums the chord in the style, and a double bass. In the MARCIA they become the brass and the tuba. |
| KNOB2 | **SECONDA**: a second mandolin. It plays a third or a sixth under your tune. Over 70, it fills your rests with arpeggios. |
| KNOB3 | **TAMMORRA**: the frame drum with its jingles, the castanets, the triccheballacche, the putipù and the scetavajasse. In the MARCIA, the bass drum, cymbals and snare; in the NEOMELODICO, a drum machine. |
| KNOB4 | **PAZZIA**: the madness. Grace notes before your notes, rolls, the putipù's grunt. |

## The styles

SELECT (or SEQ) changes the style. Each has its own chords, its own rhythm and its own guitar.

| Style | Feel | Chords |
| --- | --- | --- |
| TARANTELLA | fast 12/8 | tonic and dominant |
| TAMMURRIATA | the tammorra's turn | tonic and the chord a tone below |
| CANZONE | the old songs, a habanera | in minor, the major chord on the flat second |
| SERENATA | slow 12/8, an arpeggio | the long cadence |
| VALZER | 3/4, oom-pa-pa | tonic and dominant |
| MARCIA | the band in the square | tonic and dominant |
| NEOMELODICO | today's pop, a drum machine | four chords that loop |

## All the controls

| Control | What it does |
| --- | --- |
| Keys under middle C | Set the key (GIRO). With ARP on: play the chord yourself (A MANO) |
| Keys from middle C up | The tune |
| KNOB1 to KNOB4 | CHITARRA, SECONDA, TAMMORRA, PAZZIA |
| ALGORITHM | Tempo |
| SELECT, SEQ | The style |
| EDIT | The voice |
| LFO | Minor or major |
| FX | The place: STRADA (a slap off the walls), CORTILE (a courtyard), MARE (a long echo over the water), GRAMMOFONO (an old 78 record) |
| ARP | GIRO (the band's own chords) or A MANO (your left hand plays the chords) |
| ENV | HOLD: in A MANO, the chord stays when you let go |
| PLAY | The band starts or stops |
| REC | FINALE |
| SCL | PAZZIATA |
| PRESETS | Fourteen scenes, then USER 1 to 4 |
| SAVE | Store the scene in a USER slot |

MIDI: notes, the pitch wheel, CC 1 vibrato, CC 64 hold, CC 7 volume, program change for the scene. MIDI clock and
start/stop drive the band.

The fourteen scenes: TARANTELLA, SERENATA, TAMMURRIATA, GRAMMOFONO, BANDA, PIANINO, NEOMELODICO, POSTEGGIA,
PULCINELLA, MARECHIARO, SAN GENNARO, PIEDIGROTTA, and two songs:

- **O' SOLE**: the chords of "'O sole mio", verse and refrain, sixteen bars. A singing voice, a guitar and a second
  mandolin, by the sea.
- **'E CAFE'**: the chords of "'A tazza 'e cafè" in minor, as Roberto Murolo sang it with his guitar, on an old
  record.

In these two the band follows the song's chords, not the style's. Press a key under middle C to pick the key you
sing in, then play or sing the tune over them.

## The screen

When it starts, the name falls onto yellow and blue majolica tiles, one syllable on each beat of a tarantella:
Paz-zia-te Paz-zià, Paz-zia-ta-TÀ. On the last one the tiles turn red and confetti fly. Then the band plays four
bars, and its own finale. Any key or button skips it.

Then the panel. At the top, a painted gulf with a volcano. Its windows glow under your notes, the volcano smokes on
the drum, and the light glints on the sea with the guitar. PAZZIATA lets off fireworks. FINALE stamps the word
PAZZIATATÀ over the painting.

## How it was made

The painting was made with ChatGPT's image generator (`art/gulf_source.png`). `art/make_art.py` brings it down to
360 x 240 in 16 colours and sets the title in Phosphate (from macOS) as two lines, each cut into its syllables, all
into `pazziate_art.h`.

The strings (mandolin, piano, guitar, second mandolin, double bass) are plucked for real: a delay line for each
string (Karplus-Strong). The voice, the accordion, the clarinet, the violin, the brass and all the percussion are
synthesized. Nothing is sampled.

On the chip it takes 11% to 39% of the 240 MHz across the scenes, measured with `-DPAZZ_PROFILE` in
`module.cfg`'s cflags (it prints render's share on the screen).

## Install it on an FM-1

It is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the FM-1
first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `pazziate.dock` from [the latest release](https://github.com/Santein/fm1-pazziate/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `pazziate.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy pazziate.dock`.
3. Hold HOME on the FM-1 and pick PAZZIATE PAZZIA.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=pazziate) (Chrome or Edge, nothing to install): pick it and
press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> pazziate.dock
```

The picture and the title: `python3 art/make_art.py` writes `pazziate_art.h` (only needed when they change).

This repository is also `instruments/pazziate/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh pazziate` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
