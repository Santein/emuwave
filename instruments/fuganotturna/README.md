# Night Drive

Night Drive is a retrowave instrument for the FM-1. Bass builds tunnels, Lead raises the skyline, Pad opens the coast, and Kit sends gantries over the road. Each stem shapes the sections the car approaches. The plate reads **NC 86**.

## The three dials

SELECT, ALGORITHM and PRESETS each wrap after twenty positions. The LCD shows the name and position of the current selection.

| SELECT | Positions |
| --- | --- |
| Bass | Sub Bass, Pick Bass, Octave Bass, Glide Bass |
| Lead | Solo Lead, Brass Stab, Neon Pluck, Vox Lead |
| Pad | Strings, Air Pad, Choir, Night Keys |
| Kit | Full Kit, Kicks, Claps & Snares, Hats & Cymbals |
| Ensemble | Stack, Split, Pulse, Call & Response |

Ensemble plays the last chosen instruments for all four stems. Hold EDIT and turn SELECT to focus a stem. ALGORITHM changes the focused stem's engine. A short EDIT still opens or closes the parameter view.

| Ensemble | Routing |
| --- | --- |
| Stack | Bass takes the lowest key, Lead the highest, Pad the full chord, and Kit accents the chord attack. |
| Split | The first five keys trigger Kit. The next eight play Bass. The last fourteen play Pad, with Lead on the highest key in that zone. |
| Pulse | A held chord drives a quarter-note bass pulse, an ascending lead arpeggio, a sustained Pad and Kit accents. |
| Call & Response | Bass and Pad play the input. Lead answers with the played pitches a few sixteenths later and Kit accents the reply. |

Split follows the FM-1 key positions. For incoming MIDI, the zones follow the octave setting. Pulse and Call & Response use the selected tempo while PLAY is stopped. ARP applies to solo instruments and to the lead of Stack and Split.

| ALGORITHM | Engines |
| --- | --- |
| Analog | Subtractive, PWM, Hard Sync, Wavefold |
| FM | 2-Op, Feedback, Parallel, Stack |
| Digital | Wavetable, Phase Distortion, Additive, Ring Mod |
| Resonance | String Pluck, Modal Bell, Reed Waveguide, Formant Voice |
| Texture | Filtered Noise, Clocked Noise, Granular, One-Shot PCM |

The selected stem's engine applies to its instruments, including loop playback. The PCM samples are synthesized for the cartridge. Night Drive shares ten pitched voices across live playing, Ensemble, the arpeggiator and the loop, with a separate backing bass voice.

| PRESETS | Patches |
| --- | --- |
| Night city | Midnight Run, Wet Asphalt, Cross Town, Night Signal |
| Coast | Neon Coast, Palm Lights, Violet Tide, Ocean Glass |
| Slow and dark | After Hours, Last Call, Soft Focus, Backseat Choir |
| Metal | Steel FM, Cold Alloy, Relay Station, Chrome Echo |
| Chase | Hot Pursuit, Tunnel Rush, Headlights, Final Exit |

A preset loads instruments, engines, tempo, effects and a groove. The performance loop belongs to the project and can play through any preset.

## Panel

| Control | Action |
| --- | --- |
| Keys / MIDI | Play the selected instrument or Ensemble. Full Kit maps C–C♯ to kick, D–E to clap, F–G♯ to closed hat and A–B to open hat. |
| SELECT | Browse twenty instruments and Ensemble layouts |
| ALGORITHM | Choose one of twenty engines for the selected or focused stem |
| PRESETS | Browse twenty factory presets |
| KNOB 1 | Tone, 0–100 |
| KNOB 2 | Stereo delay amount, 0–75. Bass stays centered and dry. |
| KNOB 3 | Tempo, 72–168 BPM |
| KNOB 4 | Backing drum level, 0–100 |
| MASTER | Overall FM-1 output level |
| OCT− / OCT+ | Transpose the FM-1 keys by one octave |
| SCL | Cycle Chromatic, E Minor and E Dorian for pitched notes |
| ENV | Cycle Short, Classic and Long envelopes |
| LFO | Toggle vibrato and drum modulation |
| FX | Toggle the stereo delay between on and bypass |
| ARP | Toggle the ascending sixteenth-note arpeggio |
| SEQ | Cycle Cruise, Chase and Half Time backing patterns |
| PLAY | Start the backing groove and loop playback, or stop the transport. Backing bass follows the lowest key held. |
| REC | Arm a two-bar performance take and start the clock if needed. Press REC again to cancel the take. |
| GLO | Choose the next district to build ahead. With the transport running, the change is queued for the next bar. |
| EDIT | Open or close the parameter view. Hold with SELECT to focus a stem in Ensemble. |
| HOME | Return to the drive view. Hold for the firmware's cartridge picker. |
| SAVE | Store the patch, octave, selection and last completed loop |

The LCD displays knob values as they change. REC captures Ensemble's routed notes across all four stems. A completed take starts immediately and replaces the previous loop. An empty or cancelled take keeps the previous loop. Projects saved with earlier versions are loaded with their corresponding instrument and engine.

MIDI programs 0–3 select the active instruments of the four stems. CC 7 controls volume, CC 64 sustain and CC 74 tone. Pitch bend applies to pitched voices. MIDI Start and Stop control the transport.

## Build

The raster assets supply the sky, car and materials for the projected scenery. On macOS, regenerate the RGB565 palettes and indexed textures by running `swift art/pack.swift > road-art.h` from the cartridge directory. Run `tools/build_instrument.sh fuganotturna` and `python3 tools/build_carts.py` from the repository root.
