#!/usr/bin/env python3
"""The name on the panel, upright in a serif, as 4-bit alpha: ibiscus_logo.h"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
font = next(ImageFont.truetype(p, 60) for p in ("/System/Library/Fonts/Supplemental/Times New Roman.ttf",
            "/System/Library/Fonts/Supplemental/Didot.ttc") if Path(p).exists())
im = Image.new("L", (360, 120))
ImageDraw.Draw(im).text((16, 8), "Ibiscus", font=font, fill=255)
im = im.crop(im.getbbox()).rotate(90, expand=True)      # drawn large, then brought down: the thin strokes stay
im = im.resize((round(im.width * 44 / im.height), 44), Image.LANCZOS)
im = im.point(lambda v: min(255, int(v * 1.6)))
w, h = im.size
px = [im.getpixel((x, y)) >> 4 for y in range(h) for x in range(w)]
out = [f"/* made by art/make_logo.py */\n#define LOGO_W {w}\n#define LOGO_H {h}\nstatic const uint8_t LOGO[{len(px)}] = {{"]
out += ["    " + ", ".join(map(str, px[i:i + 32])) + "," for i in range(0, len(px), 32)]
(Path(__file__).parents[1] / "ibiscus_logo.h").write_text("\n".join(out) + "\n};\n")
print(w, h)
