#!/usr/bin/env python3
"""Turns the Christmas village painting (made with ChatGPT's image generator) into hollyjolly_art.h: what HOLLY JOLLY
XMAS draws.

- the painting, 360 x 240 in 16 colours, four bits a pixel (43 KB in the module's flash, read in place), with two
  masks of its palette: the hot colours (the ribbons, the baubles, the berries), which the module pulses on the beat,
  and the warm ones (the lit windows, the tree's lights, the lamps, the moon), which glow under the notes you play;
  and the tree's star box (it flashes on the kick);
- the titles as 16-level alpha masks: "Holly Jolly" big in Snell Roundhand (a Christmas card's script) for the intro,
  XMAS in Bodoni under it, and HOLLY JOLLY XMAS small in Copperplate for the panel's head.

  python3 instruments/hollyjolly/art/make_art.py   # -> instruments/hollyjolly/hollyjolly_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
W, H, NC = 360, 240, 16
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5
SUPP = "/System/Library/Fonts/Supplemental/"
STAR = {"STAR_X0": 136, "STAR_Y0": 14, "STAR_X1": 176, "STAR_Y1": 52}   # the tree's star, read off art_preview.png


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def picture():
    src = Image.open(HERE / "village_source.png").convert("RGB")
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
    hot = warm = 0
    for i, (r, g, b) in enumerate(pal):
        if r > 100 and r > 2.5 * g and r > 2.5 * b:
            hot |= 1 << i                       # the reds: ribbons, baubles, berries
        if r > 170 and g > 110 and b < 0.75 * r:
            warm |= 1 << i                      # the golds: windows, lights, lamps, the moon
    return px, pal, hot, warm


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
    px, pal, hot, warm = picture()
    big = fit(mask("Holly Jolly", 64, "SnellRoundhand.ttc", 2), 226)
    sub = fit(mask("XMAS", 34, "Bodoni 72.ttc", 2, track=10), 140)
    head = fit(mask("HOLLY JOLLY XMAS", 19, "Copperplate.ttc", 2, track=1), 226)
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* HOLLY JOLLY XMAS's pictures, made by art/make_art.py from art/village_source.png (painted with ChatGPT's",
        " * image generator) and macOS's Snell Roundhand, Bodoni and Copperplate: do not edit. The painting, 360 x 240 in",
        " * 16 colours (two pixels a byte, the left one in the high nibble), the darkest colour first; ART_HOT marks its",
        " * reds, ART_WARM its golds (bit i colour i); the tree star's box; the titles as 16-level alpha, packed the same. */",
        f"#define ART_W {W}", f"#define ART_H {H}",
        f"#define ART_HOT 0x{hot:04X}u", f"#define ART_WARM 0x{warm:04X}u", *(f"#define {k} {v}" for k, v in STAR.items()),
        "static const uint16_t ART_PAL[16] = {" + ", ".join(f"0x{rgb565(*c):04X}" for c in pal) + "};",
        "static const uint8_t ART_RGB[16][3] = {" + ", ".join("{%d, %d, %d}" % tuple(int(v) for v in c) for c in pal) + "};",
    ]
    emit(out, "ART_PX", px)
    for nm, m in (("TBIG", big), ("TSUB", sub), ("THEAD", head)):
        out += [f"#define {nm}_W {m.shape[1]}", f"#define {nm}_H {m.shape[0]}"]
        emit(out, nm, m)
    (HERE.parent / "hollyjolly_art.h").write_text("\n".join(out) + "\n")
    Image.fromarray(pal[px].astype(np.uint8)).save(HERE / "art_preview.png")
    t = np.zeros((big.shape[0] + sub.shape[0] + head.shape[0] + 8, 240), np.uint8)
    t[:big.shape[0], :big.shape[1]] = big
    t[big.shape[0] + 4:big.shape[0] + 4 + sub.shape[0], :sub.shape[1]] = sub
    t[-head.shape[0]:, :head.shape[1]] = head
    Image.fromarray(t * 17).save(HERE / "title_preview.png")
    print("palette:", [tuple(int(v) for v in c) for c in pal])
    print(f"hot {hot:016b} warm {warm:016b} big {big.shape} sub {sub.shape} head {head.shape}")


if __name__ == "__main__":
    main()
