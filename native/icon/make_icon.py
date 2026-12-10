"""Emuwave's app icon: icon_source.png (made with ChatGPT) to the macOS AppIcon set.

The tile is cropped to its edges and placed at 824 px on a 1024 px canvas (Apple's macOS icon grid), then saved
at every size the asset catalog wants. Run: python3 native/icon/make_icon.py
"""
import json
from pathlib import Path
from PIL import Image

here = Path(__file__).parent
out = here.parent / "Emuwave" / "Assets.xcassets" / "AppIcon.appiconset"
out.mkdir(parents=True, exist_ok=True)

src = Image.open(here / "icon_source.png").convert("RGBA")
alpha = src.getchannel("A").point(lambda a: 255 if a > 16 else 0)
tile = src.crop(alpha.getbbox()).resize((824, 824), Image.LANCZOS)
master = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0))
master.alpha_composite(tile, (100, 100))
master.save(here / "icon_1024.png")

images = []
for pt in (16, 32, 128, 256, 512):
    for scale in (1, 2):
        px = pt * scale
        name = f"icon_{pt}x{pt}{'@2x' if scale == 2 else ''}.png"
        master.resize((px, px), Image.LANCZOS).save(out / name)
        images.append({"idiom": "mac", "size": f"{pt}x{pt}", "scale": f"{scale}x", "filename": name})
(out / "Contents.json").write_text(json.dumps({"images": images, "info": {"version": 1, "author": "xcode"}}, indent=2))
(out.parent / "Contents.json").write_text(json.dumps({"info": {"version": 1, "author": "xcode"}}, indent=2))
print("wrote", out)
