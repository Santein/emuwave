#!/usr/bin/env python3
"""Turns HERO'S JOURNEY's paintings (made with ChatGPT's image generator) into herosjourney_art.h, what the module draws.

  - the page: 240 x 240, vellum and its ivy, in 16 colours, run-length coded a row at a time
  - the twelve miniatures: 168 x 112 in 16 colours each, two pixels a byte; and which of those colours are the gold leaf
  - the beasts of the margins: twelve musicians, the rabbit knight and the snail, each in 15 colours and transparent
  - the blackletter: KaTeX Fraktur Bold (SIL Open Font License 1.1), the letters the titles use, two bits a pixel

  python3 instruments/herosjourney/art/make_art.py     # -> ../herosjourney_art.h, art_preview.png
"""
import colorsys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage

HERE = Path(__file__).resolve().parent
MW, MH, NC = 168, 112, 16
VELLUM = (236, 220, 184)
BEASTS = ["ape", "hare", "donkey", "geese", "dog", "fox", "owl", "pig", "lion", "goat", "bear", "cat"]
CW, CH = 52, 48
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.5


def rgb565(c):
    return ((int(c[0]) & 0xF8) << 8) | ((int(c[1]) & 0xFC) << 3) | (int(c[2]) >> 3)


def quant(a, n, dither=0.0):
    """a (h, w, 3) floats -> indices, palette, darkest first"""
    q = Image.fromarray(a.clip(0, 255).astype(np.uint8)).quantize(colors=n, method=Image.Quantize.MEDIANCUT, kmeans=8,
                                                                 dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[: n * 3], float).reshape(-1, 3)
    pal = pal[np.argsort(pal @ np.array([0.3, 0.59, 0.11]))]
    h, w = a.shape[:2]
    nudge = np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w, None] * dither
    return (((a + nudge)[:, :, None, :] - pal[None, None]) ** 2).sum(-1).argmin(-1).astype(np.uint8), pal


def is_gold(c):
    h, s, v = colorsys.rgb_to_hsv(*(x / 255 for x in c))
    return 0.095 < h < 0.15 and s > 0.5 and v > 0.55


def pack4(px):
    if px.shape[1] & 1:
        px = np.pad(px, ((0, 0), (0, 1)))
    return (px[:, 0::2] << 4 | px[:, 1::2]).astype(np.uint8).ravel()


def carr(name, data, typ="uint8_t", per=24):
    out = [f"static const {typ} {name}[{len(data)}] = {{"]
    f = "0x{:04X}" if typ == "uint16_t" else "0x{:02X}" if typ == "uint8_t" else "{}"
    out += ["    " + ",".join(f.format(int(v)) for v in data[i:i + per]) + "," for i in range(0, len(data), per)]
    return out + ["};"]


def pal_line(pal, n=16):
    p = [rgb565(c) for c in pal] + [0] * n
    return "{" + ", ".join(f"0x{v:04X}" for v in p[:n]) + "}"


def miniature(k):
    im = Image.open(HERE / f"m{k:02}_source.png").convert("RGB")
    im = im.resize((MW, MH), Image.LANCZOS)
    a = np.array(im, float)
    a = (a - 128) * 1.08 + 134                  # a little more light: the panel is small
    return quant(a, NC, 10.0)


def cutout(img, box):
    """the figure in a cell of a magenta sheet: rgb, alpha (0..1), trimmed"""
    a = np.array(img.crop(box).convert("RGB"), float)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    m = np.clip((np.minimum(r, b) - g - 60) / 100.0, 0, 1)      # how magenta
    al = 1 - m
    lab, n = ndimage.label(al > 0.6)            # only the figure itself, not a neighbour's crumbs
    if n > 1:
        size = ndimage.sum(al > 0.6, lab, range(1, n + 1))
        keep = np.isin(lab, 1 + np.where(size > size.max() * 0.03)[0])
        al = al * ndimage.binary_dilation(keep, iterations=3)
    ys, xs = np.where(al > 0.6)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return a[y0:y1, x0:x1], al[y0:y1, x0:x1]


def sprite(img, box, w, h, flip=False):
    """fitted in w x h, standing on its bottom row"""
    rgb, al = cutout(img, box)
    s = min(w / rgb.shape[1], h / rgb.shape[0])
    nw, nh = max(1, round(rgb.shape[1] * s)), max(1, round(rgb.shape[0] * s))
    pre = Image.fromarray(np.dstack([(rgb * al[..., None]), al * 255]).astype(np.uint8), "RGBA").resize((nw, nh), Image.BOX)
    p = np.array(pre, float)
    al2 = p[..., 3:] / 255
    col = p[..., :3] / np.maximum(al2, 0.02)
    if flip:
        col, al2 = col[:, ::-1], al2[:, ::-1]
    solid = al2[..., 0] > 0.5
    pts = col[solid].reshape(-1, 1, 3)
    _, pal = quant(pts, 15)
    d = ((col[:, :, None, :] - pal[None, None]) ** 2).sum(-1).argmin(-1) + 1
    d[~solid] = 0
    out = np.zeros((h, w), np.uint8)
    x0 = (w - nw) // 2
    out[h - nh:, x0:x0 + nw] = d
    return out, np.vstack([[0, 0, 0], pal])


def page():
    im = Image.open(HERE / "page_source.png").convert("RGB").resize((240, 240), Image.LANCZOS)
    a = np.array(im, float)
    # flat vellum wherever the parchment is bare: text and beasts are drawn on that one colour
    sat = a.max(-1) - a.min(-1)
    bare = (sat < 75) & (a.min(-1) > 150)
    a[bare] = VELLUM
    yy, xx = np.mgrid[:240, :240]
    a[(xx > 33) & (yy > 19) & ~((xx > 213) & (yy < 156))] = VELLUM       # the middle is the module's
    a[(xx > 28) & (yy > 156)] = VELLUM
    a[(xx > 105) & (yy > 84)] = VELLUM
    a[(xx > 108) & (yy < 41)] = VELLUM
    px, pal = quant(a, NC)
    v = ((pal - np.array(VELLUM)) ** 2).sum(-1)
    pal[v < 60 ** 2] = VELLUM                   # the shades of bare parchment are one
    px[v[px] < 60 ** 2] = v.argmin()
    rle = []
    for row in px:
        i = 0
        while i < 240:
            j = i
            while j < 240 and row[j] == row[i] and j - i < 256:
                j += 1
            n = j - i
            if n < 16:
                rle.append(int(row[i]) << 4 | n)             # colour, 1..15
            else:
                rle += [int(row[i]) << 4, n - 1]             # colour, 0: a byte more, the length less one
            i = j
    return px, pal, rle


def glyphs(size, chars, name):
    f = ImageFont.truetype(str(HERE / "KaTeX_Fraktur-Bold.ttf"), size)
    asc, desc = f.getmetrics()
    top = min(f.getbbox(c)[1] for c in chars if c != " ")
    bot = max(f.getbbox(c)[3] for c in chars if c != " ")
    h, bits, off, adv, wid, lsb = bot - top, [], [], [], [], []
    for c in chars:
        x0, _, x1, _ = f.getbbox(c)
        w = max(0, x1 - x0)
        off.append(len(bits))
        adv.append(round(f.getlength(c)))
        wid.append(w)
        lsb.append(x0)
        if not w or c == " ":
            wid[-1] = 0
            continue
        im = Image.new("L", (w, h))
        ImageDraw.Draw(im).text((-x0, -top), c, fill=255, font=f)
        v = np.minimum(3, (np.array(im, float) / 255 * 3.6).astype(int))
        v = np.pad(v, ((0, 0), (0, -w % 4)))
        bits += list((v[:, 0::4] << 6 | v[:, 1::4] << 4 | v[:, 2::4] << 2 | v[:, 3::4]).ravel())
    n = name
    out = [f"#define {n}_H {h}", f"#define {n}_N {len(chars)}",
           f'static const char {n}_CH[] = "{"".join(chars)}";']
    out += carr(f"{n}_OFF", off, "uint16_t") + carr(f"{n}_ADV", adv) + carr(f"{n}_W", wid) + carr(f"{n}_LSB", lsb, "int8_t")
    out += carr(f"{n}_PX", bits)
    return out, len(bits)


def main():
    out = ["/* SPDX-License-Identifier: GPL-3.0-only */",
           "/* HERO'S JOURNEY's page, miniatures, beasts and blackletter. Made by art/make_art.py from the paintings in art/",
           " * (painted with ChatGPT's image generator) and KaTeX Fraktur (SIL OFL 1.1): do not edit. */",
           f"#define MINI_W {MW}", f"#define MINI_H {MH}", f"#define BEAST_W {CW}", f"#define BEAST_H {CH}"]
    size = 0
    pg, ppal, rle = page()
    out.append("static const uint16_t PAGE_PAL[16] = " + pal_line(ppal) + ";")
    out += carr("PAGE_RLE", rle)
    size += len(rle)
    prev = Image.new("RGB", (240 + MW * 4, max(240 + 160, MH * 3)), VELLUM)
    prev.paste(Image.fromarray(ppal[pg].astype(np.uint8)), (0, 0))

    minis = [miniature(k) for k in range(1, 13)]
    out.append("static const uint16_t MINI_PAL[12][16] = {")
    out += ["    " + pal_line(p) + "," for _, p in minis] + ["};"]
    out.append("static const uint16_t MINI_GOLD[12] = {" + ", ".join(
        f"0x{sum(1 << i for i, c in enumerate(p) if is_gold(c)):04X}" for _, p in minis) + "};")
    out.append(f"static const uint8_t MINI_PX[12][{MW * MH // 2}] = {{")
    for i, (px, pal) in enumerate(minis):
        d = pack4(px)
        size += len(d)
        out.append("{")
        out += [",".join(f"0x{v:02X}" for v in d[j:j + 24]) + "," for j in range(0, len(d), 24)]
        out.append("},")
        prev.paste(Image.fromarray(pal[px].astype(np.uint8)), (240 + (i % 4) * MW, (i // 4) * MH))
    out.append("};")

    sheet = Image.open(HERE / "creatures_source.png")
    w4, h3 = sheet.width / 4, sheet.height / 3
    joust = Image.open(HERE / "joust_source.png")
    sp = [sprite(sheet, (int(i % 4 * w4), int(i // 4 * h3), int((i % 4 + 1) * w4), int((i // 4 + 1) * h3)), CW, CH)
          for i in range(12)]
    kn = sprite(joust, (0, 0, joust.width // 2, joust.height), 64, 46)
    sn = sprite(joust, (joust.width // 2, 0, joust.width, joust.height), 46, 32)
    out.append("static const uint16_t BEAST_PAL[12][16] = {")
    out += ["    " + pal_line(p) + f",   /* {n} */" for (_, p), n in zip(sp, BEASTS)] + ["};"]
    out.append(f"static const uint8_t BEAST_PX[12][{CW * CH // 2}] = {{")
    for i, (px, pal) in enumerate(sp):
        d = pack4(px)
        size += len(d)
        out += ["{"] + [",".join(f"0x{v:02X}" for v in d[j:j + 24]) + "," for j in range(0, len(d), 24)] + ["},"]
        c = pal[px]
        c[px == 0] = VELLUM
        prev.paste(Image.fromarray(c.astype(np.uint8)), ((i % 4) * CW, 240 + (i // 4) * CH))
    out.append("};")
    for n, (px, pal), x in (("KNIGHT", kn, 240), ("SNAIL", sn, 310)):
        d = pack4(px)
        size += len(d)
        out += [f"#define {n}_W {px.shape[1]}", f"#define {n}_H {px.shape[0]}",
                f"static const uint16_t {n}_PAL[16] = " + pal_line(pal) + ";"] + carr(f"{n}_PX", d)
        c = pal[px]
        c[px == 0] = VELLUM
        prev.paste(Image.fromarray(c.astype(np.uint8)), (x, 345))
    letters = sorted(set("Ordinary World The Call The Refusal The Mentor The Threshold The Trials The Cave The Ordeal "
                         "The Reward The Road Back Resurrection The Return User 1234 IVX."))
    g, n = glyphs(20, letters, "FRK")
    out += g
    size += n
    g, n = glyphs(40, sorted(set("Hero's Journey")), "BIG")
    out += g
    size += n
    (HERE.parent / "herosjourney_art.h").write_text("\n".join(out) + "\n")
    prev.save(HERE / "art_preview.png")
    print(f"herosjourney_art.h: {size / 1024:.0f} KB of pixels (the page {len(rle)} bytes)")


if __name__ == "__main__":
    main()
