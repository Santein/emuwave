"""The repo's social preview (GitHub lists and link previews): docs/media/social.png, 1280x640.
Run: python3 docs/media/make_social.py"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter

root = Path(__file__).resolve().parents[2]
W, H = 1280, 640
img = Image.new("RGB", (W, H), "#0a0a0c")
glow = Image.new("RGB", (W, H), "#0a0a0c")
d = ImageDraw.Draw(glow)
d.ellipse((-300, -420, 900, 420), fill="#1d1f26")
img = Image.blend(img, glow.filter(ImageFilter.GaussianBlur(160)), 1.0)

icon = Image.open(root / "native/icon/icon_1024.png").crop((100, 100, 924, 924)).resize((250, 250), Image.LANCZOS)
img.paste(icon, (70, 70), icon)

def font(path, size, index=0):
    return ImageFont.truetype(path, size, index=index)
title = font("/System/Library/Fonts/Avenir Next.ttc", 104, 0)   # Bold
sub = font("/System/Library/Fonts/Avenir Next.ttc", 30, 5)      # Medium
small = font("/System/Library/Fonts/Avenir Next.ttc", 24, 5)
d = ImageDraw.Draw(img)
x = 365
# spaced capitals, like the app's header
cx = x
for ch in "EMUWAVE":
    d.text((cx, 92), ch, font=title, fill="#e9ebf1")
    cx += d.textlength(ch, font=title) + 14
d.text((x + 4, 222), "The FM-1 sound station: 39 synths on the real firmware", font=sub, fill="#7b93ff")
d.text((x + 4, 266), "Mac app  ·  browser  ·  Akai MPK Mini", font=small, fill="#80848f")

shots = ["citypop", "effin", "gigique", "robotique", "fm106", "prophet"]
size, gap = 172, 22
total = len(shots) * size + (len(shots) - 1) * gap
sx = (W - total) // 2
for i, s in enumerate(shots):
    # ROBOTIQUE as the last frame of its opening (captured with native/core/examples/frames.rs)
    shot = root / ("docs/media/robotique_opening.png" if s == "robotique" else f"app/shots/screen_{s}.png")
    im = Image.open(shot).convert("RGB").resize((size, size), Image.NEAREST)
    px = sx + i * (size + gap)
    d.rounded_rectangle((px - 4, 386, px + size + 4, 386 + size + 8), radius=10, fill="#1c1d21", outline="#2c2d33")
    img.paste(im, (px, 390))
img.save(root / "docs/media/social.png", optimize=True)
print("docs/media/social.png")
