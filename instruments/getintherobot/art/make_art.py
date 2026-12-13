#!/usr/bin/env python3
"""Makes getintherobot_art.h: the lettering GET IN THE ROBOT, SHINJI draws (everything else is drawn in code).

Futura Condensed ExtraBold, each word as a 16-level alpha mask and a second mask a few pixels fatter (its black
outline), with where each letter starts:
- GET IN / THE ROBOT, / SHINJI, the opening's three stamps;
- the digits 0-9 and %, big, for the sync ratio (a glyph is one "letter" of the word);
- SYNC, POWER, NO POWER, BERSERK and the panel's head.

  python3 instruments/getintherobot/art/make_art.py   # -> getintherobot_art.h, art/title_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
FUTURA = "/System/Library/Fonts/Supplemental/Futura.ttc"
COND = 4                                        # Condensed ExtraBold


def render(text, size, track=0, pad=4, grow=0):
    f = ImageFont.truetype(FUTURA, size, index=COND)
    w = int(sum(f.getlength(c) for c in text) + track * (len(text) - 1)) + 2 * pad + 2 * grow + 8
    im = Image.new("L", (w, size * 2), 0)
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
    return q(a), q(o), [max(0, int(s - x0)) for s in starts]


def emit(out, name, a):
    packed = (a[:, 0::2] << 4 | a[:, 1::2]).astype(np.uint8).ravel()
    out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")


def word(out, name, text, size, track=0, grow=3, glyphs=False):
    a, o, st = render(text, size, track=track, grow=grow)
    if glyphs:                                  # each glyph from its own left edge: digits sit in fixed cells
        st = [max(0, s - grow) for s in st]
    st = st + [a.shape[1]]
    out += [f"#define {name}_W {a.shape[1]}", f"#define {name}_H {a.shape[0]}", f"#define {name}_N {len(text)}",
            f"static const uint16_t {name}_X[{len(st)}] = {{{', '.join(map(str, st))}}};"]
    emit(out, name + "_FILL", a)
    emit(out, name + "_INK", o)
    return a, o


def main():
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* GET IN THE ROBOT, SHINJI's lettering, made by art/make_art.py from Futura Condensed ExtraBold: do not edit.",
        " * Each word: _FILL its letters and _INK the same a few pixels fatter (the outline), 16-level alpha, two pixels",
        " * a byte (the left one in the high nibble); _X where each letter starts, then the width. */",
    ]
    shown = [
        word(out, "W_GETIN", "GET IN", 41, track=3, grow=3),
        word(out, "W_ROBOT", "THE ROBOT,", 41, track=3, grow=3),
        word(out, "W_SHINJI", "SHINJI", 74, track=4, grow=4),
        word(out, "W_DIG", "0123456789%", 46, track=6, grow=2, glyphs=True),
        word(out, "W_SYNC", "SYNC", 15, track=2, grow=1),
        word(out, "W_POWER", "POWER", 15, track=2, grow=1),
        word(out, "W_NOPOWER", "NO POWER", 40, track=3, grow=3),
        word(out, "W_BERSERK", "BERSERK", 36, track=3, grow=3),
        word(out, "W_HEAD", "GET IN THE ROBOT", 12, track=1, grow=1),
    ]
    (HERE.parent / "getintherobot_art.h").write_text("\n".join(out) + "\n")
    hh = sum(a.shape[0] + 6 for a, _ in shown)
    im = np.zeros((hh, 260, 3), np.uint8) + np.array([10, 10, 26], np.uint8)
    y = 0
    for a, o in shown:
        h, w = a.shape
        x = max(0, (260 - w) // 2)
        w = min(w, 260)
        reg = im[y:y + h, x:x + w].astype(float)
        ink, fill = o[:, :w, None] / 15.0, a[:, :w, None] / 15.0
        reg = reg * (1 - ink) + np.array([0, 0, 0]) * ink
        reg = reg * (1 - fill) + np.array([255, 120, 0]) * fill
        im[y:y + h, x:x + w] = reg.astype(np.uint8)
        y += h + 6
    Image.fromarray(im).resize((520, hh * 2), Image.NEAREST).save(HERE / "title_preview.png")
    print([a.shape for a, _ in shown])


if __name__ == "__main__":
    main()
