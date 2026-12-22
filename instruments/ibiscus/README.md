# IBISCUS

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=ibiscus)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-ibiscus/releases/latest)**

https://github.com/user-attachments/assets/430904b4-9c19-44a1-929c-f253e26ddd60

A chord instrument for the FM-1 (an fm1-dock module), made for Emuwave, after the way the Orchid by Telepathic
Instruments plays: one hand holds a chord button, the other plays one key. An homage, written from scratch from what
the Orchid's public guides say it does; not made by, or connected with, Telepathic Instruments.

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
  you like under a held key), LATCH (a tap keeps the button down: for one hand, or a mouse)
- **B MODE**: CHORD (the root, under chords), UNISON (under single notes too), SINGLE (single notes play only the
  bass), SOLO (the bass alone)

| Button | A tap | Held |
| --- | --- | --- |
| OCT- | LOOP: count-in and record, close, overdub on / off | undo the last layer |
| HOME | the loop plays / stops | (1.5 s: fm1-dock's list) |
| OCT+ | the BEAT on / off | the chord buttons play drums, and back |
| SAVE | the sound, into a USER slot | the loop |

PRESETS picks the sound: twenty-four, from three engines (analog, a reed piano, FM), then USER 1-8. Each brings its own
effects (a drive, a chorus, flanger, phaser or tremolo, an echo in time, a room) and, some, its own PERFORM.

**The looper** records notes, not sound: change the sound, the tempo or the volumes and the loop follows. A thousand
notes, up to 32 bars.

**MIDI in**: notes play as the keys do; channel 10 the drums; the pitch wheel, CC 1 (vibrato), 7, 64 (sustain), program
change; start, stop and clock. **MIDI out**: what is performed on channel 1, the bass on 2, the drums on 4.

**The screen** shows what the panel cannot: the chord, its notes and where they sit from C1 to C8 (the bass in red),
what each chord button is, with the button's and the key's own names, and what the four knobs do on this page. The
hibiscus opens a petal for each note of the chord.

In Emuwave's web app the computer's 1-4 and 5-8 are the chord buttons, 9 the pages, 0 KEY mode, Z the loop, X the beat,
Space the loop's play / stop; an MPK mini's eight pads are the chord buttons too, the types on the upper row.

## Install it on an FM-1

With [fm1-dock](https://github.com/joakimeriksson/fm1-dock) on the FM-1, add `ibiscus.dock` from fm1-dock's page, or
`python3 tools/dock.py deploy ibiscus.dock`.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a real
FM-1. If you run it on one, please say how it went in an issue here.

## Build

`./build.sh PATH/TO/fm1-dock` (JieLi's toolchain; on a Mac, Docker running). `art/make_font.py` draws the screen's
small print. In fm1-emu's strict mode the worst block measured was 46.7 % of the chip
(HARP over a beat and the bass).

GPL-3.0-only.
