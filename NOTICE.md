# Notices

Emuwave's own code is free software under the GNU General Public License, version 3 only (`GPL-3.0-only`, full text
in `LICENSE`). That covers `app/app.js`, `app/index.html`, `app/style.css`, `native/` (the Swift app and the Rust
core in `native/core`), `tools/`, `instruments/` and `run.command`.

Emuwave also ships other people's work. Each part keeps its own licence:

| What | Where | Licence | Corresponding source |
| --- | --- | --- | --- |
| fm1-emu, the FM-1 emulator (Joakim Eriksson): the WebAssembly core and `worklet.js` / `persistence.js` from its `web/`, and the crates the native core links | `app/engine/`, `vendor/fm1-emu` | MIT (`app/engine/LICENSE-fm1-emu.txt`) | [joakimeriksson/fm1-emu](https://github.com/joakimeriksson/fm1-emu) tag `v0.6.0` (6aa0225), the `vendor/fm1-emu` submodule |
| fm1-dock 1.1.2 firmware packages | `app/firmware/fm1-dock-*.fwsc` | GPL-3.0-only | [joakimeriksson/fm1-dock](https://github.com/joakimeriksson/fm1-dock) tag `v1.1.2` |
| The synth images ("carts"): fm1-dock 1.1.2 with one catalog module and the eight effects written into flash by `tools/build_carts.py` | `app/carts/` | GPL-3.0-only (each module by its author; some parts MIT, MPL-2.0, GPL-2.0-or-later or Apache-2.0, as fm1-dock's `LICENSING.md` lists) | fm1-dock at 1371252, the `vendor/fm1-dock` submodule; its `LICENSING.md` names every module's author and upstream. ROBOTIQUE (`carts/robotique.*`) is Emuwave's own: source in `instruments/robotique/` |
| README images | `docs/media/` | GPL-3.0-only (screen shots of Emuwave) | this repository |
| The synths' screen shots | `app/shots/` | GPL-3.0-only | fm1-dock's `docs/media/` |
| M-VAVE FM-1 stock firmware V15 | `app/firmware/FM-1_015.fwsc` | Apache-2.0, by M-VAVE | [m-vave/fm1_open](https://github.com/m-vave/fm1_open) at 4c7496d; terms in `app/firmware/THIRD_PARTY-M-VAVE.md` |
| Archivo font | `app/fonts/` | SIL OFL 1.1 (`app/fonts/OFL.txt`) | |

The firmware and carts are run inside the emulator as data; they are not linked into Emuwave's own code. Every
binary in `app/firmware/` is an unmodified upstream release (checked by SHA-256, listed in
`app/firmware/README.md`). To rebuild the carts from source: `git submodule update --init --recursive`, then
`python3 tools/build_carts.py`.

## Trademarks

"M-VAVE" and "FM-1" are M-VAVE's names; "Akai" and "MPK Mini" are Akai Professional's. The synth names are their
authors' (some refer to instruments by other makers, as in fm1-dock's catalog). Emuwave is not affiliated with,
made or endorsed by any of them.
