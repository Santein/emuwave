#!/usr/bin/env python3
"""Turns the red room painting (made with ChatGPT's image generator) into damnfine_art.h: what A DAMN FINE CUP OF
SYNTHS draws.

- the painting, 360 x 240 in 16 colours, four bits a pixel (43 KB in the module's flash, read in place), with three
  masks of its palette: the reds (the curtains, the chairs), which ripple in the draft and light up under the notes;
  the golds (the lamp, its light on the floor, the brass), which breathe with the sound; and the creams (the floor's
  white zigzags, the statue), which the rooms tint;
- the titles as 16-level alpha masks: "A Damn Fine Cup" and "of Synths" in Baskerville italic for the intro, "and a
  slice of pie" under them, and the whole name small for the panel's head.

  python3 instruments/damnfine/art/make_art.py   # -> instruments/damnfine/damnfine_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
W, H, NC = 360, 240, 16
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5
SUPP = "/System/Library/Fonts/Supplemental/"
# places in the painting (360 x 240), read off art_preview.png
SPOTS = {
    "FLOOR_Y": 146,                             # the floor's far edge
    "CHAIR_Y": 102,                             # the chairs' backs start here: no draft below it on them
    "CHL_X0": 100, "CHL_X1": 160,               # the left chair
    "CHR_X0": 202, "CHR_X1": 262,               # the right chair
    "TABLE_X": 179, "TABLE_Y": 122,             # the side table's top, its middle
    "LAMP_X": 298, "LAMP_Y": 60,                # the lamp's shade
    "GAP_X": 181, "GAP_Y": 60,                  # the dark gap in the curtains at the back
}


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def picture():
    src = Image.open(HERE / "redroom_source.png").convert("RGB")
    img = src.resize((W, H), Image.LANCZOS)
    a = np.array(img).astype(float)
    q = img.quantize(colors=NC, method=Image.Quantize.MEDIANCUT, kmeans=8, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[: NC * 3]).reshape(NC, 3).astype(float)
    nudge = np.tile(BAYER, (H // 4 + 1, W // 4 + 1))[:H, :W, None] * 18.0
    d = (((a + nudge)[:, :, None, :] - pal[None, None]) ** 2).sum(-1)
    px = d.argmin(-1).astype(np.uint8)
    lum = pal @ np.array([0.3, 0.59, 0.11])
    order = np.argsort(lum)
    remap = np.zeros(NC, np.uint8)
    remap[order] = np.arange(NC)
    px = remap[px]
    pal = pal[order]
    red = gold = cream = 0
    for i, (r, g, b) in enumerate(pal):
        if r > 70 and r > 2.2 * g and r > 2.2 * b:
            red |= 1 << i                       # the velvet
        elif r > 150 and g > 90 and b < 0.7 * r:
            gold |= 1 << i                      # the lamp, its light, the brass
        elif r > 150 and g > 130 and b > 100:
            cream |= 1 << i                     # the floor's white, the marble
    return px, pal, red, gold, cream


def mask(text, size, font, index, track=0):
    f = ImageFont.truetype(SUPP + font, size, index=index)
    w = sum(f.getlength(c) for c in text) + track * (len(text) - 1) + size
    im = Image.new("L", (int(w) * 2, size * 3), 0)
    dr = ImageDraw.Draw(im)
    x = size // 2
    for c in text:
        dr.text((x, size // 2), c, font=f, fill=255)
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
    px, pal, red, gold, cream = picture()
    # Baskerville.ttc: 0 regular, 1 italic, 2 semibold, 3 semibold italic, 4 bold, 5 bold italic
    t1 = fit(mask("A Damn Fine Cup", 30, "Baskerville.ttc", 3), 226)
    t2 = fit(mask("of Synths", 30, "Baskerville.ttc", 3), 226)
    sub = fit(mask("and a slice of pie", 20, "Baskerville.ttc", 1, track=1), 200)
    head = fit(mask("A Damn Fine Cup of Synths", 30, "Baskerville.ttc", 3), 226)
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* A DAMN FINE CUP OF SYNTHS's pictures, made by art/make_art.py from art/redroom_source.png (painted with",
        " * ChatGPT's image generator) and macOS's Baskerville: do not edit. The painting, 360 x 240 in",
        " * 16 colours (two pixels a byte, the left one in the high nibble), the darkest colour first; ART_RED marks its",
        " * reds, ART_GOLD its golds, ART_CREAM its creams (bit i colour i); places in it; the titles as 16-level alpha. */",
        f"#define ART_W {W}", f"#define ART_H {H}",
        f"#define ART_RED 0x{red:04X}u", f"#define ART_GOLD 0x{gold:04X}u", f"#define ART_CREAM 0x{cream:04X}u",
        *(f"#define {k} {v}" for k, v in SPOTS.items()),
        "static const uint8_t ART_RGB[16][3] = {" + ", ".join("{%d, %d, %d}" % tuple(int(v) for v in c) for c in pal) + "};",
    ]
    emit(out, "ART_PX", px)
    for nm, m in (("TTL1", t1), ("TTL2", t2), ("TSUB", sub), ("THEAD", head)):
        out += [f"#define {nm}_W {m.shape[1]}", f"#define {nm}_H {m.shape[0]}"]
        emit(out, nm, m)
    (HERE.parent / "damnfine_art.h").write_text("\n".join(out) + "\n")
    prev = pal[px].astype(np.uint8)
    Image.fromarray(prev).resize((W * 3, H * 3), Image.NEAREST).save(HERE / "art_preview.png")
    ms = [t1, t2, sub, head]
    t = np.zeros((sum(m.shape[0] + 4 for m in ms), 240), np.uint8)
    y = 0
    for m in ms:
        t[y:y + m.shape[0], :m.shape[1]] = m
        y += m.shape[0] + 4
    Image.fromarray(t * 17).resize((480, t.shape[0] * 2), Image.NEAREST).save(HERE / "title_preview.png")
    print("palette:", [tuple(int(v) for v in c) for c in pal])
    print(f"red {red:016b} gold {gold:016b} cream {cream:016b}")
    print("titles:", [m.shape for m in ms])


if __name__ == "__main__":
    main()
