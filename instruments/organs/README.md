# ORGANS IMPLANT

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=organs)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-organs/releases/latest)**

https://github.com/user-attachments/assets/88e4b685-0d3e-4230-ae46-d6837d681335

Ten organs for the FM-1 (an fm1-dock module), made for Emuwave, each one transplanted into an organ of the body.
Every preset is a different organ, and the screen is its anatomical plate, alive while you play.

| # | Preset | The organ inside | Why there |
| --- | --- | --- | --- |
| 1 | **HEART** | a tonewheel drawbar organ: the key click, the percussion, the turning speaker | its motor never stops, like a beat; the speaker slow and fast is the heart at rest and after a run |
| 2 | **LARYNX** | the bright Italian combo organ of "Walk of Life" | that riff is an organ imitating an accordion, the voice of a street singer: reeds that vibrate are vocal cords |
| 3 | **LUNGS** | a cathedral's pipe organ: the principal chorus, each pipe's chiff, the wind | a pipe organ is only air, and its pipes branch like bronchi; the reverb is the chest |
| 4 | **DIAPHRAGM** | a harmonium: free reeds, bellows pumped by feet | the bellows push and pull, never quite even, as breathing does |
| 5 | **EAR** | a chapel's small organ: stopped flutes, close and sweet | a sound to listen to from near; the cochlea is a spiral of tiny pipes |
| 6 | **EYE** | a theatre organ: the tibia and its deep tremulant | it played for the pictures, in the silent cinemas; the tremulant flickers like the projector |
| 7 | **NOSE** | a sixties combo organ, thin and nasal | the most nasal organ there is, for the garage |
| 8 | **STOMACH** | a steam calliope: whistles, steam, a little out of tune | steam, gurgles and whistles off pitch sound like digestion; and it is the funfair's organ |
| 9 | **GUTS** | a seventies home organ and its rhythm box | its automatic rhythm runs by itself, as the gut's does (peristalsis) |
| 10 | **BRAIN** | a string machine | the organ turning into a synthesizer: the electric part that thinks |

**One engine for all ten.** Eight stops, from 16' to 1' (16', 8', 5 1/3', 4', 2 2/3', 2', 1 3/5', 1'), each 0 to 8
as drawbars are, every step 3 dB. Each stop is the organ's own pipe or wheel: a sine for the tonewheels, a principal
for the cathedral, a stopped flute for the chapel, a free reed for the harmonium, a square for the Italian combo, a
nasal one for the garage combo, the calliope's breathy whistle, a saw for the string machine. Whenever a stop moves
they are summed into band-limited wavetables (five bandwidths, so the high notes never alias), and every voice reads
one table: ten voices cost little.

- **CHIFF**: on pipes, the puff of air as a pipe speaks; on the wheels (HEART, GUTS), the key click
- **PERC**: the tonewheel percussion, a 2 2/3' that fades; as on the real thing, only on a fresh chord, not on legato
- **VIBRATO, RATE**: on the EYE they bring the theatre's tremulant with them (the level swings too)
- **ROTOR**: the turning speaker, the horn (with its Doppler) and the drum, each with its own inertia. **SEL** (or the
  mod wheel past half) switches slow and fast, and the horn takes about 1.5 s to get there, the drum 4 s
- **ENSEMBLE**: the string machine's three swinging delays; a little of it is the tonewheel's chorus
- **DRIVE**, **TONE**, **REVERB** and **SIZE** (from a room up to a cathedral), **WIND** (the air in the pipes, the
  steam in the whistles)
- **The rhythm box** (PLAY): ROCK, BOSSA, WALTZ, SWING, SLOW ROCK, MARCH, CHA-CHA, DISCO, with a seventies box's
  kick, snare, hat and clave. ARP picks the next one. It follows MIDI clock, start and stop
- **The swell pedal** on ALGORITHM (and CC 11)
- **SELECT transplants** the sound into another organ: the stops and the room stay, the pipe or wheel and the plate change
- On the STOMACH each whistle is a little out of tune and drifts; on the DIAPHRAGM the bellows breathe unevenly

**The screen**: each organ is an anatomical plate, painted with ChatGPT's image generator. The heart beats, slowly with
the speaker slow and racing with it fast; the larynx trembles with the sound; the lungs fill while you hold a chord and
empty when you let go; the diaphragm pumps with the bellows; rings of light run through the ear; the eye blinks behind
its curtains; the nose sniffs at each note; the stomach gurgles and steam comes out of its whistles; the guts squeeze
along to the rhythm box; sparks run across the brain. A new organ comes in as a transplant: small, then swelling into
place with a flash.

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | STOPS LOW | 16' | 8' | 5 1/3' | 4' |
| GLO | STOPS HIGH | 2 2/3' | 2' | 1 3/5' | 1' |
| ENV | VOICE | ATTACK | RELEASE | CHIFF | PERC |
| LFO | MOTION | VIBRATO | RATE | ROTOR | ENSEMBLE |
| FX | ROOM | REVERB | SIZE | DRIVE | TONE |
| SEQ | RHYTHM | RHYTHM | TEMPO | DRUMS | WIND |

PLAY runs the rhythm box, SEL turns the speaker slow / fast, REC holds the notes (HOLD), ARP the next rhythm, ALGORITHM
the swell, SELECT the transplant. PRESETS: the ten organs, then USER 1-4 (SAVE stores the sound there).
MIDI: notes, the pitch wheel, CC 1 the speaker fast, CC 7 volume, CC 11 the swell, CC 64 sustain, PC the sound; MIDI
start, stop and clock run the rhythm box.

On the chip: 40% of the FM-1's CPU at worst (eight-note chords with the rhythm box running, on all ten sounds),
measured in fm1-emu's realistic mode (`FM1_STRICT=1`); every chord of fm1-dock's level test comes out clean. The
stops are summed into tables only when one moves, so a voice is one table read; the room runs at half rate.

The plates were painted with ChatGPT's image generator (`art/<organ>_source.png`); `art/make_art.py` brings each
down to 176 x 176 in its own 16 colours as `organs_art.h`.

## Install it on an FM-1

ORGANS IMPLANT is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on
the FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `organs.dock` from [the latest release](https://github.com/Santein/fm1-organs/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `organs.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy organs.dock`.
3. Hold HOME on the FM-1 and pick ORGANS IMPLANT.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=organs) (Chrome or Edge, nothing to install): pick ORGANS IMPLANT
and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> organs.dock
```

The plates: `python3 art/make_art.py` turns `art/`'s paintings into `organs_art.h` (only when they change).

This repository is also `instruments/organs/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh organs` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock.
