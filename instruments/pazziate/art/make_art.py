#!/usr/bin/env python3
"""Turns the painting of the gulf (made with ChatGPT's image generator) into pazziate_art.h: what PAZZIATE PAZZIA
draws.

- the painting, 360 x 240 in 16 colours, four bits a pixel (43 KB in the module's flash, read in place), with two
  masks of its palette: the hot colours (the bougainvillea, the sunset's reds), which the module pulses on the
  tammorra, and the warm ones (the lit windows, the boats' lanterns, their light on the water), which glow under the
  notes you play; the sea's box (where the light glints) and Vesuvius's crater (where it smokes);
- the title, "Pazziate Pazzia" over "Pazziatata", in Phosphate (a fairground poster's letters), each line as a
  16-level alpha mask with its outline and the column where each syllable starts: the intro drops the syllables in
  one by one, on the tarantella's eighths.

  python3 instruments/pazziate/art/make_art.py   # -> instruments/pazziate/pazziate_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
W, H, NC = 360, 240, 16
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5
SUPP = "/System/Library/Fonts/Supplemental/"
# read off art_preview.png (360 x 240): the sea, and Vesuvius's crater
BOXES = {"SEA_X0": 150, "SEA_Y0": 106, "SEA_X1": 345, "SEA_Y1": 194, "VES_X": 248, "VES_Y": 68}


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def picture():
    src = Image.open(HERE / "gulf_source.png").convert("RGB")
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
        if r > 120 and r > 1.6 * g and b > 0.7 * g:
            hot |= 1 << i                       # the bougainvillea's magentas and the sunset's reds
        elif r > 170 and g > 110 and b < 0.7 * r:
            warm |= 1 << i                      # the windows, the lanterns, their light on the water
    return px, pal, hot, warm


PHOS = ("Phosphate.ttc", 1)                     # Phosphate Solid: a fairground poster's letters


def line(text, syll, size, wmax):
    """a line of the title as 16-level alpha, its outline (the letters grown by 2 px), and where each syllable starts"""
    f = ImageFont.truetype(SUPP + PHOS[0], size, index=PHOS[1])
    w = int(f.getlength(text)) + size
    im = Image.new("L", (w, size * 2), 0)
    ImageDraw.Draw(im).text((size // 2, size // 3), text, font=f, fill=255)
    a = np.array(im)
    ys, xs = np.nonzero(a > 8)
    x0 = xs.min()
    a = a[ys.min():ys.max() + 1, x0:xs.max() + 1]
    cuts, acc = [], ""
    for sy in syll:
        cuts.append(size // 2 + f.getlength(acc) - x0)
        acc += sy
    k = min(1.0, wmax / a.shape[1])
    if k < 1.0:
        a = np.array(Image.fromarray(a).resize((int(a.shape[1] * k), int(a.shape[0] * k)), Image.LANCZOS))
        cuts = [c * k for c in cuts]
    a = np.pad(a, ((3, 3), (3, 3)))
    cuts = [int(round(c)) + 3 for c in cuts]
    if a.shape[1] % 2:
        a = np.pad(a, ((0, 0), (0, 1)))
    o = np.array(Image.fromarray(a).filter(ImageFilter.MaxFilter(5)))
    q = lambda m: np.clip((m.astype(float) / 255.0 * 15.0 + 0.5).astype(int), 0, 15).astype(np.uint8)
    return q(a), q(o), [max(0, c) for c in cuts]


def emit(out, name, a):
    packed = (a[:, 0::2] << 4 | a[:, 1::2]).astype(np.uint8).ravel()
    out.append(f"static const uint8_t {name}[{len(packed)}] = {{")
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")


def main():
    px, pal, hot, warm = picture()
    l1, o1, c1 = line("Pazziate Pazzià", ["Paz", "zia", "te ", "Paz", "zià"], 44, 226)
    l2, o2, c2 = line("Pazziatatà", ["Paz", "zia", "ta", "tà"], 64, 228)
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* PAZZIATE PAZZIA's pictures, made by art/make_art.py from art/gulf_source.png (painted with ChatGPT's",
        " * image generator) and macOS's Phosphate: do not edit. The painting, 360 x 240 in 16 colours (two pixels a byte,",
        " * the left one in the high nibble), the darkest colour first; ART_HOT marks its magentas and reds, ART_WARM its",
        " * golds (bit i colour i); the sea's box and the crater. The title's two lines as 16-level alpha, each with its",
        " * outline, packed the same, and the column where each syllable starts. */",
        f"#define ART_W {W}", f"#define ART_H {H}",
        f"#define ART_HOT 0x{hot:04X}u", f"#define ART_WARM 0x{warm:04X}u", *(f"#define {k} {v}" for k, v in BOXES.items()),
        "static const uint8_t ART_RGB[16][3] = {" + ", ".join("{%d, %d, %d}" % tuple(int(v) for v in c) for c in pal) + "};",
    ]
    emit(out, "ART_PX", px)
    for nm, m, o, c in (("L1", l1, o1, c1), ("L2", l2, o2, c2)):
        out += [f"#define {nm}_W {m.shape[1]}", f"#define {nm}_H {m.shape[0]}", f"#define {nm}_NS {len(c)}",
                f"static const uint8_t {nm}_CUT[{len(c) + 1}] = {{" + ", ".join(str(v) for v in c + [m.shape[1]]) + "};"]
        emit(out, nm, m)
        emit(out, nm + "_O", o)
    (HERE.parent / "pazziate_art.h").write_text("\n".join(out) + "\n")
    Image.fromarray(pal[px].astype(np.uint8)).save(HERE / "art_preview.png")
    t = np.zeros((l1.shape[0] + l2.shape[0] + 6, 240, 3), np.uint8)
    t[:] = (250, 200, 40)
    for (m, o, c, y, col) in ((l1, o1, c1, 0, (255, 255, 255)), (l2, o2, c2, l1.shape[0] + 6, (215, 30, 40))):
        x = (240 - m.shape[1]) // 2
        reg = t[y:y + m.shape[0], x:x + m.shape[1]].astype(float)
        a = o[:, :, None] / 15.0
        reg = reg * (1 - a) + np.array((20, 30, 90)) * a
        a = m[:, :, None] / 15.0
        reg = reg * (1 - a) + np.array(col) * a
        t[y:y + m.shape[0], x:x + m.shape[1]] = reg.astype(np.uint8)
        for cc in c:
            t[y:y + 3, x + cc] = (0, 160, 0)
    Image.fromarray(t).resize((480, t.shape[0] * 2), Image.NEAREST).save(HERE / "title_preview.png")
    print(f"hot {hot:016b} warm {warm:016b} l1 {l1.shape} {c1} l2 {l2.shape} {c2}")


if __name__ == "__main__":
    main()
