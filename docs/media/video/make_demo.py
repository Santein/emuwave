"""The showcase video: docs/media/emuwave-demo.mp4 (1920x1080). Each take is recorded from the emulator with
native/core/examples/demo.rs (the real firmware's sound and the drawn panel, in sync), then captioned and joined here.
Run: python3 docs/media/video/make_demo.py TAKES_DIR   (TAKES_DIR/<cart>/take.mov, size.txt)"""
import subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageFilter

root = Path(__file__).resolve().parents[3]
takes = Path(sys.argv[1])
work = takes / "_build"; work.mkdir(exist_ok=True)
W, H = 1920, 1080
AV = "/System/Library/Fonts/Avenir Next.ttc"
def f(size, i): return ImageFont.truetype(AV, size, index=i)
BOLD, MED = 0, 5
SHOW = [("robotique", "ROBOTIQUE", "French-touch robot disco: a talk box, the filter and the pump"),
        ("effin", "EFFIN GUITARS", "An electric guitar: real pickups, a pedalboard and an amp"),
        ("gigique", "LA DISCO GIGIQUE", "Italodisco, 1983: supersaw, the auto bass and LinnDrum"),
        ("citypop", "TOKYO TWILIGHT", "Japanese City Pop: DX electric piano, ninths and slap bass"),
        ("carpenterian", "CARPENTERIAN", "A night synthesizer: detuned saws and a pulse in 5/4"),
        ("cosmique", "COSMIQUE", "Space disco: string machine, octave bass, a whistling lead"),
        ("hollyjolly", "HOLLY JOLLY XMAS", "A Christmas machine: one chord, a whole orchestra")]

def bg():
    img = Image.new("RGB", (W, H), "#0a0a0c")
    g = Image.new("RGB", (W, H), "#0a0a0c")
    ImageDraw.Draw(g).ellipse((-400, -600, 1300, 600), fill="#1d1f26")
    return Image.blend(img, g.filter(ImageFilter.GaussianBlur(220)), 1.0)

def spaced(d, xy, text, font, fill, gap):
    x, y = xy
    for ch in text:
        d.text((x, y), ch, font=font, fill=fill); x += d.textlength(ch, font=font) + gap
    return x

def card(lines, path):
    img = bg(); d = ImageDraw.Draw(img)
    icon = Image.open(root / "native/icon/icon_1024.png").crop((100, 100, 924, 924)).resize((300, 300), Image.LANCZOS)
    img.paste(icon, ((W - 300) // 2, 190), icon)
    t = f(120, BOLD); w = sum(d.textlength(c, font=t) + 18 for c in "EMUWAVE") - 18
    spaced(d, ((W - w) / 2, 520), "EMUWAVE", t, "#e9ebf1", 18)
    y = 700
    for text, size, col in lines:
        fo = f(size, MED); d.text(((W - d.textlength(text, font=fo)) / 2, y), text, font=fo, fill=col); y += size + 26
    img.save(path)

def caption(name, line, path):
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    spaced(d, (224, 38), name, f(58, BOLD), "#e9ebf1", 6)
    d.text((226, 112), line, font=f(30, MED), fill="#7b93ff")
    img.save(path)

card([("The M-VAVE FM-1 on your computer", 46, "#7b93ff"),
      ("43 synths on the real firmware  ·  in the browser or on a Mac", 32, "#80848f")], work / "intro.png")
card([("Play it free in Chrome or Edge", 46, "#7b93ff"),
      ("santein.github.io/emuwave", 40, "#e9ebf1"),
      ("Mac app and source: github.com/Santein/emuwave", 30, "#80848f")], work / "outro.png")
bgp = work / "bg.png"; bg().save(bgp)

def run(*a): subprocess.run(["ffmpeg", "-loglevel", "error", "-y", *a], check=True)
ENC = ["-c:v", "libx264", "-pix_fmt", "yuv420p", "-r", "30", "-crf", "17", "-c:a", "aac", "-b:a", "192k", "-ar", "44100", "-ac", "2"]
parts = []
def still(png, secs, name):
    out = work / f"{name}.mp4"
    run("-loop", "1", "-t", str(secs), "-i", str(png), "-f", "lavfi", "-t", str(secs), "-i", "anullsrc=r=44100:cl=stereo",
        "-vf", f"fade=in:0:12,fade=out:st={secs - 0.4}:d=0.4", *ENC, "-shortest", str(out))
    parts.append(out)

still(work / "intro.png", 3.5, "00_intro")
PW, PH = 1472, 943   # the 1280x820 panel at 1.15
for i, (cart, name, line) in enumerate(SHOW):
    _, skip, end = (takes / cart / "size.txt").read_text().split()
    t0, t1 = 2.0, float(end) - 0.7
    dur = t1 - t0
    cap = work / f"cap_{cart}.png"; caption(name, line, cap)
    out = work / f"{i + 1:02}_{cart}.mp4"
    run("-ss", str(t0), "-t", str(dur), "-i", str(takes / cart / "take.mov"), "-i", str(bgp), "-i", str(cap),
        "-filter_complex",
        f"[0:v]scale={PW}:{PH}:flags=lanczos[p];[1:v][p]overlay=(W-w)/2:{H - PH - 4}[b];[b][2:v]overlay=0:0,"
        f"fade=in:0:9,fade=out:st={dur - 0.3}:d=0.3[v];"
        f"[0:a]volume=2.2,afade=in:d=0.08,afade=out:st={dur - 0.35}:d=0.35[a]",
        "-map", "[v]", "-map", "[a]", *ENC, str(out))
    parts.append(out)
still(work / "outro.png", 4.5, "99_outro")

lst = work / "list.txt"; lst.write_text("".join(f"file '{p}'\n" for p in parts))
dst = root / "docs/media/emuwave-demo.mp4"
run("-f", "concat", "-safe", "0", "-i", str(lst), "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "23", "-tune", "animation",
    "-preset", "slow", "-c:a", "aac", "-b:a", "160k", "-af", "alimiter=limit=0.85:level=false", "-movflags", "+faststart", str(dst))
print(dst)
