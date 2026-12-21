# Continue?

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=continue)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-continue/releases/latest)**

https://github.com/user-attachments/assets/ee3dee9c-5ab8-49bb-ac9f-214110663cca

<img src="screen_continue.png" width="480" alt="Continue? on the FM-1's screen: a pixel-art level whose bricks are the notes of a loop, with a knight, a cat and a robot running over them and a mole under the ground; the world, the tempo and the loop's eight beats on top, the four channels and the knobs below">

A chiptune instrument for your FM-1 (an fm1-dock module), made for Emuwave: the four channels of an old games
console, played live, looped and recorded, with a game inside it when you want one.

## Play it

1. **Play the keys.** They sound at once. Chords sound as chords, or as the old consoles' fast arpeggios when you
   press **ARP**.
2. **Pick a channel with SELECT.** Each channel is a hero on the screen, and **ALGORITHM** picks one of its four sounds.
3. **Press PLAY.** The loop is two bars long. Each world starts with a short song of its own, so you hear right away
   what it sounds like.
4. **Press REC and play.** Every note you play goes into the loop and stays there as a block, and the heroes jump on
   it each time round. Hold a key for a longer note. While the drums are empty, a beat clicks to keep you in time.
   **FX** undoes the last take, and pressing it again brings the take back.
5. **Change world with PRESETS.** A world has its own sound and its own song.

**EDIT** clears the channel you are on, and pressing it twice clears the whole world. FX brings that back too.

## The four channels

| Hero | Channel |
| --- | --- |
| KNIGHT | A pulse wave: the lead |
| CAT | A second pulse wave: chords, a second line |
| MOLE | A stepped 4-bit triangle, two octaves down: the bass |
| ROBOT | The noise and a drum. C kick, C# big kick, D snare, D# clap, E hat, F open hat, F# metal, G G# A toms, A# zap, B crash |

## The eight worlds

Each world has its own four sounds for each channel, its own drum kits, tempo, echo, glide and swing, a picture,
and a song to start from. Your knob settings and your recordings are kept for each world.

| World | Sounds and feel |
| --- | --- |
| 1-1 FIELDS | LEAD, COIN, BRASS, LASER; the round bass; 138 BPM, dry and bouncy |
| 1-2 CAVE | PLUCK, GHOST, BELL, BUZZ; a bouncing bass; dusty drums; 112 BPM with an echo |
| 1-3 CASTLE | BRASS, BUZZ, ORGAN, LASER; a growling saw bass; huge drums; 150 BPM, driving |
| 1-4 SPACE | WOBBLE, BELL, GHOST, LASER; a sub bass; crunchy drums; 100 BPM, a long echo and glide |
| 2-1 WATER | FLUTE, GHOST, BELL, PLUCK; slow attacks and vibrato; 96 BPM with swing |
| 2-2 SKY | LEAD, COIN, ORGAN, FLUTE; a hopping bass; tiny drums; 160 BPM, bright |
| 2-3 ICE | BELL, PLUCK, GHOST, COIN; clock-like drums; 120 BPM, thin and glassy, with an echo |
| 2-4 DESERT | BUZZ, BRASS, LEAD, WOBBLE; a saw bass; 104 BPM with swing and glide |

## The knobs

| Knob | What it does |
| --- | --- |
| KNOB1 **WIDTH** | The pulse's width: thin and nasal to the left, hollow and round to the right (the middle is the sound's own) |
| KNOB2 **ECHO** | An echo three sixteenths late, as the old game composers made it with a second channel |
| KNOB3 **GLIDE** | Notes slide into each other |
| KNOB4 **TEMPO** | 60 to 220 beats a minute |

## The game

Press **SEQ** to turn it on. Bugs come to eat your blocks. The first bite moves a note to a near one your song
already uses, and the second bite eats it. Press any key as the heroes reach a bug, or play its note (its keys
blink), and you squash it. If the level is eaten, **CONTINUE?** counts down from nine, and any key brings the whole
song back at once. Your song is never lost: when the game ends or you turn it off, every block comes back.

## All the controls

| Control | What it does |
| --- | --- |
| SELECT, ALGORITHM | The channel, and its sound |
| PRESETS | The world. While the loop plays, it changes at the end of the lap |
| PLAY | Start and stop the loop |
| REC | Record into the loop. Pressed while stopped, it starts the loop too |
| ARP | Chords as fast arpeggios |
| SCL | The world upside down: the tune is inverted, staying in its own key |
| GLO | The STAR: double time for four bars |
| SEQ | The game, on or off |
| EDIT | Clear this channel (twice: the whole world) |
| FX | Undo the last take or clear (again: redo) |
| OCT- / OCT+ | The keys' octave |
| SAVE | All eight worlds, their songs and settings, into the cartridge |

MIDI: notes play the channel you are on, and channel 10 plays the ROBOT's drums (recorded too, with REC). The pitch
wheel, CC 1 vibrato, CC 7 volume, CC 64 sustain, program change 0 to 7 for the world. MIDI clock, start, continue and
stop drive the loop.

## Install it on an FM-1

It is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be on the FM-1
first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `continue.dock` from [the latest release](https://github.com/Santein/fm1-continue/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `continue.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy continue.dock`.
3. Hold HOME on the FM-1 and pick CONTINUE?.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=continue) (Chrome or Edge, nothing to install): pick it and
press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> continue.dock
```

This repository is also `instruments/continue/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh continue` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock. The characters, pictures and tunes are original.
