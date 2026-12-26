# IBISCUS

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=ibiscus)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-ibiscus/releases/latest)**

https://github.com/user-attachments/assets/430904b4-9c19-44a1-929c-f253e26ddd60

A chord instrument for the FM-1 (an fm1-dock module), made for Emuwave, after the way the Orchid by Telepathic
Instruments plays: one hand holds a chord button, the other plays one key. An homage, written from scratch from what
the Orchid's public guides say it does; not made by, or connected with, Telepathic Instruments.

![IBISCUS' screen: Cmaj9, its notes, the chord buttons and the page's four knobs](screen_ibiscus.png)

[Your first minute](#your-first-minute) · [Playing](#playing) · [Chord recipes](#chord-recipes) · [The knobs](#the-knobs) ·
[The looper](#the-looper) · [Sounds, basses and beats](#sounds-basses-and-beats) · [MIDI](#midi) ·
[Install](#install-it-on-an-fm-1) · [Build](#build)

## Your first minute

[Open it in Emuwave](https://santein.github.io/emuwave/?play=ibiscus) in Chrome or Edge, press **POWER**, then:

| | On the FM-1 | On the computer keyboard |
| --- | --- | --- |
| **1. One big chord** | hold MAJ (key A), maj7 (G#) and 9 (A#), press any key from C up | hold `3` `7` `8`, press a note key |
| **2. A whole progression, no theory** | tap SCL (KEY mode), play the white keys from C up, one at a time | tap `0`, then the same |
| **3. Set it moving** | turn KNOB1 (PERFORM) while you hold a chord | drag KNOB1 |
| **4. Add the band** | tap OCT+ for the beat; KNOB4 picks the bass | tap `X` |
| **5. Keep it** | tap OCT-, play two bars after the count-in: the loop closes by itself | tap `Z`, play |

The computer's note keys are `A W S E D F T G Y H U J K O L P`. If a keyboard misses notes when you hold several
keys, set STYLE (page 4, KNOB1) to LATCH: a tap keeps a chord button down.

## Playing

The lowest seven keys are the chord pads, under the left hand as on the Orchid; the right hand plays the root on the
other twenty:

| F# | G# | A# | |
| --- | --- | --- | --- |
| **m7** | **maj7** | **9** | |

| F | G | A | B |
| --- | --- | --- | --- |
| **DIM** | **MIN** | **MAJ** | **SUS** |

The two rows of four buttons at the panel's right are the same chord buttons, and have the 6 as well; pads and buttons
work together. A chord sounds the same from any octave, so the pads take nothing from it. To have those seven keys play
notes, turn PADS off (page 5, KNOB4).

| ENV | LFO | EDIT | GLO |
| --- | --- | --- | --- |
| **DIM** | **MIN** | **MAJ** | **SUS** |

| ARP | SEQ | PLAY | REC |
| --- | --- | --- | --- |
| **6** | **m7** | **maj7** | **9** |

- **Hold a type, press a key**: the key is the root. MAJ + C is C major. Add as many of 6, m7, maj7 and 9 as you like:
  MAJ + maj7 + 9 + C is Cmaj9. A key alone is a single note
- **Two types pressed together** make a secret chord: DIM+MAJ augmented, MIN+SUS sus2, MAJ+SUS the bare fifth,
  DIM+MIN fourths, MIN+MAJ 7#9. Pressed one after the other, the last one wins
- **KEY mode** (SCL): every key plays the chord that belongs to the key; the lower row adds notes of the scale, a type
  button overrides it. SCL held + a key sets the key (with MIN held, minor)
- **VOICING** (ALGORITHM): a window an octave wide that moves along the keyboard. Every note of the chord sits inside
  it, so turning it carries the lowest note over the top, one at a time, also under a held chord; and chords played one
  after the other stay close by themselves. SELECT does the same for the bass

The lights: the key you hold is lit, and the other notes of the chord glow, in every octave: play them yourself and you
have learnt the chord. With KEY mode on and nothing held, the notes of the scale glow.

## Chord recipes

Hold the buttons, press the root. The order of the added notes doesn't matter.

| Chord | Hold | | Chord | Hold |
| --- | --- | --- | --- | --- |
| major 7 | MAJ + maj7 | | half diminished | DIM + m7 |
| dominant 7 | MAJ + m7 | | diminished 7 | DIM + 6 |
| dominant 9 | MAJ + m7 + 9 | | minor, major 7 | MIN + maj7 |
| 6/9 | MAJ + 6 + 9 | | 7sus4 | SUS + m7 |
| minor 7 | MIN + m7 | | 9sus4 | SUS + m7 + 9 |
| minor 9 | MIN + m7 + 9 | | 7#9 | MIN and MAJ together |

Three progressions to start from:

- **Jazz, II-V-I in C**: MIN + m7 + 9 on D, MAJ + m7 + 9 on G, MAJ + maj7 + 9 on C
- **Pop**: KEY mode in C, then C, G, A, F: it plays C, G, Am, F
- **Dreamy**: MAJ + maj7 on F, then on C, back and forth, with VELVET PAD

In KEY mode the scale decides which seventh fits, so m7 and maj7 give the same chord; a key outside the scale plays
the chord of the scale's note below it.

## The knobs

FX turns the pages:

| Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- |
| 1 | PERFORM | FX (all the effects) | KEY | BASS (its sound, or OFF) |
| 2 | RATE (of PERFORM) | BPM | BEAT | LOOP (1 to 16 bars, FREE) |
| 3 | TONE | the sound's motion | ECHO | REVERB |
| 4 | STYLE | B MODE (the bass' mode) | QUANT (quantize) | VOICING (close, open) |
| 5 | CHORDS (volume) | BASS | BEATS | PADS (KEYS: the lowest seven keys are the chord pads, or OFF) |

- **PERFORM**: STRUM, STRUM2 (two octaves), SLOP (loose, never twice the same), ARP, ARP UD, ARP 2 (two octaves), HARP
  (four octaves), PAT 1 to 11 (rhythms that stay the same however many notes the chord has)
- **STYLE**: SIMPLE (the button first, then the key), ADV (also the other way round), FREE (change the chord as often as
  you like under a held key; it starts here), LATCH (a tap keeps the button down: for one hand, or a mouse)
- **RATE**: the speed of a strum, or the note length of an arpeggio or pattern (1/4 to 1/32, with triplets)
- **QUANT**: OFF, 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
- **B MODE**: CHORD (the root, under chords), UNISON (under single notes too), SINGLE (single notes play only the
  bass), SOLO (the bass alone)

| Button | A tap | Held |
| --- | --- | --- |
| OCT- | LOOP: count-in and record, close, overdub on / off | undo the last layer |
| HOME | the loop plays / stops | (1.5 s: fm1-dock's list) |
| OCT+ | the BEAT on / off | the chord buttons play drums, and back |
| SAVE | the sound, into a USER slot | the loop |

## The looper

It records notes, not sound: change the sound, the tempo or the volumes and the loop follows. A thousand notes, up to
32 bars.

1. Pick the length: page 2, KNOB4 (LOOP), 1 to 16 bars, or FREE (it starts on 2 bars)
2. Tap OCT-: a bar of count-in, then it records
3. It closes by itself at the end of its bars; on FREE, tap OCT- to close it, to the nearest bar
4. Tap OCT- to overdub on top, and again to stop overdubbing
5. Hold OCT- to undo the last layer; HOME stops the loop and plays it again
6. Hold SAVE to keep the loop when the FM-1 is switched off

## Sounds, basses and beats

PRESETS picks the sound: twenty-four, from three engines, then USER 1-8. Each brings its own effects (a drive, a
chorus, flanger, phaser or tremolo, an echo in time, a room) and, some, its own PERFORM.

| Engine | Sounds |
| --- | --- |
| **Analog** | LEMONGRASS, VELVET PAD, BRASS PETAL, SUNDAY PWM, MOTH STRINGS, POLLEN, TIDE POOL, NECTAR LEAD, CHAPEL, GARAGE ORGAN, BIG STRUM, FIREFLIES, DISCO STABS, UNDERTOW |
| **Reed piano** | OLD REED, HOT REED, SLOW SUNDAY, BOSSA REED |
| **FM** | DX PETAL, GREENHOUSE, MARIMBA, NYLON VINE, GLASS PAD, HARPA |

**Basses** (page 1, KNOB4): ROUND, FINGER, PICKED, BIG EIGHT, MEADOW, FIFTHS, FM KNOCK, FUZZ, ACID, REESE, REED LOW, PEDAL, or OFF.

**Beats** (page 2, KNOB3), each with its tempo: SLOW BLOOM (84), BOSSA (124), TRAP (70), LATIN (104), BIG HOUSE (122), DISCO (116), MOTORIK (144), PSYCH ROCK (108), BOOM BAP (90), TECHNO (130), HALF TIME (76), BREAKS (134), DUB (74), SHUFFLE (100), MACHINE POP (112), SOUL (96), BALLAD (66), ELECTRO (118), DEMBOW (94), RIM ONLY (80).

A tap on SAVE from a factory sound writes the first free USER slot; from a USER sound, it writes that one again.

## MIDI

| | |
| --- | --- |
| **In** | notes play as the keys do; channel 10 the drums; the pitch wheel, CC 1 (vibrato), 7 (volume), 64 (sustain), program change; start, stop and clock |
| **Out** | what is performed on channel 1, the bass on 2, the drums on 4 |

So IBISCUS can play other synths: one key in, a whole strummed or arpeggiated chord out.

## The screen

It shows what the panel cannot: the chord, its notes and where they sit from C1 to C8 (the bass in red),
what each chord button is, with the button's and the key's own names, and what the four knobs do on this page. The
hibiscus opens a petal for each note of the chord.

## In Emuwave's web app

| Computer key | What it does |
| --- | --- |
| `1` `2` `3` `4` | DIM, MIN, MAJ, SUS |
| `5` `6` `7` `8` | add 6, m7, maj7, 9 |
| `A W S E D F T G Y H U J K O L P` | the notes |
| `↑` `↓` / `←` `→` | VOICING / the bass' voicing |
| `,` `.` | the sound |
| `9` / `0` | the knobs' next page / KEY mode |
| `Z` / `Space` | the loop (hold: undo) / play and stop it |
| `X` | the beat (hold: the chord buttons play drums) |
| `Shift` + `Space` | save |

An MPK mini's eight pads are the chord buttons too, the types on the upper row.

## Install it on an FM-1

With [fm1-dock](https://github.com/joakimeriksson/fm1-dock) on the FM-1, add `ibiscus.dock` from fm1-dock's page, or
`python3 tools/dock.py deploy ibiscus.dock`.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a real
FM-1. If you run it on one, please say how it went in an issue here.

## Build

`./build.sh PATH/TO/fm1-dock` (JieLi's toolchain; on a Mac, Docker running). `art/make_font.py` draws the screen's
small print. In fm1-emu's strict mode the worst block measured was 46.7 % of the chip
(HARP over a beat and the bass).

## Versions

- **5** (26 December 2026): the beat waits for the first clock after a MIDI Start; SAVE goes on to the next USER
  slot after a restart too
- **4** (22 December 2026): the lowest seven keys are the chord pads, for the left hand; a new screen that shows the
  chord and its notes; a look-ahead limiter, softer voice stealing and drive. The first version released on its own

## Licence

GPL-3.0-only. The Orchid is Telepathic Instruments' own instrument and name.
