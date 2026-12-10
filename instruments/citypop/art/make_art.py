#!/usr/bin/env python3
"""Turns the resort painting (made with ChatGPT's image generator) into citypop_art.h: what TOKYO TWILIGHT draws on
the FM-1.

The painting goes down to 360 x 240 in 16 colours, four bits a pixel (43 KB in the module's flash, read in place):
the FM-1's 240 x 240 screen pans across it. A light ordered dither keeps the sky's gradient from banding too hard.
The rows of the sea and of the pool (SEA, POOL below, read off the preview) let the module ripple them.

  python3 instruments/citypop/art/make_art.py      # -> instruments/citypop/citypop_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
W, H, NC = 360, 240, 16
SEA, SEA_END, POOL = 143, 170, 188     # the sea's rows (under the horizon, down to the terrace) and the pool's, read off art_preview.png
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def main():
    src = Image.open(HERE / "citypop_source.png").convert("RGB")
    img = src.resize((W, H), Image.LANCZOS)
    a = np.array(img).astype(float)
    q = img.quantize(colors=NC, method=Image.Quantize.MEDIANCUT, kmeans=6, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[: NC * 3]).reshape(NC, 3).astype(float)
    # an ordered dither against that palette: each pixel nudged by the Bayer cell, then the nearest colour
    nudge = np.tile(BAYER, (H // 4 + 1, W // 4 + 1))[:H, :W, None] * 22.0
    d = (((a + nudge)[:, :, None, :] - pal[None, None]) ** 2).sum(-1)
    px = d.argmin(-1).astype(np.uint8)
    # order the palette darkest first (so index 0 is the darkest, the fade's floor)
    lum = pal @ np.array([0.3, 0.59, 0.11])
    order = np.argsort(lum)
    remap = np.zeros(NC, np.uint8)
    remap[order] = np.arange(NC)
    px = remap[px]
    pal = pal[order]
    packed = (px[:, 0::2] << 4 | px[:, 1::2]).astype(np.uint8).ravel()
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* TOKYO TWILIGHT's picture: a resort at sunset, 360 x 240 in 16 colours (two pixels a byte, the left one in",
        " * the high nibble), the darkest colour first, and the rows where the sea and the pool begin. Made by",
        " * art/make_art.py from art/citypop_source.png (drawn with ChatGPT's image generator): do not edit. */",
        f"#define ART_W {W}", f"#define ART_H {H}", f"#define ART_SEA {SEA}", f"#define ART_SEA_END {SEA_END}", f"#define ART_POOL {POOL}",
        "static const uint16_t ART_PAL[16] = {" + ", ".join(f"0x{rgb565(*c):04X}" for c in pal) + "};",
        "static const uint8_t ART_PX[ART_W * ART_H / 2] = {",
    ]
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")
    (HERE.parent / "citypop_art.h").write_text("\n".join(out) + "\n")
    Image.fromarray(pal[px].astype(np.uint8)).save(HERE / "art_preview.png")
    print("palette:", [tuple(int(v) for v in c) for c in pal])


if __name__ == "__main__":
    main()
