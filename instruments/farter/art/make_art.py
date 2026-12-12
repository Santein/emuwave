#!/usr/bin/env python3
"""Makes farter_art.h: the lettering HARDER BETTER FARTER STRONGER draws (the blobs themselves are drawn in code).

- FARTER, the big word, in New York Extra Large Black (a fat seventies serif), as a 16-level alpha mask and a second
  mask a few pixels fatter (its black outline), with where each letter starts, so the letters can hop one by one;
- HARDER, BETTER and STRONGER in Futura Condensed ExtraBold, the same way (fill and outline);
- FARTER small, for the panel's head.

  python3 instruments/farter/art/make_art.py   # -> instruments/farter/farter_art.h, art/title_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
SERIF = "/Library/Fonts/NewYorkExtraLarge-Black.otf"
FUTURA = "/System/Library/Fonts/Supplemental/Futura.ttc"


def render(text, font, size, index=0, track=0, pad=4, grow=0):
    """(fill, outline, letter starts): the word's alpha (0..15) and the same grown by `grow` pixels."""
    f = ImageFont.truetype(font, size, index=index)
    w = int(sum(f.getlength(c) for c in text) + track * (len(text) - 1)) + 2 * pad + 2 * grow + 8
    h = size * 2
    im = Image.new("L", (w, h), 0)
    dr = ImageDraw.Draw(im)
    x = pad + grow
    starts = []
    for c in text:
        starts.append(x)
        dr.text((x, size // 3), c, font=f, fill=255)
        x += f.getlength(c) + track
    a = np.array(im)
    o = np.array(im.filter(ImageFilter.MaxFilter(2 * grow + 1))) if grow else a
    o = np.maximum(o, a)
    ys, xs = np.nonzero(o > 8)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    a, o = a[y0:y1, x0:x1], o[y0:y1, x0:x1]
    if a.shape[1] % 2:
        a, o = np.pad(a, ((0, 0), (0, 1))), np.pad(o, ((0, 0), (0, 1)))
    q = lambda m: np.clip((m.astype(float) / 255.0 * 15.0 + 0.5).astype(int), 0, 15).astype(np.uint8)
    return q(a), q(o), [int(s - x0) for s in starts]


def fit(m, wmax):
    if m.shape[1] <= wmax:
        return m, 1.0
    s = wmax / m.shape[1]
    h = max(1, int(m.shape[0] * s))
    r = np.array(Image.fromarray((m * 17).astype(np.uint8)).resize((wmax, h), Image.LANCZOS)) // 17
    if r.shape[1] % 2:
        r = np.pad(r, ((0, 0), (0, 1)))
    return r.astype(np.uint8), s


def emit(out, name, a):
    packed = (a[:, 0::2] << 4 | a[:, 1::2]).astype(np.uint8).ravel()
    out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")


def word(out, name, text, font, size, wmax, index=0, track=0, grow=3):
    a, o, st = render(text, font, size, index=index, track=track, grow=grow)
    a2, s = fit(a, wmax)
    o2, _ = fit(o, wmax)
    st = [int(x * s) for x in st] + [a2.shape[1]]
    out += [f"#define {name}_W {a2.shape[1]}", f"#define {name}_H {a2.shape[0]}", f"#define {name}_N {len(text)}",
            f"static const uint8_t {name}_X[{len(st)}] = {{{', '.join(map(str, st))}}};"]
    emit(out, name + "_FILL", a2)
    emit(out, name + "_INK", o2)
    return a2, o2


def main():
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* HARDER BETTER FARTER STRONGER's lettering, made by art/make_art.py from New York Extra Large Black and",
        " * Futura: do not edit. Each word: _FILL its letters and _INK the same a few pixels fatter (the outline), 16-level",
        " * alpha, two pixels a byte (the left one in the high nibble); _X where each letter starts, then the width. */",
    ]
    shown = []
    shown.append(word(out, "W_FARTER", "FARTER", SERIF, 72, 228, track=1, grow=4))
    shown.append(word(out, "W_HARDER", "HARDER", FUTURA, 30, 160, index=4, track=2, grow=3))
    shown.append(word(out, "W_BETTER", "BETTER", FUTURA, 30, 160, index=4, track=2, grow=3))
    shown.append(word(out, "W_STRONGER", "STRONGER", FUTURA, 30, 180, index=4, track=2, grow=3))
    shown.append(word(out, "W_HEAD", "FARTER", SERIF, 20, 90, track=1, grow=1))
    (HERE.parent / "farter_art.h").write_text("\n".join(out) + "\n")
    # a preview: pink letters, black outline, on cream
    hh = sum(a.shape[0] + 6 for a, _ in shown)
    im = np.zeros((hh, 240, 3), np.uint8) + np.array([250, 244, 234], np.uint8)
    y = 0
    for a, o in shown:
        h, w = a.shape
        x = (240 - w) // 2
        reg = im[y:y + h, x:x + w].astype(float)
        ink, fill = o[..., None] / 15.0, a[..., None] / 15.0
        reg = reg * (1 - ink) + np.array([12, 12, 12]) * ink
        reg = reg * (1 - fill) + np.array([248, 140, 182]) * fill
        im[y:y + h, x:x + w] = reg.astype(np.uint8)
        y += h + 6
    Image.fromarray(im).resize((480, hh * 2), Image.NEAREST).save(HERE / "title_preview.png")
    print([a.shape for a, _ in shown])


if __name__ == "__main__":
    main()
