#!/usr/bin/env python3
"""Turns the ten anatomical plates (made with ChatGPT's image generator) into organs_art.h: what ORGANS IMPLANT draws
on the FM-1.

Each plate goes down to 176 x 176 in its own 16 colours, four bits a pixel (15.5 KB each in the module's flash, read
in place), the darkest colour first (the black ground the plates stand on). A light ordered dither keeps the shading
from banding too hard. art_preview.png shows all ten as the module has them.

  python3 instruments/organs/art/make_art.py      # -> instruments/organs/organs_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
S, NC = 176, 16
NAMES = ["heart", "larynx", "lungs", "diaphragm", "ear", "eye", "nose", "stomach", "guts", "brain"]
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def plate(name):
    img = Image.open(HERE / f"{name}_source.png").convert("RGB").resize((S, S), Image.LANCZOS)
    a = np.array(img).astype(float)
    a[a.sum(-1) < 40] = 0                       # the ground: pure black, so it is one colour and the screen's own
    q = Image.fromarray(a.astype(np.uint8)).quantize(colors=NC, method=Image.Quantize.MEDIANCUT, kmeans=6,
                                                     dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[: NC * 3]).reshape(NC, 3).astype(float)
    lum = pal @ np.array([0.3, 0.59, 0.11])
    pal[np.argmin(lum)] = 0                     # the darkest is the ground: black
    nudge = np.tile(BAYER, (S // 4 + 1, S // 4 + 1))[:S, :S, None] * 18.0
    nudge[a.sum(-1) == 0] = 0                   # (no dither in the ground)
    d = (((a + nudge)[:, :, None, :] - pal[None, None]) ** 2).sum(-1)
    px = d.argmin(-1).astype(np.uint8)
    order = np.argsort(pal @ np.array([0.3, 0.59, 0.11]))
    remap = np.zeros(NC, np.uint8)
    remap[order] = np.arange(NC)
    return remap[px], pal[order]


def main():
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* ORGANS IMPLANT's plates: ten anatomical organs built out of organs, 176 x 176 each in its own 16 colours",
        " * (two pixels a byte, the left one in the high nibble), the darkest colour (the black ground) first. Made by",
        " * art/make_art.py from art/<organ>_source.png (drawn with ChatGPT's image generator): do not edit. */",
        f"#define ART_S {S}",
        f"#define ART_N {len(NAMES)}",
        "static const uint16_t ART_PAL[ART_N][16] = {",
    ]
    pxs, prev = [], Image.new("RGB", (S * 5, S * 2))
    for i, n in enumerate(NAMES):
        px, pal = plate(n)
        pxs.append(px)
        out.append("    {" + ", ".join(f"0x{rgb565(*c):04X}" for c in pal) + "},   /* " + n + " */")
        prev.paste(Image.fromarray(pal[px].astype(np.uint8)), ((i % 5) * S, (i // 5) * S))
    out.append("};")
    out.append("static const uint8_t ART_PX[ART_N][ART_S * ART_S / 2] = {")
    for n, px in zip(NAMES, pxs):
        packed = (px[:, 0::2] << 4 | px[:, 1::2]).astype(np.uint8).ravel()
        out.append("    {   /* " + n + " */")
        for i in range(0, len(packed), 24):
            out.append("        " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
        out.append("    },")
    out.append("};")
    (HERE.parent / "organs_art.h").write_text("\n".join(out) + "\n")
    prev.save(HERE / "art_preview.png")
    print("organs_art.h:", sum(p.size // 2 for p in pxs) // 1024, "KB of pixels")


if __name__ == "__main__":
    main()
