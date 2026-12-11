#!/usr/bin/env python3
"""Turns the night street (painted with ChatGPT's image generator) into carpenterian_art.h: what CARPENTERIAN draws.

- the painting, 360 x 240 in 16 colours, four bits a pixel (43 KB in the module's flash, read in place), with two
  masks of its palette: the warm lights (the windows, the lamp, its pool on the street) and the moon, which the
  module lights with what you play;
- the titles in Optima Bold (the nearest Mac font to the glyphic serifs of those late-seventies title cards), as
  16-level alpha masks: CARPENTERIAN big for the intro, small for the panel's head, and the line under it;
- a 64 x 64 tile of smooth noise that wraps, the fog the module drifts over the street.

  python3 instruments/carpenterian/art/make_art.py   # -> instruments/carpenterian/carpenterian_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
W, H, NC = 360, 240, 16
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5
FONT = "/System/Library/Fonts/Optima.ttc"
FOG_N = 64
MOON = {"MOON_X0": 262, "MOON_Y0": 28, "MOON_X1": 314, "MOON_Y1": 70}   # the moon's box, read off art_preview.png


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def picture():
    src = Image.open(HERE / "night_source.png").convert("RGB")
    img = src.resize((W, H), Image.LANCZOS)
    a = np.array(img).astype(float)
    q = img.quantize(colors=NC, method=Image.Quantize.MEDIANCUT, kmeans=6, dither=Image.Dither.NONE)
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
    lum = lum[order]
    warm = 0
    for i, (r, g, b) in enumerate(pal):
        if r > b + 50 and lum[i] > 85:
            warm |= 1 << i                      # the windows, the lamp, the light it throws
    return px, pal, warm


def mask(text, size, index=1, track=0):
    f = ImageFont.truetype(FONT, size, index=index)
    w = sum(f.getbbox(c)[2] - f.getbbox(c)[0] for c in text) + track * (len(text) - 1) + 40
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
    q = np.clip((a.astype(float) / 255.0 * 15.0 + 0.5).astype(int), 0, 15).astype(np.uint8)
    return q


def fog():
    rng = np.random.default_rng(1978)
    n = rng.standard_normal((FOG_N, FOG_N))
    k = np.fft.fftfreq(FOG_N)
    kk = np.sqrt(k[:, None] ** 2 + k[None, :] ** 2)
    spec = np.fft.fft2(n) * np.exp(-(kk / 0.07) ** 2)          # smooth, and it wraps by construction
    f = np.real(np.fft.ifft2(spec))
    f = (f - f.min()) / (f.max() - f.min())
    return np.clip((f * 15.99).astype(int), 0, 15).astype(np.uint8)


def emit(out, name, a):
    packed = (a[:, 0::2] << 4 | a[:, 1::2]).astype(np.uint8).ravel()
    out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")


def main():
    px, pal, warm = picture()
    big = mask("CARPENTERIAN", 34, track=3)
    if big.shape[1] > 232:
        big = np.array(Image.fromarray(big * 17).resize((232, int(big.shape[0] * 232 / big.shape[1])), Image.LANCZOS)) // 17
        big = big.astype(np.uint8)
    head = mask("CARPENTERIAN", 17, track=1)
    sub = mask("SYNTHESIZER  FOR  THE  NIGHT", 13, index=0, track=1)
    fg = fog()
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* CARPENTERIAN's pictures, made by art/make_art.py from art/night_source.png (drawn with ChatGPT's image",
        " * generator) and Optima Bold: do not edit. The street, 360 x 240 in 16 colours (two pixels a byte, the left one",
        " * in the high nibble), the darkest colour first; ART_WARM marks its warm lights' colours (bit i colour i); the",
        " * the moon's box; the titles as 16-level alpha, packed the same way; FOG, a 64 x 64 tile of smooth noise that wraps. */",
        f"#define ART_W {W}", f"#define ART_H {H}",
        f"#define ART_WARM 0x{warm:04X}u", *(f"#define {k} {v}" for k, v in MOON.items()),
        "static const uint16_t ART_PAL[16] = {" + ", ".join(f"0x{rgb565(*c):04X}" for c in pal) + "};",
        "static const uint8_t ART_RGB[16][3] = {" + ", ".join("{%d, %d, %d}" % tuple(int(v) for v in c) for c in pal) + "};",
    ]
    emit(out, "ART_PX", px)
    for nm, m in (("TBIG", big), ("THEAD", head), ("TSUB", sub)):
        out += [f"#define {nm}_W {m.shape[1]}", f"#define {nm}_H {m.shape[0]}"]
        emit(out, nm, m)
    out.append(f"#define FOG_N {FOG_N}")
    emit(out, "FOG", fg)
    (HERE.parent / "carpenterian_art.h").write_text("\n".join(out) + "\n")
    prev = Image.fromarray(pal[px].astype(np.uint8))
    prev.save(HERE / "art_preview.png")
    Image.fromarray((big * 17).astype(np.uint8)).save(HERE / "title_preview.png")
    print("palette:", [tuple(int(v) for v in c) for c in pal])
    print(f"warm {warm:016b}  big {big.shape} head {head.shape} sub {sub.shape}")


if __name__ == "__main__":
    main()
