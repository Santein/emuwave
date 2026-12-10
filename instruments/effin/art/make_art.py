#!/usr/bin/env python3
"""Turns the guitar painting of the Money For Nothing visual into effin_art.h: what EFFIN GUITARS draws on the FM-1.

The painting (guitar.png, flat posterised areas) goes down to 360 x 240 in 16 colours, four bits a pixel, so it
lives in the module's flash (43 KB) and the FM-1 reads it in place. As in the video, the colours are grouped into
"zones" that light up in neon, the darkest one (the background) never; the points with the strongest edges are where
the electric arcs jump between.

  python3 instruments/effin/art/make_art.py      # -> instruments/effin/effin_art.h, art/art_preview.png
"""
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
W, H, NC, NZ, NE = 360, 240, 16, 6, 480


def rgb565(r, g, b):
    return ((int(r) & 0xF8) << 8) | ((int(g) & 0xFC) << 3) | (int(b) >> 3)


def kmeans(x, k, w, it=30, seed=1):
    rng = np.random.default_rng(seed)
    c = x[rng.choice(len(x), k, replace=False, p=w / w.sum())].astype(float)
    for _ in range(it):
        d = ((x[:, None, :] - c[None]) ** 2).sum(-1)
        lab = d.argmin(1)
        for j in range(k):
            m = lab == j
            if m.any():
                c[j] = (x[m] * w[m, None]).sum(0) / w[m].sum()
    return c, lab


def neon(r, g, b):
    """the zone's colour lit: its hue, saturated and bright (greys become cyan), as the video's boostCol"""
    mx, mn = max(r, g, b), min(r, g, b)
    h = 0.0
    if mx != mn:
        d = mx - mn
        h = ((g - b) / d) % 6 if mx == r else (b - r) / d + 2 if mx == g else (r - g) / d + 4
        h *= 60
    sat = (mx - mn) / mx if mx else 0
    if sat < 0.18:
        h = (h + 200) % 360
    import colorsys
    rr, gg, bb = colorsys.hls_to_rgb(h / 360, 0.70 if sat < 0.18 else 0.62, 1.0)
    return rr * 255, gg * 255, bb * 255


def main():
    src = Image.open(HERE / "guitar_source.png").convert("RGB")
    img = src.resize((W, H), Image.LANCZOS)
    q = img.quantize(colors=NC, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE)
    pal = np.array(q.getpalette()[: NC * 3]).reshape(NC, 3)
    px = np.array(q, dtype=np.uint8)
    # a mode filter: the lone pixels go, the areas stay flat (the painting's look)
    p2 = px.copy()
    for y in range(1, H - 1):
        for x in range(1, W - 1):
            win = px[y - 1:y + 2, x - 1:x + 2].ravel()
            cnt = np.bincount(win, minlength=NC)
            b = cnt.argmax()
            if cnt[b] > cnt[px[y, x]]:
                p2[y, x] = b
    px = p2
    counts = np.bincount(px.ravel(), minlength=NC).astype(float) + 1
    # the zones: the palette's colours grouped by colour; the darkest group is the background (zone 0)
    cz, lab = kmeans(pal.astype(float), NZ, counts)
    lum = 0.3 * cz[:, 0] + 0.59 * cz[:, 1] + 0.11 * cz[:, 2]
    order = np.argsort(lum)                     # darkest first
    zone_of = np.zeros(NC, dtype=int)
    for zi, j in enumerate(order):
        zone_of[lab == j] = zi
    neons = [neon(*cz[j]) for j in order]
    # the edge points: strong luminance edges, brighter ones first (the video's edgePts)
    L = (0.3 * pal[px][..., 0] + 0.59 * pal[px][..., 1] + 0.11 * pal[px][..., 2]) / 255.0
    gx = np.zeros_like(L); gy = np.zeros_like(L)
    gx[:, 1:-1] = L[:, 2:] - L[:, :-2]
    gy[1:-1, :] = L[2:, :] - L[:-2, :]
    m = np.hypot(gx, gy) * (0.4 + L)
    m[:3, :] = m[-3:, :] = 0; m[:, :3] = m[:, -3:] = 0
    pts = []
    taken = np.zeros((H // 4 + 1, W // 4 + 1), bool)    # spread them: one point in a 4 x 4 cell
    for i in np.argsort(-m.ravel()):
        y, x = divmod(int(i), W)
        if taken[y // 4, x // 4]:
            continue
        taken[y // 4, x // 4] = True
        pts.append((x, y))
        if len(pts) == NE:
            break
    rng = np.random.default_rng(7)
    rng.shuffle(pts)

    packed = (px[:, 0::2] << 4 | px[:, 1::2]).astype(np.uint8).ravel()
    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */",
        "/* EFFIN GUITARS' picture: the guitar of the Money For Nothing visual, 360 x 240 in 16 colours (two pixels a",
        " * byte, the left one in the high nibble), the zones that light up, their neon, and the edge points the arcs",
        " * jump between. Made by art/make_art.py from art/guitar_source.png: do not edit. */",
        f"#define ART_W {W}", f"#define ART_H {H}", f"#define ART_NZ {NZ}", f"#define ART_NE {NE}",
        "static const uint16_t ART_PAL[16] = {" + ", ".join(f"0x{rgb565(*c):04X}" for c in pal) + "};",
        "static const uint8_t ART_ZONE[16] = {" + ", ".join(str(z) for z in zone_of) + "};",
        "static const uint16_t ART_NEON[ART_NZ] = {" + ", ".join(f"0x{rgb565(*c):04X}" for c in neons) + "};",
        "static const uint16_t ART_EX[ART_NE] = {" + ", ".join(str(p[0]) for p in pts) + "};",
        "static const uint8_t ART_EY[ART_NE] = {" + ", ".join(str(p[1]) for p in pts) + "};",
        "static const uint8_t ART_PX[ART_W * ART_H / 2] = {",
    ]
    for i in range(0, len(packed), 24):
        out.append("    " + ",".join(f"0x{v:02X}" for v in packed[i:i + 24]) + ",")
    out.append("};")
    (HERE.parent / "effin_art.h").write_text("\n".join(out) + "\n")
    Image.fromarray(pal[px].astype(np.uint8)).save(HERE / "art_preview.png")
    zimg = np.array(neons)[zone_of[px]].astype(np.uint8)
    Image.fromarray(zimg).save(HERE / "art_zones.png")
    print("zones per colour:", zone_of.tolist(), "pixels per zone:",
          [int((zone_of[px] == z).sum()) for z in range(NZ)])


if __name__ == "__main__":
    main()
