"""
The same views of the game every time, as one sheet: to compare two versions side by side.

  python tools/views.py OUT.png [--exe EXE] [--against EXE] [--only NAME,NAME] [--extra "--touch --size 2400x1080"]

Without --exe the working copy's own bin/msvc/Evergreen.exe. With --against (e.g. G:/Tools/Games/Golf/work/ref07/Evergreen.exe,
the released 0.7.0) every row shows that one on the left and --exe on the right. Hidden windows, no sound, a settings
folder of its own, two at a time; about half a minute for all views.
"""
import argparse, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VIEWS = {   # name: (arguments, environment)
    "lindenhain1": ("--course 0 --hole 1", {}),
    "silbersee3": ("--course 1 --hole 3", {}),
    "duenenkamm3": ("--course 2 --hole 3", {}),
    "goldbuche5_gruen": ("--course 3 --hole 5 --start green", {}),
    "almwiese3": ("--course 4 --hole 3", {}),
    "kirschgarten1_annaeherung": ("--course 5 --hole 1 --start approach", {}),
    "heidekamp4": ("--course 6 --hole 4", {}),
    "rebenhang2": ("--course 7 --hole 2", {}),
    "lindenhain2_nacht": ("--course 0 --hole 2", {"EVERGREEN_NIGHT": "1", "EVERGREEN_MOOD": "3"}),
}


def shoot(exe, name, extra, folder):
    args, env = VIEWS[name]
    png = f"{folder}/{name}.png"
    st = f"{folder}/{name}_set"
    os.makedirs(st, exist_ok=True)
    e = dict(os.environ, EVERGREEN_SETTINGS_DIR=st, **env)
    cmd = [exe, "--settings-dir", st, "--mute", "--graphics", "2", "--size", "1280x800", "--play", "--no-intro", "--holes", "18",
           "--weather", "0", *args.split(), *extra.split(), "--screenshot", png, "--shot-at", "5", "--quit-after", "5.5"]
    subprocess.run(cmd, env=e, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90)
    return png if os.path.exists(png) else None


def main():
    a = argparse.ArgumentParser()
    a.add_argument("out")
    a.add_argument("--exe", default=f"{ROOT}/bin/msvc/Evergreen.exe")
    a.add_argument("--against", default="")
    a.add_argument("--only", default="")
    a.add_argument("--extra", default="")
    o = a.parse_args()
    names = [n for n in (o.only.split(",") if o.only else VIEWS)]
    exes = ([o.against] if o.against else []) + [o.exe]
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        jobs = [(x, n) for n in names for x in exes]
        with ThreadPoolExecutor(2) as pool:
            files = list(pool.map(lambda j: shoot(j[0], j[1], o.extra, f"{tmp}/{exes.index(j[0])}"), jobs))
        if None in files:
            print("no picture:", [jobs[i] for i, f in enumerate(files) if f is None])
            return 1
        ims = [Image.open(f).convert("RGB") for f in files]
        w = 960
        h = round(w * ims[0].height / ims[0].width)
        cols = 2
        sheet = Image.new("RGB", (w * cols, h * ((len(ims) + cols - 1) // cols)))
        for i, im in enumerate(ims):
            im = im.resize((w, h), Image.LANCZOS)
            ImageDraw.Draw(im).text((8, h - 16), f"{jobs[i][1]}{' (vorher)' if o.against and i % 2 == 0 else ''}", fill="white", stroke_width=2, stroke_fill="black")
            sheet.paste(im, ((i % cols) * w, (i // cols) * h))
        sheet.save(o.out)
    print(o.out, sheet.size)
    return 0


sys.exit(main())
