#!/usr/bin/env python3
"""Build Emuwave's sound library ("carts") from fm1-dock's catalog.

Each cart is fm1-dock (the Standard package: CS-1, Scintilla, OberVave and the sine built in) with one add-on synth
deployed into its flash, plus its data packs and every effect of the catalog, and an input script that picks the
synth once fm1-dock has booted. The flash images are laid out exactly as fm1-dock's own deploys leave them on a real
FM-1 (vendor/fm1-dock/tools/tryit.py's sectors_for), so the emulator boots with the synth already installed.

  python3 tools/build_carts.py          # -> app/carts/<id>.flash, <id>.txt, app/library.json, app/shots/*.png
"""
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCK = ROOT / "vendor" / "fm1-dock"
sys.path.insert(0, str(DOCK / "tools"))
import hbmod  # noqa: E402
import tryit  # noqa: E402

APP = ROOT / "app"
CARTS = APP / "carts"
SHOTS = APP / "shots"
MODS = DOCK / "docs" / "modules"
STANDARD = "firmware/fm1-dock-1.1.2.fwsc"
STOCK = "firmware/FM-1_015.fwsc"
BUILTIN = {"cs1", "scintilla", "obervave", "sine"}       # in the Standard package already
OWN = ROOT / "instruments"                                # Emuwave's own modules: instruments/<id>/<id>.dock and
                                                          # instrument.json (tools/build_instrument.sh builds them)


def main():
    CARTS.mkdir(parents=True, exist_ok=True)
    SHOTS.mkdir(parents=True, exist_ok=True)
    catalog = json.loads((MODS / "modules.json").read_text())
    room = tryit.package_room(APP / STANDARD)
    print(f"Standard package room: {room[1]:#x}..{tryit.HB_AREA_HI:#x}")

    effects = [(fid, m) for fid, m in catalog.items() if m.get("kind") == "effect" and (MODS / m["file"]).exists()]
    fx_blobs = [(MODS / m["file"]).read_bytes() for _, m in effects]

    lib = {
        "stock": {
            "id": "stock", "title": "FM-1 Stock", "by": "M-VAVE", "kind": "stock", "package": STOCK,
            "description": "The firmware the FM-1 ships with (V15): a DX7-style 6-operator FM synth with both cores "
                           "running. Its factory patches live in flash an update does not carry, so it starts with "
                           "the emulator's own small bank. Listens on MIDI channel 2.",
            "midiChannel": 2, "accent": "#6f8cff",
        },
        "carts": [],
        "effects": [m["title"] for _, m in effects],
    }

    own = {}
    for meta in sorted(OWN.glob("*/instrument.json")):
        fid = meta.parent.name
        m = json.loads(meta.read_text())
        if (meta.parent / f"{fid}.dock").exists():
            m["file"] = str(meta.parent / f"{fid}.dock")
            m["own_dir"] = meta.parent
            own[fid] = m
    for fid, m in list(own.items()) + list(catalog.items()):
        kind = m.get("kind")
        if kind in ("effect", "pack", "bluetooth", "big screen", "play"):
            continue
        entry = {
            "id": fid, "title": m.get("title"), "by": m.get("by", ""), "kind": kind,
            "description": m.get("description", ""), "more": m.get("more", ""), "voices": m.get("voices", ""),
            "save": m.get("save", ""), "tags": m.get("tags", []), "accent": m.get("accent", "#6f8cff"),
            "version": m.get("version", ""), "original": m.get("original", ""), "license": m.get("license", ""),
            "package": STANDARD, "script": f"carts/{fid}.txt", "builtin": fid in BUILTIN,
        }
        if m.get("own_dir"):
            entry["own"] = True
        shot = m.get("screenshot")
        if shot and m.get("own_dir") and (m["own_dir"] / shot).exists():
            shutil.copy(m["own_dir"] / shot, SHOTS / shot)
            entry["shot"] = f"shots/{shot}"
        elif shot and (DOCK / "docs" / shot).exists():
            shutil.copy(DOCK / "docs" / shot, SHOTS / Path(shot).name)
            entry["shot"] = f"shots/{Path(shot).name}"
        name = m.get("module") or m.get("title")
        main_blob, packs = None, []
        if fid not in BUILTIN:
            dock = MODS / m["file"] if m.get("file") else None
            if not dock or not dock.exists():
                print(f"{fid:10} no .dock: skipped")
                continue
            main_blob = dock.read_bytes()
            name = hbmod.parse(main_blob)[0]["name"]
            packs = [(MODS / p).read_bytes() for p in m.get("packs", [])]
        blobs = ([main_blob] if main_blob else []) + packs
        # the effects too, when they still fit beside the synth (they take 4 KiB each)
        try:
            secs = tryit.sectors_for(blobs[0] if blobs else fx_blobs[0], blobs[1:] + (fx_blobs if blobs else fx_blobs[1:]), room)
            entry["effects"] = True
        except ValueError:
            if not blobs:
                raise
            secs = tryit.sectors_for(blobs[0], blobs[1:], room)
            entry["effects"] = False
        (CARTS / f"{fid}.flash").write_bytes(tryit.sector_file(secs))
        entry["flash"] = f"carts/{fid}.flash"
        (CARTS / f"{fid}.txt").write_text(tryit.script(name, fid == "sine"))
        entry["module"] = name
        lib["carts"].append(entry)
        print(f"{fid:10} {name:12} {len(secs):4} sectors{'  + effects' if entry['effects'] else ''}")

    (APP / "library.json").write_text(json.dumps(lib, indent=1) + "\n")
    print(f"{len(lib['carts'])} carts -> app/library.json")


if __name__ == "__main__":
    main()
