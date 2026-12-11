#!/usr/bin/env python3
"""Turns the space disco painting (made with ChatGPT's image generator) into cosmique_art.h: what COSMIQUE draws.

- the painting, 360 x 240 in 16 colours, four bits a pixel (43 KB in the module's flash, read in place), with a
  mask of its palette: the hot colours (the floor's tiles, the planet's rings), which the module pulses on the beat;
  where the floor starts (the floor lights up under the notes) and the mirror ball's box (it flashes on the kick);
- the titles in Futura (Condensed ExtraBold, the seventies' space-age face) as 16-level alpha masks: COSMIQUE big
  for the intro, small for the panel's head, and the line under it.

  python3 instruments/cosmique/art/make_art.py   # -> instruments/cosmique/cosmique_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
W, H, NC = 360, 240, 16
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5
FONT = "/System/Library/Fonts/Supplemental/Futura.ttc"
FLOOR_Y = 162                                   # the horizon, read off art_preview.png
BALL = {"BALL_X0": 256, "BALL_Y0": 0, "BALL_X1": 356, "BALL_Y1": 98}


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def picture():
    src = Image.open(HERE / "space_source.png").convert("RGB")
    img = src.resize((W, H), Image.LANCZOS)
    a = np.array(img).astype(float)
    q = img.quantize(colors=NC, method=Image.Quantize.MEDIANCUT, kmeans=8, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[: NC * 3]).reshape(NC, 3).astype(float)
    nudge = np.tile(BAYER, (H // 4 + 1, W // 4 + 1))[:H, :W, None] * 20.0
    d = (((a + nudge)[:, :, None, :] - pal[None, None]) ** 2).sum(-1)
    px = d.argmin(-1).astype(np.uint8)
    lum = pal @ np.array([0.3, 0.59, 0.11])
    order = np.argsort(lum)
    remap = np.zeros(NC, np.uint8)
    remap[order] = np.arange(NC)
    px = remap[px]
    pal = pal[order]
    hot = 0
    for i, c in enumerate(pal):
        sat = c.max() - c.min()
        if sat > 110 and c.max() > 170:
            hot |= 1 << i                       # the tiles, the rings: the neon
    return px, pal, hot


def mask(text, size, index=4, track=0):
    f = ImageFont.truetype(FONT, size, index=index)
    w = sum(f.getlength(c) for c in text) + track * (len(text) - 1) + 40
    im = Image.new("L", (int(w) * 2, size * 2), 0)
    dr = ImageDraw.Draw(im)
    x = 4
    for c in text:
        dr.text((x, size // 4), c, font=f, fill=255)
        x += f.getlength(c) + track
    a = np.array(im)
    ys, xs = np.nonzero(a > 8)
    a = a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    if a.shape[1] % 2:
        a = np.pad(a, ((0, 0), (0, 1)))
    return np.clip((a.astype(float) / 255.0 * 15.0 + 0.5).astype(int), 0, 15).astype(np.uint8)


def fit(m, wmax):
    if m.shape[1] <= wmax:
        return m
    h = int(m.shape[0] * wmax / m.shape[1])
    r = np.array(Image.fromarray((m * 17).astype(np.uint8)).resize((wmax, h), Image.LANCZOS)) // 17
    if r.shape[1] % 2:
        r = np.pad(r, ((0, 0), (0, 1)))
    return r.astype(np.uint8)


def emit(out, name, a):
    packed = (a[:, 0::2] << 4 | a[:, 1::2]).astype(np.uint8).ravel()
    out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")


def main():
    px, pal, hot = picture()
    big = fit(mask("COSMIQUE", 52, track=4), 224)
    head = fit(mask("COSMIQUE", 20, track=2), 150)
    sub = fit(mask("SPACE  DISCO  MACHINE", 13, index=0, track=2), 200)
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* COSMIQUE's pictures, made by art/make_art.py from art/space_source.png (painted with ChatGPT's image",
        " * generator) and Futura: do not edit. The painting, 360 x 240 in 16 colours (two pixels a byte, the left one in",
        " * the high nibble), the darkest colour first; ART_HOT marks its neon colours (bit i colour i); FLOOR_Y the",
        " * horizon; the mirror ball's box; the titles as 16-level alpha, packed the same way. */",
        f"#define ART_W {W}", f"#define ART_H {H}", f"#define FLOOR_Y {FLOOR_Y}",
        f"#define ART_HOT 0x{hot:04X}u", *(f"#define {k} {v}" for k, v in BALL.items()),
        "static const uint16_t ART_PAL[16] = {" + ", ".join(f"0x{rgb565(*c):04X}" for c in pal) + "};",
        "static const uint8_t ART_RGB[16][3] = {" + ", ".join("{%d, %d, %d}" % tuple(int(v) for v in c) for c in pal) + "};",
    ]
    emit(out, "ART_PX", px)
    for nm, m in (("TBIG", big), ("THEAD", head), ("TSUB", sub)):
        out += [f"#define {nm}_W {m.shape[1]}", f"#define {nm}_H {m.shape[0]}"]
        emit(out, nm, m)
    (HERE.parent / "cosmique_art.h").write_text("\n".join(out) + "\n")
    Image.fromarray(pal[px].astype(np.uint8)).save(HERE / "art_preview.png")
    Image.fromarray((big * 17).astype(np.uint8)).save(HERE / "title_preview.png")
    print("palette:", [tuple(int(v) for v in c) for c in pal])
    print(f"hot {hot:016b}  big {big.shape} head {head.shape} sub {sub.shape}")


if __name__ == "__main__":
    main()
