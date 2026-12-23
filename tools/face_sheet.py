"""Contact sheets of the golfers' faces (src/FaceSheet.h): all eight golfers and two custom ones, nine moments, from
1.7 m and from 8 m, cut out round the face.

    python tools/face_sheet.py EXE OUTDIR [near|far|both]

Needs Pillow. The game runs hidden and muted with a settings folder of its own inside OUTDIR.
"""
import os
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw

ROWS = ["ruhig", "am Ball", "Schwung", "schaut nach", "Freude", "erschrocken", "oh weh", "schief", "zufrieden"]
FIGURES = 10


def sheet(exe, out, kind):
    raw = out / ("roh_" + kind)
    raw.mkdir(parents=True, exist_ok=True)
    for f in raw.glob("*.png"):
        f.unlink()
    env = dict(os.environ, EVERGREEN_FACESHEET=kind)
    total = len(ROWS) * 4.0
    subprocess.run([exe, "--play", "--course", "0", "--hole", "1", "--start", "tee", "--no-intro", "--closeup", "--character", "custom1", "--pose", "0",
                    "--weather", "1", "--mute", "--size", "960x720", "--settings-dir", str(out / "set"), "--screenshot", str(raw / "f.png"),
                    "--shot-at", "2.1", "--shot-every", "0.2", "--quit-after", str(total + 0.3)], env=env, check=True)
    # near: the head fills the cell; far (8 m): the pixels as they are on a 720p screen, doubled
    crop = 560 if kind == "near" else 100
    cell = 190
    pic = Image.new("RGB", (70 + cell * FIGURES, cell * len(ROWS)), "white")
    d = ImageDraw.Draw(pic)
    shots = sorted(raw.glob("f_*.png"))
    for r, name in enumerate(ROWS):
        d.text((4, r * cell + cell // 2), name, fill="black")
        for f in range(FIGURES):
            k = r * 20 + f
            if k >= len(shots):
                continue
            im = Image.open(shots[k]).convert("RGB")
            w, h = im.size
            box = ((w - crop) // 2, (h - crop) // 2, (w + crop) // 2, (h + crop) // 2)
            pic.paste(im.crop(box).resize((cell, cell), Image.LANCZOS if kind == "near" else Image.BICUBIC), (70 + f * cell, r * cell))
    pic.save(out / (kind + ".png"))
    print(out / (kind + ".png"), len(shots))


if __name__ == "__main__":
    exe_, out_ = sys.argv[1], Path(sys.argv[2])
    which = sys.argv[3] if len(sys.argv) > 3 else "both"
    for k_ in ("near", "far"):
        if which in (k_, "both"):
            sheet(exe_, out_, k_)
