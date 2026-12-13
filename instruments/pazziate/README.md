# PAZZIATE PAZZIÀ

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=pazziate)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-pazziate/releases/latest)**

<img src="screen_pazziate.png" width="480" alt="PAZZIATE PAZZIÀ on the FM-1's screen: the Gulf of Naples and Vesuvius under the title, the tarantella's step and the VOCE page">

A machine for Neapolitan music on the FM-1 (an fm1-dock module), made for Emuwave. *Pazzià*, in Neapolitan, is to play
and to fool about: the left hand holds the chord, the right hand sings, and the band plays Naples under it. The
patterns, the presets and the sounds are its own; the intro plays its own tarantella.

- **LA VOCE**, what the keys play, eight voices. VOCE: the MANDOLINO (courses of two strings a little apart, plucked),
  the CHITARRA (nylon, darker, ringing longer), the PIANINO (the street's barrel piano: two strings out of tune with
  each other, hammered), the FISARMONICA (three reeds, one sharp and one flat: the musette) or the VIOLINO (two saws
  and a late vibrato). The strings are plucked for real: a delay line a string (Karplus-Strong), so a note struck
  again rings on from where it was. TREMOLO: the pick going down and up 6 to 16 times a second while you hold the
  key (on the accordion the bellows shake, on the violin the bow trembles). CORDE: how far apart the strings, or the
  reeds, are tuned. BRILLO: the pick's brightness and the strings' (ALGORITHM sweeps it)
- **IL SUONO**: ATTACCO and RILASCIO (how long a string rings once you let go), VIBRATO, and the **SPLIT**: the keys
  under it hold the chord for the band and do not sing (C4 in every preset; OFF: every key sings and the band hears
  all of them). One key under the split plays a chord: ARP picks it (MAGG, MIN, SETT, MIN6, DIM; OFF is MAGG); two or
  more keys are the chord as you hold it
- **LA CHITARRA** (LFO page): six plucked strings that strum the chord laid as a guitar would, the root low. MANO:
  STILE (the style's own pattern), BATTUTO (strummed down and up), ARPEGGIO (the thumb on the bass, the fingers up the
  strings), LUNGO (a long strum a bar). TONO, and STOPPATO, how soon the hand chokes the strings
- **IL BASSO** (ENV page): a saw and a square through their own filter, a tuba when TONO is low, a double bass when
  high, under the lowest key. LINEA: STILE (the style's), OOM-PA (the root and the fifth below), CAMMINA (walking up
  the chord and down), OTTAVE, PEDALE. It hears a minor chord and takes its third
- **IL RITMO** (SEQ page; PLAY starts it, SELECT turns the STILE): TARANTELLA (in 12/8: the jingles on every eighth,
  the castanets between), TAMMURRIATA (the tammorra's turn, the castanets' trill, the putipù grunting), CANZONE (the
  habanera of the old songs), SERENATA (under a window, hardly anything), VALZER and NEOMELODICO (the drum machine,
  the tammorra's jingles in sixteenths over it). The percussion of the street, all of it made, none sampled: the
  tammorra (its dum, its slap at the rim and its jingles, four pairs of tin discs), the castanets (nacchere), the
  triccheballacche's wooden hammers, the putipù (a friction drum's grunt that slides) and the scetavajasse (a bow of
  notches drawn over a stick). TAMBURI is their level, PAZZIA the madness: more putipù, rolls, scetavajasse
- **PAZZIATA** (SCL): the castanets roll, the jingles shake, the putipù grunts and the voice runs up two octaves of
  the scale (the harmonic minor over a minor chord), the top note held; on the screen, fireworks over the bay
- **EFFETTI**: SALA (a hall), ECO (in two eighths, or a dotted one), 78 GIRI (a gramophone: mono, its narrow band,
  its crackle) and CALORE (the mix darker and pushed into a valve)
- **The screen**: the stars come out over the dark, the tammorra shakes, the castanets roll and "Pazziate Pazzià"
  comes in gold; then the Gulf of Naples fades in under it and the machine plays its tarantella on a mandolin, the
  last note in tremolo (any key skips it). Then the painting over the panel: the windows and the boats' lanterns glow
  under the notes, the bougainvillea pulses on the tammorra, Vesuvius smokes on every dum, the light glints on the
  sea with the guitar, and PAZZIATA lets the fireworks off. The bar is the tammorra's jingles, the step that sounds
  lit white

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | LA VOCE | VOCE | TREMOLO | CORDE | BRILLO |
| GLO | IL SUONO | ATTACCO | RILASCIO | VIBRATO | SPLIT |
| ENV | IL BASSO | VOLUME (0 = off) | LINEA | TONO | DURATA |
| LFO | LA CHITARRA | VOLUME (0 = off) | MANO | TONO | STOPPATO |
| FX | EFFETTI | SALA | ECO | 78 GIRI | CALORE |
| SEQ | IL RITMO | TEMPO | STILE | TAMBURI | PAZZIA |

PLAY runs the percussion, REC is HOLD (the chord stays when you let go), ARP the chord, SCL the PAZZIATA, SELECT the
STILE, ALGORITHM the BRILLO.

Twelve sounds on PRESETS: TARANTELLA, SERENATA (the mandolin in tremolo, the guitar in arpeggio), TAMMURRIATA (the
accordion), MARECHIARO (the habanera), PIEDIGROTTA (the barrel piano), VICOLO (an accordion waltz), GRAMMOFONO (a
violin on a 78), NEOMELODICO, PULCINELLA (all the madness), POSILLIPO (a guitar alone), SAN GENNARO (the feast),
MERGELLINA (a mandolin waltz); then USER 1-4 (SAVE stores the sound there). MIDI: CC 1 vibrato, CC 74 brillo, CC 64
hold, CC 7 volume, PC the sound; MIDI clock and start/stop run the beat (in 12/8 a beat is a dotted quarter).

The picture was made with ChatGPT's image generator (`art/naples_source.png`); `art/make_art.py` brings it down to
360 x 240 in 16 colours, marks its magentas and its golds, the sea and the crater, and sets the titles (Snell
Roundhand, Bodoni and Copperplate, from macOS) as 16-level masks, all into `pazziate_art.h` (about 48 KB of the
module's flash).

On the chip it takes 21-34% of the 240 MHz across the twelve sounds (40% at most, with the intro), measured with
`-DPAZZ_PROFILE` in module.cfg's cflags, which prints render's share on the screen.

## Install it on an FM-1

PAZZIATE PAZZIÀ is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on
the FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `pazziate.dock` from [the latest release](https://github.com/Santein/fm1-pazziate/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `pazziate.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy pazziate.dock`.
3. Hold HOME on the FM-1 and pick PAZZIATE PAZZIA.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=pazziate) (Chrome or Edge, nothing to install): pick PAZZIATE PAZZIÀ and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> pazziate.dock
```

The picture: `python3 art/make_art.py` turns `art/`'s painting into `pazziate_art.h` (only when it changes).

This repository is also `instruments/pazziate/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh pazziate` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
