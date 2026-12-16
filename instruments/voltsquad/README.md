<h1 align="center">VOLT SQUAD</h1>
<p align="center"><b>Five musicians. One rooftop. Four beats to become SymphoTron.</b></p>
<p align="center">
  <img src="https://img.shields.io/badge/Volt_Squad-2.4-fa6b6c" alt="Volt Squad 2.4">
  <a href="https://github.com/Santein/emuwave"><img src="https://img.shields.io/badge/Emuwave-FM--1-6755c8" alt="Emuwave FM-1"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--only-2479af" alt="GPL-3.0-only"></a>
</p>
<p align="center">
  <a href="https://raw.githubusercontent.com/G33nn4ro/fm1-voltsquad/main/voltsquad.dock"><b>↓ Download the cartridge</b></a> ·
  <a href="docs/media/voltsquad.wav"><b>Audio demo</b></a> ·
  <a href="#play-in-emuwave"><b>Play in Emuwave</b></a> ·
  <a href="README.it.md"><b>Guida italiana</b></a>
</p>
<p align="center"><img src="docs/media/performance.gif" width="420" alt="The five players take turns at the front of the stage, then assemble into SymphoTron"></p>

Start with Ruby’s guitar riff. Hand the lead to Violet, leave Azure and Lime on rhythm, then tap **GLO**. The band converges on the downbeat. Four beats later, the same keys control all five musicians at once.

Volt Squad is an arcade rock instrument for the **M-VAVE FM-1**, made by [G33nn4ro](https://github.com/G33nn4ro) for the Advent calendar of [Santein’s Emuwave](https://github.com/Santein/emuwave). The animation and stereo demo come from the same performance in the emulator.

[The band](#play-the-band) · [SymphoTron](#symphotron) · [Recording](#record-and-edit) · [Panel](#panel-guide) · [MIDI](#midi) · [Build](#build-and-test)

## Play in Emuwave

The compiled module is included. To play locally with the matching keyboard controls, use Git and Python 3 in a new directory. This setup uses the Emuwave revision tested with Volt Squad.

```sh
git clone https://github.com/Santein/emuwave.git
cd emuwave
git checkout 1d82e980fd161cf2b6da3c48de0467b42aa7f93f
git submodule update --init vendor/fm1-dock
git clone https://github.com/G33nn4ro/fm1-voltsquad.git instruments/voltsquad
git apply instruments/voltsquad/keyboard.patch
python3 tools/build_carts.py
python3 -m http.server 8765 --bind 127.0.0.1 --directory app
```

Open [Volt Squad on localhost](http://127.0.0.1:8765/?play=voltsquad) in Chrome or Edge and press **POWER**. Play the panel, your computer keyboard or a MIDI controller.

### Your first performance

1. Choose **01 · Mighty Voltage** with PRESETS. Select **01 · Power Guitar** and press **PLAY**. Set backing to Auto with **HOME + SEQ** if the rhythm section is silent.
2. Play E, G and B, then hold all three. Turn ALGORITHM to hear how the same riff changes with another engine.
3. Tap **GLO** and wait for the band to assemble. Select **06 · Five Forces** and play across the keyboard from left to right. Each zone triggers a different musician.
4. Switch to **12 · Metal Gallop**, hold a chord and add notes for fills. Tap **REC** and play for two bars from the next downbeat.
5. Tap **GLO** again. The band separates and the recorded parts keep playing. Press **SAVE** after the take ends.

## Play the band

Turn **SELECT** to choose a performer and a variant. The musician moves forward while the other four keep playing. The scenes follow the rhythm and the activity of the five parts. **PLAY** runs the clock and the loops. **HOME + SEQ** switches between Manual and Auto. Auto fills empty bass and drum tracks in Band mode. It suspends the backing during fusion.

<table>
<tr>
<td align="center"><img src="docs/media/part0.png" width="240" alt="Ruby · Guitar"><br><b>Ruby · Guitar</b></td>
<td align="center"><img src="docs/media/part1.png" width="240" alt="Azure · Bass"><br><b>Azure · Bass</b></td>
<td align="center"><img src="docs/media/part2.png" width="240" alt="Lime · Drums"><br><b>Lime · Drums</b></td>
<td align="center"><img src="docs/media/part3.png" width="240" alt="Amber · Keytar"><br><b>Amber · Keytar</b></td>
<td align="center"><img src="docs/media/part4.png" width="240" alt="Violet · Sax"><br><b>Violet · Sax</b></td>
</tr>
</table>

| Performer | SELECT positions |
| --- | --- |
| Ruby | 01 Power Guitar · 02 Lead Guitar · 03 Palm Mute · 04 Clean Guitar |
| Azure | 05 Pick Bass · 06 Slap Bass · 07 Synth Bass · 08 Fretless |
| Lime | 09 Full Kit · 10 Double Kick · 11 Toms · 12 Electronic Kit |
| Amber | 13 Keytar Lead · 14 Arena Organ · 15 Power Pad · 16 Synth Brass |
| Violet | 17 Tenor Sax · 18 Alto Sax · 19 Electric Wind · 20 Battle Brass |

**ALGORITHM** selects one of 20 synthesis engines for the focused part. Loops use that part's current engine. **PRESETS** loads the instruments, synthesis engines, tempo, effects and groove of one of 20 factory patches.

| Positions | ALGORITHM | PRESETS |
| --- | --- | --- |
| 01–04 | Subtractive, PWM, Hard Sync, Wavefold | Mighty Voltage, Saturday Morning, Teenage Heroes, Power Up |
| 05–08 | FM Classic, FM Feedback, FM Parallel, FM Stack | Angel District, School's Out, Skate Park, Juice Bar |
| 09–12 | Plucked String, Karplus Strong, Reed Model, Modal Resonance | Monster Attack, Double Trouble, Final Boss, Critical Hit |
| 13–16 | Wavetable, Phase Distortion, Additive, Ring Mod | Cyber Command, Digital Thunder, Arcade Warriors, Neon Armor |
| 17–20 | Noise Exciter, Sample Attack, Bit Crusher, Synth PCM | Fallen Hero, Last Chance, Victory Parade, Ultimate Fusion |

<details>
<summary><b>All 20 presets with tempo, groove and lineup</b></summary>

| # | Preset | BPM | Groove | Ruby | Azure | Lime | Amber | Violet |
|---|---|---|---|---|---|---|---|---|
| 01 | Mighty Voltage | 150 | Drive | Power Guitar | Pick Bass | Full Kit | Keytar Lead | Tenor Sax |
| 02 | Saturday Morning | 138 | Drive | Lead Guitar | Pick Bass | Full Kit | Synth Brass | Battle Brass |
| 03 | Teenage Heroes | 145 | Chase | Power Guitar | Pick Bass | Full Kit | Arena Organ | Tenor Sax |
| 04 | Power Up | 160 | Chase | Palm Mute | Slap Bass | Full Kit | Synth Brass | Battle Brass |
| 05 | Angel District | 110 | Finale | Clean Guitar | Slap Bass | Full Kit | Arena Organ | Alto Sax |
| 06 | School’s Out | 125 | Drive | Power Guitar | Pick Bass | Full Kit | Arena Organ | Tenor Sax |
| 07 | Skate Park | 165 | Chase | Palm Mute | Pick Bass | Double Kick | Keytar Lead | Tenor Sax |
| 08 | Juice Bar | 105 | Finale | Clean Guitar | Slap Bass | Full Kit | Synth Brass | Alto Sax |
| 09 | Monster Attack | 155 | Drive | Palm Mute | Synth Bass | Full Kit | Power Pad | Battle Brass |
| 10 | Double Trouble | 180 | Chase | Palm Mute | Slap Bass | Double Kick | Keytar Lead | Tenor Sax |
| 11 | Final Boss | 170 | Chase | Power Guitar | Slap Bass | Toms | Power Pad | Battle Brass |
| 12 | Critical Hit | 140 | Finale | Palm Mute | Synth Bass | Electronic Kit | Keytar Lead | Electric Wind |
| 13 | Cyber Command | 128 | Drive | Lead Guitar | Synth Bass | Electronic Kit | Synth Brass | Electric Wind |
| 14 | Digital Thunder | 132 | Chase | Palm Mute | Synth Bass | Electronic Kit | Keytar Lead | Electric Wind |
| 15 | Arcade Warriors | 145 | Chase | Lead Guitar | Pick Bass | Electronic Kit | Keytar Lead | Electric Wind |
| 16 | Neon Armor | 118 | Finale | Clean Guitar | Synth Bass | Electronic Kit | Power Pad | Electric Wind |
| 17 | Fallen Hero | 82 | Finale | Clean Guitar | Fretless | Full Kit | Power Pad | Tenor Sax |
| 18 | Last Chance | 96 | Finale | Lead Guitar | Fretless | Toms | Power Pad | Tenor Sax |
| 19 | Victory Parade | 135 | Drive | Power Guitar | Pick Bass | Full Kit | Synth Brass | Battle Brass |
| 20 | Ultimate Fusion | 160 | Chase | Lead Guitar | Slap Bass | Double Kick | Power Pad | Battle Brass |

</details>

## SymphoTron

<table>
<tr>
<td align="center"><img src="docs/media/frame-136.png" width="240" alt="01 · Rally"><br><b>01 · Rally</b></td>
<td align="center"><img src="docs/media/frame-144.png" width="240" alt="02 · Link"><br><b>02 · Link</b></td>
<td align="center"><img src="docs/media/frame-152.png" width="240" alt="03 · Armor"><br><b>03 · Armor</b></td>
<td align="center"><img src="docs/media/frame-160.png" width="240" alt="04 · SymphoTron"><br><b>04 · SymphoTron</b></td>
</tr>
</table>

Tap **GLO** to queue the transition at the next downbeat. Assembly and separation each take four beats. Turn **SELECT** in SymphoTron mode or hold **GLO** while turning it to select a layout. Hold **EDIT** and turn **SELECT** to choose which part ALGORITHM edits.

<table>
<tr>
<td align="center"><img src="docs/media/form0.png" width="240" alt="Stack"><br><b>Stack</b></td>
<td align="center"><img src="docs/media/quiet1.png" width="240" alt="Split"><br><b>Split</b></td>
<td align="center"><img src="docs/media/quiet2.png" width="240" alt="Pulse"><br><b>Pulse</b></td>
<td align="center"><img src="docs/media/quiet3.png" width="240" alt="Response"><br><b>Response</b></td>
<td align="center"><img src="docs/media/form1.png" width="240" alt="Overdrive"><br><b>Overdrive</b></td>
</tr>
</table>

| Form | Layouts and playing gestures |
| --- | --- |
| Stack | 01 **Power Stack** distributes the notes by register. 02 **Unison Rush** doubles in octaves. 03 **Wall of Sound** adds layers. 04 **Hero Harmony** adds scale harmonies. 05 **Final Strike** plays an accent on release, stronger after a longer hold. |
| Split | 06 **Five Forces** maps keys 1–5 to drums, 6–10 to bass, 11–16 to guitar, 17–22 to keytar and 23–27 to sax. 07 **Rhythm Section** puts rhythm on the left. 08 **Guitar Hero** puts guitar leads on the right. 09 **Brass Attack** puts harmonized winds on the right. 10 **Twin Leads** separates guitar and sax. |
| Pulse | 11 **Power March**, 12 **Metal Gallop**, 13 **Funk Reactor**, 14 **Turbo Arp** and 15 **Half Time** use different beat patterns. Hold more keys to bring in additional parts and fills. |
| Response | 16 **Call and Response** sends a guitar phrase to sax. 17 **Echo Squad** echoes notes through the band. 18 **Mirror Force** answers with reversed intervals. 19 **Relay Race** passes each note to the next part. 20 **Ultimate Fusion** responds to playing speed, chord size, accents, held notes and phrase endings. |

Fill the five energy bars with live notes and loops to deploy **Ultimate Overdrive**. The armor opens and the guitar expands. At low energy the SymphoTron returns to the current form. **HOME + FX** enables optional extra harmonics in Overdrive. You can fuse at any energy level.

## Record and edit

Tap **REC** in Band mode to arm the focused player, or in SymphoTron mode to arm all five. Recording starts on the next bar and lasts two bars. The recorder captures the notes each player actually performs, including the generated parts of your arrangement. An empty take preserves the old loop. Tap REC again to cancel the take. **REC + SELECT** toggles Replace and Overdub.

## Panel guide

Tap a page button to open its controls. Tap it again or press HOME to return to the stage.

| Page | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| HOME | Tone | Drive | Tempo (65–190 BPM) | Groove (Drive, Chase, Finale) |
| EDIT | Level | Pan | Character | Expression |
| FX | Reverb | Delay | Chorus | Distortion |
| ENV | Attack | Decay | Sustain | Release |
| LFO | Rate | Depth | Shape | Destination |
| SEQ | Level | Swing | Grid | Backing level |
| ARP | Rate | Gate | Octaves | Accent |

EDIT's last two controls adapt to the instrument. Ruby has pickup and mute, Azure pluck and slide, Lime tuning and dynamics, Amber oscillator mix and resonance, and Violet breath and growl.

| Control | Action |
| --- | --- |
| PLAY / HOME + PLAY | Play or pause / restart on the first beat |
| SEQ + SELECT / PLAY / REC | Focus / mute / clear one track |
| HOME + REC | Clear all five tracks. Repeat the chord at the confirmation prompt. |
| GLO / HOME + GLO | Queue or cancel fusion / play the transformation cue |
| ARP / ARP + SELECT | Toggle the arpeggiator / choose Up, Down, Bounce or Random |
| FX + SELECT | Choose Studio, Stadium, Tape or Cavern |
| SCL | Chromatic, E Minor, E Major, E Dorian or E Pentatonic |
| OCT− / OCT+ | Transpose in octaves |
| MASTER | Overall FM-1 level |
| HOME | Return to the stage. Hold alone to open the firmware picker. |
| SAVE | Store the settings and the five completed loops. Existing VLT2 banks migrate when loaded. |

### Computer keyboard

| Keys | Control |
|---|---|
| A W S E D F T G Y H U J K O L P ; ' | Play consecutive notes starting at C4. |
| ← / → · ↓ / ↑ · comma / period | SELECT · ALGORITHM · PRESETS |
| Space / Shift + Space | PLAY / REC |
| Z / X | Octave down / up |
| 1 2 3 4 5 | FX, SCL, ENV, LFO, EDIT |
| 6 7 8 9 0 | GLO, HOME, SAVE, ARP, SEQ |

For example, hold **7** and tap **0** for Manual or Auto. Hold **5** and use the horizontal arrows to change the focused musician during fusion.

## MIDI

MIDI Program Change 0–4 focuses a performer. Velocity, pitch bend, sustain, CC 7 volume, CC 74 tone, All Notes Off and transport are supported.

## Build and test

With Node.js 22 or newer, run `node instruments/voltsquad/test.mjs` from the Emuwave root after setup. It uses separate flash memory to check instrument audio, the three dials, all 20 layouts, fusion, multitrack recording, saving, reboot and clearing one track.

To rebuild from source, install the [JieLi toolchain](https://github.com/joakimeriksson/fm1-dock/blob/1371252c22c198268bf64125edeb636020ee69b7/tools/get_toolchain.sh) and start Docker on macOS. Run these commands from the same Emuwave root.

```sh
tools/build_instrument.sh voltsquad
python3 tools/build_carts.py
node instruments/voltsquad/test.mjs
```

## Credits and references

- [G33nn4ro](https://github.com/G33nn4ro) · Volt Squad for the Emuwave Advent calendar.
- [Santein](https://github.com/Santein) · Creator of [Emuwave](https://github.com/Santein/emuwave). Explore the [browser sound station](https://santein.github.io/emuwave/) and [controller guide](https://github.com/Santein/emuwave#readme).
- [Joakim Eriksson](https://github.com/joakimeriksson) · [fm1-dock](https://github.com/joakimeriksson/fm1-dock) module runtime and tools, and [fm1-emu](https://github.com/joakimeriksson/fm1-emu) emulator.
- [M-VAVE FM-1 Open](https://github.com/m-vave/fm1_open) · Hardware and firmware reference.

Volt Squad is available under [GPL-3.0-only](LICENSE).
