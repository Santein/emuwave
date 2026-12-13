# GET IN THE ROBOT, SHINJI

**▶ [Try it now in Emuwave](https://santein.github.io/emuwave/?play=getintherobot)**, in your browser, no FM-1 needed · **⬇ [Download for your FM-1](https://github.com/Santein/fm1-getintherobot/releases/latest)**

<img src="screen_getintherobot.png" width="480" alt="GET IN THE ROBOT, SHINJI on the FM-1's screen">

A giant-robot synthesizer for the FM-1 (an fm1-dock module, GET IN THE ROBOT in the module list), made for Emuwave.
It isn't really about the robot. It's about getting a scared kid into the cockpit, so one dial runs it all: **SYNC**,
how in tune the pilot is with the machine.

- **0-30, hesitant**: the robot barely answers. You hear the pilot's own sound, alone and slow: a **CELLO**, a
  **PIANO** or a **MUSIC BOX** (PILOT). Some keys misfire, and instead of a note the servos stall
- **30-70, synced**: it comes alive. Two saws through a filter with a brass bite on every attack (BRASS), a servo
  whine spinning up under each note (SERVO), hydraulics hissing when you let go (HYDRAULIC), a march
- **70-100, berserk**: it gets away from you. Overdrive (DRIVE), a roar of noise in every voice (ROAR), a screaming
  oscillator hard-synced to the note (SCREAM), notes that land past their pitch and swing back (OVERSHOOT) and
  keep going after you let go. Aftertouch screams harder
- **The SFX board** (ARP): the keys become nine sounds, three keys each (low, middle, high), left to right: **BOARD**
  (the capsule slides in, locks, fluid fills the cockpit, contact), **POWER** (a sweep up, then the restraints let
  go), **SIREN**, **BEEPS** (the command room), **STEP** (a footstep that shakes the building), **SHIELD** (a glassy
  ring-modulated chord), **SERVO**, **ROAR**, **LAUNCH** (the catapult). SCL plays BOARD from anywhere
- **The beat** (PLAY): AUTO follows the sync, from a heartbeat (lub-dub) to a march with snare rolls, a stomp of
  footsteps and the berserk pound; or pick one. **BATTERY** (1, 3 or 5 minutes) starts a countdown while the beat
  runs: the clock ticks on every beat, then every 8th, then every 16th, and at zero the machine winds down, pitch
  and all, and dies. PLAY recharges it
- **The hangar**: SPACE is a COCKPIT, the HANGAR or the CITY (a long dark echo)

| Button | Page | KNOB1 | KNOB2 | KNOB3 | KNOB4 |
| --- | --- | --- | --- | --- | --- |
| EDIT | SYNC | SYNC | TONE | PILOT | RESO |
| GLO | MACHINE | BRASS | SERVO | HYDRAULIC | DETUNE |
| ENV | MOTION | ATTACK | RELEASE | VIBRATO | GLIDE (0 = poly) |
| LFO | BERSERK | DRIVE | ROAR | SCREAM | OVERSHOOT |
| FX | HANGAR | SPACE | MIX | SFX | VOLUME |
| SEQ | BEAT | BEAT | TEMPO | LEVEL | BATTERY |

SELECT turns SYNC and ALGORITHM turns TONE from any page. PLAY runs the beat, REC holds the notes, ARP switches the
keys between the synth and the SFX board, SCL gets in. MIDI: notes, the pitch wheel, aftertouch, CC 1 (more sync),
CC 74 tone, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound; start, stop and the clock run the beat.

Twelve presets: **GET IN** (the namesake, half in sync), I CAN'T (8%, a heartbeat), CONTACT (a piano finding its
feet), MARCH ON, HANGAR BAY (all servos and hydraulics), MUSIC BOX, FULL SYNC, BERSERK, LAST MINUTE (a one-minute
battery), SHIELD WALL, ALONE (0%: nearly every key misfires), CITY ALERT (a three-minute battery). Then USER 1-4:
SAVE stores the sound there.

## The look

A cockpit display: the sync ratio in big digits, a ring of forty segments filling with it (amber, green, red), the
power bar, and a heartbeat trace that races as the sync climbs and fibrillates when it goes berserk. Behind it a
hexagon grid that lights up cyan for SHIELD. Hazard stripes run along the edges on SIREN and when the battery is low.
Past 70 the picture goes red and starts to glitch, BERSERK flashing over it. A misfire glitches it too. A STEP or the
stomp's footsteps shake it, BOARD fills it with fluid, POWER sweeps the ring round, SERVO turns it, LAUNCH streaks past.
When the battery dies: NO POWER, a flat red line.

**The opening** (about 6 s; any key, button or knob skips it): hazard stripes slide in, the capsule slides home and
locks, amber fluid rises up the screen, bubbling. Contact: the ring fills and the sync counts up to 100. Then the
cockpit computer reads the name out, a letter at a time: each one spins as green digits, then locks with a tick and
comes in on every other line, a block cursor running ahead. **GET IN**, **THE ROBOT,** and **SHINJI**, big and
orange, whose last letter locks on a footstep and a brass chord: a flash, and the screen shakes.

## Install it on an FM-1

GET IN THE ROBOT is an [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module: fm1-dock 1.1 or later has to be
on the FM-1 first ([install it from its page](https://joakimeriksson.github.io/fm1-dock/#install), Chrome or Edge).

1. Download `getintherobot.dock` from [the latest release](https://github.com/Santein/fm1-getintherobot/releases/latest).
2. On [fm1-dock's page](https://joakimeriksson.github.io/fm1-dock/#console), connect the FM-1 over USB and drop
   `getintherobot.dock` on the console's **Deploy a module**. Or from an fm1-dock checkout: `python3 tools/dock.py deploy getintherobot.dock`.
3. Hold HOME on the FM-1 and pick GET IN THE ROBOT.

So far it has been played in the emulator only (fm1-emu, the FM-1's own firmware on an emulated chip), not yet on a
real FM-1 or an SMK-37. If you run it on one, please say how it went in an issue here.

## Try it without an FM-1

In [Emuwave](https://santein.github.io/emuwave/?play=getintherobot) (Chrome or Edge, nothing to install): pick GET IN
THE ROBOT, SHINJI and press POWER.

## Build

With JieLi's toolchain (fm1-dock's `tools/get_toolchain.sh`; Docker on a Mac) and a checkout of fm1-dock:

```bash
./build.sh ~/src/fm1-dock      # -> getintherobot.dock
```

The lettering: `python3 art/make_art.py` turns Futura Condensed ExtraBold into `getintherobot_art.h` (only when it
changes). Everything else is drawn in code.

This repository is also `instruments/getintherobot/` in [Emuwave](https://github.com/Santein/emuwave), where
`tools/build_instrument.sh getintherobot` builds it and `python3 tools/build_carts.py` puts it in the app.

## Licence

GPL-3.0-only ([LICENSE](LICENSE)). Made by [Santein](https://github.com/Santein) for Emuwave, on Joakim Eriksson's
fm1-dock. The name is a line that became a meme; nothing from any show or its music is in it. The sounds, beats and
pictures are its own.
