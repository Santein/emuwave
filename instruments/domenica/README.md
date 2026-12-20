<h1 align="center">DOMENICA SPORTIVA</h1>
<p align="center"><b>Two teams, two loops and 90 seconds of five-a-side football on the M-VAVE FM-1.</b></p>
<p align="center">
  <img src="https://img.shields.io/badge/Domenica_Sportiva-3.0-e6b866" alt="Domenica Sportiva 3.0">
  <a href="https://github.com/Santein/emuwave"><img src="https://img.shields.io/badge/Emuwave-FM--1-24618b" alt="Emuwave"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--only-14865e" alt="GPL-3.0-only"></a>
</p>
<p align="center">
  <a href="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/domenica.dock"><b>↓ Download the cartridge</b></a> ·
  <a href="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/domenica.wav"><b>Audio demo</b></a> ·
  <a href="#play-in-emuwave"><b>Play in Emuwave</b></a> ·
  <a href="README.it.md"><b>Guida italiana</b></a>
</p>
<p align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/kickoff.gif" width="420" alt="Domenica Sportiva running on the emulated FM-1 display"></p>

Sunday afternoon, live from **Diretta ’92**. Ten tabletop footballers slide across green felt. The ball rebounds off the boards and rattles the posts. Play a three-note run to start a passing move, then hit a high note twice to ask for a shot. The keeper still gets a say.

Made by [G33nn4ro](https://github.com/G33nn4ro) for the Advent calendar of [Santein’s Emuwave](https://github.com/Santein/emuwave). Each team has its own instrument and two-bar loop. Ten musical voices share the field with a stereo crowd and nine effects, from the click of plastic to the final whistle.

[Modes](#four-ways-to-play) · [Keyboard](#two-player-keyboard) · [Loops](#record-a-duet) · [Panel](#panel-guide) · [Sounds](#styles-instruments-and-scenes) · [MIDI](#midi) · [Build](#build-and-test)

## Play in Emuwave

The compiled module is included. To run it in a fresh local copy of [Emuwave](https://github.com/Santein/emuwave), start in an empty directory with Git and Python 3 installed. These commands use the Emuwave revision tested with the cartridge and add the two-player keyboard layout.

```sh
git clone https://github.com/Santein/emuwave.git
cd emuwave
git checkout 1d82e980fd161cf2b6da3c48de0467b42aa7f93f
git submodule update --init vendor/fm1-dock
git clone https://github.com/G33nn4ro/fm1-domenica-sportiva.git instruments/domenica
git apply instruments/domenica/keyboard.patch
python3 tools/build_carts.py
python3 -m http.server 8765 --bind 127.0.0.1 --directory app
```

Open [Domenica Sportiva on localhost](http://127.0.0.1:8765/?play=domenica) in Chrome or Edge and press **POWER**. The module and save bank use the original ID `domenica`. The firmware lists it as **DOMENICA**.

**First possession.** Start in Flow. On the left half, play **Q → E → T** quickly, then double-tap **C**. Try the same phrase on the right with **Y → I → P** and **M**. Watch how the two formations respond. A full match takes 90 seconds, with each second counting as a minute on the scoreboard.

## Four ways to play

Hold **HOME** and turn **SELECT**, or hold **7** and press **← / →** on the computer. You can change modes during a match.

<table>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/match.png" width="240" alt="Match · Power shot"><br><b>Match · Power shot</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/live.png" width="240" alt="Live · Short pass"><br><b>Live · Short pass</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/flow.png" width="240" alt="Flow · Shield"><br><b>Flow · Shield</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/studio.png" width="240" alt="Studio · Bar two"><br><b>Studio · Bar two</b></td>
</tr>
</table>

| Mode | What happens when you play |
|---|---|
| **Match** | Control the players directly. Hear the ball, the crowd and the referee. The musical parts stay muted. |
| **Live** | Each side key plays a note and issues a football command. Play several keys together for chords. |
| **Flow** | Both teams interpret musical phrases. This is the starting mode for a new project. |
| **Studio** | Freeze the match clock and play two tracks. The players move in time, the scoreboard shows tempo and bars, and the center key accents both parts. |

### How Flow reads a phrase

| Gesture | Team response |
|---|---|
| Low, middle or high notes | Build from the back, pass or attack. |
| Short tap or held low/middle note | Exchange a quick pass or shield the ball. |
| Chord | Push the formation forward. |
| Three different notes in quick succession | Start a passing triangle. |
| Crescendo | Press the opposition. |
| Velocity 114 or higher, or a double tap in the high register | Request a power shot. |
| Rest | Drop back into shape. |

## Two-player keyboard

In **Match** and **Live**, each player gets 13 keys from C to C. Home takes the left half and Away the right. The first touch starts play. Press the center key or **Enter** for a kickoff.

| Key on each half | Home | Away | Action |
|---|---|---|---|
| 1 | **Q** | **Y** | Goalkeeper |
| 2 | **W** | **U** | Upper defender |
| 3 | **E** | **I** | Lower defender |
| 4 | **R** | **O** | Upper forward |
| 5 | **T** | **P** | Lower forward |
| 6 | **A** | **H** | Short pass |
| 7 | **S** | **J** | Long pass |
| 8 | **D** | **K** | Low shot |
| 9 | **F** | **L** | Power shot |
| 10 | **G** | **V** | Intercept |
| 11 | **Z** | **B** | Save with the keeper |
| 12 | **X** | **N** | Push forward |
| 13 | **C** | **M** | Retreat |

A tap flicks a player toward the ball. Passes, shots and interceptions use the nearest piece and require contact. Velocity controls the force. The keeper stays in the goal area. **Push forward** and **Retreat** move the formation.

## Record a duet

<table>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/loop.png" width="240" alt="Home · First take"><br><b>Home · First take</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/duo.png" width="240" alt="Away · Second part"><br><b>Away · Second part</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/save.png" width="240" alt="Project saved"><br><b>Project saved</b></td>
</tr>
</table>

1. Switch to **Studio**. Tap **EDIT** until Home is highlighted in gold. Choose Trumpet with **ALGORITHM**.
2. Press **REC** and play the left half. The first note starts recording. Follow the red bar for eight beats or press **REC** early to leave the remaining beats empty.
3. Choose Away with **EDIT**. Pick Electric Piano and press **REC**. Play the right half over the repeating trumpet line.
4. Open **SEQ**. Turn K3 or K4 down to zero to mute one loop. Use K1 for swing and K2 to quantize the next take.
5. Press **SAVE** to finish recording and store both tracks, instruments, kits, mix, mode and game controls. Every new session starts with a fresh score.

Each track holds up to **192 notes**, including individual chord voices. Recorded notes retain their pitch, instrument, velocity and duration. Live changes to the mix and effects affect playback. Loop playback animates the pieces without issuing match commands.

**Replacing a take.** The first recorded note replaces the selected track. **Both** arms both tracks. **SEQ + REC** clears the selected tracks. In Match, switch to another mode to hear what you recorded.

## Panel guide

| Control | Computer | Action |
|---|---|---|
| SELECT | ← / → | Choose a playing style. |
| ALGORITHM | ↓ / ↑ | Change the selected team's instrument. With Both selected, assign it to both teams. |
| PRESETS | Comma / period | Load a scene with instruments, style, tempo, ambience and effects. |
| PLAY | Space | Start, pause or begin a new match after full time. |
| REC | Shift + Space | Arm a take or finish early. |
| EDIT | 5 | Cycle Home, Away and Both. |
| HOME | 7 | Return to the pitch. Hold alone for 1.5 seconds to open the firmware picker. |
| HOME + SELECT | 7 + ← / → | Switch modes. |
| HOME + REC | 7 + Shift + Space | Reset the match and keep both loops. |
| HOME + ARP / SCL | 7 + 9 / 7 + 2 | Play the TV sting or blow the whistle. |
| SAVE | 8 | Store the project. |
| ARP | 9 | Toggle the ascending arpeggio. Switch it off to resume the selected style. |
| SCL | 2 | Cycle Chromatic, Major, Minor, Pentatonic and Dorian. |
| OCT− / OCT+ | − / + | Transpose in octave steps up to two octaves either way. |
| MASTER | Panel | Set overall output level. |

### Four knobs on each page

| Page | Computer | K1 | K2 | K3 | K4 |
|---|---|---|---|---|---|
| HOME | 7 | Tempo 40–200 BPM | Home level | Away level | Crowd |
| FX | 1 | Reverb | Delay | Drive | Radio |
| ENV | 3 | Attack | Decay | Sustain | Release |
| LFO | 4 | Rate | Depth | Shape | Destination |
| SEQ | 0 | Swing | Quantize | Home loop | Away loop |
| EDIT + SELECT | 5 + ← / → | Power | Aim | Friction | Support |
| GLO | 6 | Home primary | Home secondary | Away primary | Away secondary |

Choose sine, saw, square or triangle on the **LFO** page and send it to pitch, volume, filter or pan. **SEQ** offers free timing or a grid of 32nd, 16th, eighth or quarter notes.

<table>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/game.png" width="240" alt="Game · Physics and assistance"><br><b>Game · Physics and assistance</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-domenica-sportiva/main/docs/media/kit.png" width="240" alt="Team Kit · Cross and Solid"><br><b>Team Kit · Cross and Solid</b></td>
</tr>
</table>

**Game.** Hold EDIT and turn SELECT. Power changes flick strength, Aim assists direction, Friction slows the ball and Support controls how readily teammates move into position.

**Team Kit.** Press GLO. SELECT picks a team, ALGORITHM cycles 20 patterns and PRESETS recalls 20 pairs of strips. Each knob has 20 colors. Press GLO or HOME to return to the pitch. Musical scene changes preserve your kits.

## Styles, instruments and scenes

Each dial has 20 positions. Read each column independently. The final column shows the instruments that the **preset** assigns.

| # | SELECT · Style | ALGORITHM · Instrument | PRESETS · Scene | Home / Away |
|---|---|---|---|---|
| 1 | CLASSIC | TRUMPET | SUNDAY AFTERNOON | TRUMPET / HAMMOND |
| 2 | CAPTAIN | TROMBONE | OPENING CREDITS | BRASS SECTION / TV STRINGS |
| 3 | DOUBLE | TUBA | FINAL RESULTS | VIBRAPHONE / ELECTRIC PIANO |
| 4 | FIFTH | BRASS SECTION | SPORTS REPORT | TROMBONE / HAMMOND |
| 5 | MAJOR | HAMMOND | ITALIAN SUMMER | TRUMPET / TV STRINGS |
| 6 | MINOR | ELECTRIC PIANO | DERBY DAY | BIG DRUM / CROWD CHOIR |
| 7 | SEVENTH | VIBRAPHONE | ULTRAS | STOMPS / SUPPORTERS |
| 8 | SUSPENDED | TV STRINGS | AWAY FANS | STADIUM HORN / CLAPS |
| 9 | MARCH | CROWD CHOIR | FULL HOUSE | SNARE / CROWD CHOIR |
| 10 | SWING | STADIUM HORN | LAST MINUTE | BIG DRUM / BRASS SECTION |
| 11 | GALLOP | REFEREE | MARCHING BAND | TUBA / TRUMPET |
| 12 | TERRACE | SUPPORTERS | HALF TIME | HAMMOND / SNARE |
| 13 | UP | BIG DRUM | VICTORY PARADE | BRASS SECTION / BIG DRUM |
| 14 | DOWN | SNARE | CUP FINAL | TV STRINGS / TRUMPET |
| 15 | BOUNCE | CLAPS | CHAMPIONS | CROWD CHOIR / BRASS SECTION |
| 16 | COUNTER | STOMPS | KITCHEN TABLE | PLASTIC / FELT |
| 17 | STACK | PLASTIC | PLASTIC LEAGUE | PLASTIC / LEATHER |
| 18 | SPLIT | FELT | RAINY SUNDAY | ELECTRIC PIANO / FELT |
| 19 | PULSE | GOALPOST | GOLDEN GOAL | GOALPOST / VIBRAPHONE |
| 20 | CALL AND RESPONSE | LEATHER | EMPTY STADIUM | REFEREE / GOALPOST |

- **Classic** plays the notes as entered. **Captain** glides between single notes. **Double** adds the upper octave.
- **Fifth** adds a perfect fifth. **Major**, **Minor**, **Seventh** and **Suspended** turn one note into a major triad, minor triad, dominant seventh or suspended fourth chord.
- Hold notes for **March** on the beat, **Swing** with a delayed offbeat, **Gallop** with two short follow-up attacks or **Terrace** for a five-hit chant.
- **Up**, **Down** and **Bounce** step through held notes in ascending, descending or alternating directions. **Counter** plays off the beat.
- **Stack** layers both instruments. **Split** lowers Home and raises Away by an octave each. **Pulse** alternates teams. **Call and Response** sends a reply to the other team one beat later.

## MIDI

Notes **53–79 (F3–G5)** follow the 27 physical keys. Program Change 0–19 selects an instrument. CC 7 controls level, CC 74 controls impact and CC 120 or 123 stops notes. MIDI Start, Continue and Stop control transport.

## Build and test

To run the included test, use Node.js 22 or newer from the Emuwave root after the setup above. The test runs the cartridge in the WebAssembly engine with separate flash memory. It checks all four modes, 60 dial positions, audio, kits, recording, saving, reboot and track clearing.

```sh
node instruments/domenica/test.mjs
```

To rebuild from source, install the [JieLi toolchain](https://github.com/joakimeriksson/fm1-dock/blob/1371252c22c198268bf64125edeb636020ee69b7/tools/get_toolchain.sh) and start Docker on macOS. Run these commands from the same Emuwave root.

```sh
tools/build_instrument.sh domenica
python3 tools/build_carts.py
node instruments/domenica/test.mjs
```

## Credits and references

- [G33nn4ro](https://github.com/G33nn4ro) · Domenica Sportiva for the Emuwave Advent calendar.
- [Santein](https://github.com/Santein) · Creator of [Emuwave](https://github.com/Santein/emuwave). Visit the [browser sound station](https://santein.github.io/emuwave/) or read the [Emuwave guide](https://github.com/Santein/emuwave#readme).
- [Joakim Eriksson](https://github.com/joakimeriksson) · [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module runtime and build tools, and [fm1-emu](https://github.com/joakimeriksson/fm1-emu) emulator.
- [M-VAVE FM-1 Open](https://github.com/m-vave/fm1_open) · Hardware and firmware reference.

Domenica Sportiva is available under [GPL-3.0-only](LICENSE).
