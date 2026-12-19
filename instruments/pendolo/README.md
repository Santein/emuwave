<h1 align="center">PENDULUM</h1>
<p align="center"><b>A two-part polyrhythmic instrument for the M-VAVE FM-1</b></p>
<p align="center">
  <img src="https://img.shields.io/badge/Pendulum-1.3-aa664b" alt="Pendulum 1.3">
  <a href="https://github.com/Santein/emuwave"><img src="https://img.shields.io/badge/Emuwave-FM--1-6755c8" alt="Emuwave"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--only-2479af" alt="GPL-3.0-only"></a>
</p>
<p align="center">
  <a href="https://raw.githubusercontent.com/G33nn4ro/fm1-pendulum/main/pendolo.dock"><b>↓ Download the cartridge</b></a> ·
  <a href="https://raw.githubusercontent.com/G33nn4ro/fm1-pendulum/main/docs/media/pendulum.wav"><b>Audio demo</b></a> ·
  <a href="#play-in-emuwave"><b>Play in Emuwave</b></a> ·
  <a href="README.it.md"><b>Guida italiana</b></a>
</p>
<p align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-pendulum/main/docs/media/pendulum.gif" width="420" alt="Two pendulums cross, join and separate while playing changing materials"></p>

Give each pendulum a pitch and a material. Each center crossing plays a pitched strike. A **3:2** ratio gives three strikes on A for every two on B. Turn Phase to move where those strikes fall against each other. On the display, two drops trace the pendulums' motion and keep their own surface finishes when they meet.

[Playing and materials](#play) · [Panel controls](#controls) · [Build](#build-from-source)

## Play in Emuwave

The compiled cartridge is included. In a new directory with Git and Python 3 installed, set up the tested Emuwave revision and add the cartridge.

~~~sh
git clone https://github.com/Santein/emuwave.git
cd emuwave
git checkout 1d82e980fd161cf2b6da3c48de0467b42aa7f93f
git submodule update --init vendor/fm1-dock
git clone https://github.com/G33nn4ro/fm1-pendulum.git instruments/pendolo
git apply instruments/pendolo/keyboard.patch
python3 tools/build_carts.py
python3 -m http.server 8765 --bind 127.0.0.1 --directory app
~~~

Open the local player in Chrome or Edge and press **POWER**. The module keeps the ID `pendolo` and the existing save format. [Open Pendulum in the local player](http://127.0.0.1:8765/?play=pendolo)

### Your first pattern

1. Choose **06 · Three Against Two** with **PRESETS**. Play one key on each side and press **PLAY**. Listen for the two repeating patterns.
2. Turn **Phase** (K2 on HOME) to hear the strikes shift. Press **GLO** to hear each side alone and then return to both.
3. Press **EDIT** to select A, B or Both. Give one side a different material with **ALGORITHM** and watch how the drops meet.
4. Select **Both** and press **REC**. Change notes across the two bars. When the loop repeats, change the ratio to hear the same notes at different crossings. Press **SAVE** to keep the take.

<table>
<tr>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-pendulum/main/docs/media/ratio.png" width="240" alt="Two drops crossing at a 3 to 2 ratio"><br><b>3:2 polyrhythm</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-pendulum/main/docs/media/contact.png" width="240" alt="A textured drop meets a smooth metallic drop"><br><b>Mixed materials at contact</b></td>
<td align="center"><img src="https://raw.githubusercontent.com/G33nn4ro/fm1-pendulum/main/docs/media/separation.png" width="240" alt="The pendulums move apart while tracking their own phases"><br><b>Independent phases</b></td>
</tr>
</table>

Two pendulums play pitched strikes when they cross their center marks. The FM-1 display follows both pendulum phases through two drops. ALGORITHM and PRESETS change the sound, finish and way each drop joins the other. Mixed pairs keep both finishes. Copper flows into the double rim of Glass, Felt Hammer compresses against Steel, and Plucked Wire makes a vibrating bridge to Air Tick. Live notes, loops and arpeggios send ripples from the strikes. GLO softens a muted drop while its motion continues. The patch and loop save key stays compatible with earlier releases under the Pendolo name.

## Play

Use the lowest 13 keys for A and the remaining 14 for B. Tap a key with PLAY off to audition its material. Press **PLAY** to let each pendulum repeat its assigned note. Assign another pitch while it swings to change the next strike. Hold several keys with **ARP** enabled to step through them on successive crossings. **HOME + PLAY** restarts both pendulums and the loop clock at the beginning, with the offset set by Phase.

**SELECT** sets A:B. The number of strikes in a shared cycle follows this ratio. Tempo sets the faster pendulum's pulse and the recording grid. **ALGORITHM** selects the material for A, B or both, as chosen with **EDIT**. **PRESETS** loads both materials, tempo, ratio, phase and ambience.

| Positions | SELECT | ALGORITHM | PRESETS |
| --- | --- | --- | --- |
| 01–05 | 1:1, 2:1, 3:1, 4:1, 5:1 | Maple, Oak, Bamboo, Wood Block, Hollow Box | First Pulse, Slow Room, Dry Wood, Twin Bells, Porcelain |
| 06–10 | 3:2, 4:3, 5:4, 6:5, 7:6 | Copper, Steel, Bronze, Aluminum, Spring | Three Against Two, Four Against Three, Five Against Four, Seven Steps, Offset |
| 11–15 | 5:2, 5:3, 7:2, 7:3, 7:4 | Glass, Ceramic, Stone, Ice, Shell | Clock Shop, Bamboo Floor, Thin Ice, Copper Wire, Stone Hall |
| 16–20 | 8:5, 9:4, 9:7, 11:8, 13:8 | Felt Hammer, Plucked Wire, Air Tick, Relay Click, Sine Tap | Felt Study, Wire Duet, Night Relay, Long Orbit, Bare Sine |

## Controls

| Key | Action |
| --- | --- |
| PLAY | Start or pause both pendulums and the loop clock |
| REC | Arm a two-bar take at the next bar. Press again to cancel. |
| EDIT | Choose A, B or Both |
| SEQ + REC | Clear the selected loop or both loops |
| ARP | Toggle the arpeggiator. Hold ARP and turn SELECT for Up, Down, Bounce or Key Order. |
| SCL | Chromatic, C Major, C Minor, C Pentatonic or C Dorian |
| GLO | Listen to A, B or Both. Muted pendulums keep moving. |
| HOME | Return to the main page. Hold alone to open the firmware picker. |
| SAVE | Store the patch and the two completed loops |
| OCT− / OCT+ | Transpose the keyboard |
| MASTER | Overall FM-1 volume |

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| HOME | Tempo | Phase | Balance | Strike |
| ENV | Attack | Decay | Damping | Release |
| LFO | Rate | Depth | Shape | Destination |
| FX | Room | Delay | Feedback | Width |
| SEQ | Grid | Swing | A Loop | B Loop |

A loop stores up to 96 changes of pitch and intensity for each pendulum. Playback applies those changes as the loop advances. Each center crossing sounds the pitch active at that moment. Turning SELECT or ALGORITHM lets you play back the same take with different motion or materials. Empty or cancelled takes keep the previous loops.

Incoming MIDI splits at note 66. MIDI channel 2 always addresses B. Program Change 0–19 recalls a preset. Start, Continue and Stop control transport.

## Computer keyboard

Use the on-screen panel or the keyboard. In the tested Emuwave revision, **A W S E D F T G Y H U J K O L P ; '** play consecutive notes beginning at C4. The on-screen keys and MIDI cover the full split.

| Keys | Control |
|---|---|
| ← / → | SELECT |
| ↓ / ↑ | ALGORITHM |
| Comma / period | PRESETS |
| Space / Shift + Space | PLAY / REC |
| Z / X | Octave down / up |
| 1 2 3 4 5 | FX, SCL, ENV, LFO, EDIT |
| 6 7 8 9 0 | GLO, HOME, SAVE, ARP, SEQ |

## Build from source

Install the JieLi toolchain and start Docker on macOS. Run the following from the Emuwave checkout used above. [fm1-dock toolchain installer](https://github.com/joakimeriksson/fm1-dock/blob/1371252c22c198268bf64125edeb636020ee69b7/tools/get_toolchain.sh)

~~~sh
tools/build_instrument.sh pendolo
python3 tools/build_carts.py
~~~

## Credits and references

- Pendulum by G33nn4ro for the Emuwave Advent calendar. [G33nn4ro on GitHub](https://github.com/G33nn4ro)
- Santein created Emuwave, the FM-1 sound station used for the captures. [Emuwave on GitHub](https://github.com/Santein/emuwave) · [Browser sound station](https://santein.github.io/emuwave/)
- Joakim Eriksson provides the module runtime, tools and emulator. [fm1-dock](https://github.com/joakimeriksson/fm1-dock) · [fm1-emu](https://github.com/joakimeriksson/fm1-emu)
- Hardware and firmware reference. [M-VAVE FM-1 Open](https://github.com/m-vave/fm1_open)

Pendulum is available under [GPL-3.0-only](LICENSE).
