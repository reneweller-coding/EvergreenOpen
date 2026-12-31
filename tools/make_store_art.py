#!/usr/bin/env python3
"""The pictures for the shop pages: photographed in the game, put together with the logo.

    python G:\\Tools\\Games\\gpu_card.py run --label "Evergreen: pictures" --below-normal -- python tools\\make_store_art.py shoot [NAME ...]
    python tools\\make_store_art.py make

shoot takes the pictures into work/art (hidden windows, a settings folder of its own). make needs them and two takes of
tools/make_video.py (beech, park) and writes
    docs/shots/*.jpg            the README's pictures (1280 wide)
    docs/social-preview.jpg     GitHub's social picture (1280x640, under 1 MB)
    Deploy/itch/cover.png       itch.io's cover (630x500), with banner.jpg and background.jpg for the page's theme
    Deploy/itch/shots/*.jpg     itch.io's screenshots, in order (1920x1080)
    dist/trailer/*.jpg          the videos' thumbnails (1280x720)
"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageDraw, ImageFilter, ImageFont

from make_video import AMBER, ANIMALS, CREAM, EXE, FONT, LOGO, ROOT

OUT = os.path.join(ROOT, "work", "art")

# name: (second of the picture, arguments, environment, settings)
SHOTS = {
    "park":   (6, "--play --no-intro --course 0 --hole 11 --holes 18 --weather 1 --character 0", {}, ""),
    "lakes":  (6, "--play --no-intro --course 1 --hole 10 --holes 18 --weather 1 --character 1", {}, ""),
    "dune":   (6, "--play --no-intro --course 2 --hole 4 --holes 18 --weather 1 --character 3", {}, ""),
    "beech":  (6, "--play --no-intro --course 3 --hole 10 --holes 18 --weather 0 --character 4", {}, ""),
    "alm":    (6, "--play --no-intro --course 4 --hole 8 --holes 18 --weather 1 --character 2", {}, ""),
    "cherry": (6, "--play --no-intro --course 5 --hole 16 --holes 18 --weather 0 --character 5", {}, ""),
    "heath":  (6, "--play --no-intro --course 6 --hole 13 --holes 18 --weather 5 --character 6", {}, ""),
    "vine":   (6, "--play --no-intro --course 7 --hole 9 --holes 18 --weather 0 --character 7", {}, ""),
    "winter": (6, "--play --no-intro --course 1 --hole 4 --holes 18 --weather 0 --season 3 --xmas 1 --character 1", {}, ""),
    "night":  (6, "--play --no-intro --course 5 --hole 3 --holes 18 --weather 0 --character 4", {"EVERGREEN_NIGHT": "1", "EVERGREEN_MOOD": "3"}, ""),
    "putt":   (6, "--play --no-intro --course 5 --hole 3 --holes 18 --weather 0 --start green --character 5", {}, ""),
    "title":  (6, "--title --xmas 0 --season 1", {}, ""),
}
# The pictures behind the logo: a golfer who cheers and the dachshund, nothing written on them.
CLOSE = "--play --no-intro --holes 18 --weather 0 --closeup --angle 150 --dist 5.5 --height 1.1 --pose 0.0 --react 3"
KEYS = {
    "key":    (5, CLOSE + " --course 3 --hole 10 --character 0", {}, ""),
    "key2":   (5, CLOSE + " --course 5 --hole 16 --character 5", {}, ""),
}


def shoot(name):
    at, args, env, extra = {**SHOTS, **KEYS}[name]
    home = os.path.join(OUT, "set", name)
    os.makedirs(home, exist_ok=True)
    known = "".join(f"stat:critter:{a}=1\n" for a in ANIMALS)   # no messages, and no help for beginners, in the picture
    with open(os.path.join(home, "settings.ini"), "w", encoding="utf-8") as f:
        f.write("tutorial_seen=1\nlanguage=1\ngraphics=2\nstat:holes=40\n" + known + extra)
    out = os.path.join(OUT, name + ".png")
    code = subprocess.run([EXE, *args.split(), "--mute", "--size", "1920x1080", "--settings-dir", home, "--screenshot", out, "--shot-at", str(at),
                           "--quit-after", str(at + 1)], env={**os.environ, **env}, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120).returncode
    print(f"{name}: exit {code}, {'there' if os.path.exists(out) else 'MISSING'}", flush=True)


# --- putting together ---------------------------------------------------------------------------------------------------

SCREENS = ["beech", "putt", "heath", "winter", "title", "night", "alm", "lakes"]   # itch.io's screenshots, in this order
SOCIAL_CUT = {"ax": 0.1, "ay": 1.0, "zoom": 1.2}   # the golfer right of the logo
COVER_CUT = (520, 60, 1000)                        # left, top, height: the golfer and the dog below the letters


def picture(name):
    return Image.open(os.path.join(OUT, name + ".png")).convert("RGB")


def still(take, at):
    """A moment out of the film takes (tools/make_video.py), where the flyover has ended and nothing is written on the picture yet."""
    p = os.path.join(OUT, f"still_{take}.png")
    subprocess.run(["ffmpeg", "-y", "-v", "error", "-ss", str(at), "-i", os.path.join(ROOT, "work", "video", "rec", take + ".mp4"), "-frames:v", "1", p], check=True)
    return Image.open(p).convert("RGB")


def cover(im, w, h, ax=0.5, ay=0.5, zoom=1.0):
    """The picture cut to w x h, larger by zoom, the cut at ax, ay."""
    k = max(w / im.width, h / im.height) * zoom
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    x, y = round((im.width - w) * ax), round((im.height - h) * ay)
    return im.crop((x, y, x + w, y + h))


def logo(width):
    im = Image.open(LOGO).convert("RGBA")
    return im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)


def letters(width, line=0):
    """One of the logo's two lines alone; the width is the first line's, the second keeps its size to it."""
    whole = Image.open(LOGO).convert("RGBA")
    first, one = [q.crop(q.getbbox()) for q in (whole.crop((0, 248, whole.width, 508)), whole.crop((0, *((248, whole.width, 508), (512, whole.width, 718))[line])))]
    k = width / first.width
    return one.resize((round(one.width * k), round(one.height * k)), Image.LANCZOS)


def shade(im, box, dark):
    """A soft dark patch, so that light words can be read on a light picture."""
    m = Image.new("L", im.size, 0)
    ImageDraw.Draw(m).rounded_rectangle(box, 60, fill=dark)
    im.paste((12, 26, 18), (0, 0), m.filter(ImageFilter.GaussianBlur(45)))


def words(im, xy, text, size, fill=CREAM, anchor="mm"):
    d, f = ImageDraw.Draw(im), ImageFont.truetype(FONT, size)
    d.text((xy[0], xy[1] + 2), text, font=f, fill=(0, 0, 0), anchor=anchor, stroke_width=max(2, size // 11), stroke_fill=(16, 28, 20))
    d.text(xy, text, font=f, fill=fill, anchor=anchor, stroke_width=1, stroke_fill=fill)


def save_jpg(im, *rel, quality=88):
    p = os.path.join(ROOT, *rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    im.save(p, quality=quality, optimize=True)


def make():
    for n in SHOTS:
        save_jpg(picture(n).resize((1280, 720), Image.LANCZOS), "docs", "shots", n + ".jpg")
    for k, n in enumerate(SCREENS):
        save_jpg(picture(n), "Deploy", "itch", "shots", f"{k + 1}_{n}.jpg", quality=92)
    key = picture("key")
    social(key)
    itch_cover(key)
    itch_theme()
    thumbnail(key, "trailer", SOCIAL_CUT)
    thumbnail(picture("key2"), "gameplay", SOCIAL_CUT)


def social(key):
    im = cover(key, 1280, 640, **SOCIAL_CUT)
    shade(im, (-80, 330, 600, 720), 150)
    lg = logo(520)
    im.paste(lg, (44, 34), lg)
    words(im, (304, 408), "A cosy arcade golf game", 44)
    words(im, (304, 474), "Free and open source", 36, AMBER)
    words(im, (304, 528), "Windows  ·  Linux  ·  Steam Deck", 34)
    p = os.path.join(ROOT, "docs", "social-preview.jpg")
    im.save(p, quality=93, optimize=True)
    print("docs/social-preview.jpg", os.path.getsize(p) // 1024, "KB")


def itch_cover(key):
    x, y, h = COVER_CUT
    im = key.crop((x, y, x + round(h * 1.26), y + h)).resize((630, 500), Image.LANCZOS)
    ever, open_ = letters(602), letters(602, 1)
    im.paste(ever, (14, 14), ever)
    im.paste(open_, (610 - open_.width, 144), open_)
    im.save(os.path.join(ROOT, "Deploy", "itch", "cover.png"), optimize=True)


def itch_theme():
    """The page's banner (the logo's letters over a course) and its background, soft enough to lie behind text."""
    im = cover(still("beech", 7.3), 960, 260, 0.5, 0.3, 1.0)
    parts = [letters(600), letters(600, 1)]
    x, base = (960 - sum(q.width for q in parts) - 12) // 2, 186
    for q in parts:
        im.paste(q, (x, base - q.height), q)
        x += q.width + 12
    save_jpg(im, "Deploy", "itch", "banner.jpg", quality=93)
    # The background runs out into the page's own green (#4d8a34) at the bottom: no edge on a tall window, where it does not repeat.
    back = cover(still("park", 7.3), 2560, 1440, 0.5, 0.5, 1.0).filter(ImageFilter.GaussianBlur(9))
    fade = Image.linear_gradient("L").resize((2560, 520))
    back.paste((0x4D, 0x8A, 0x34), (0, 920), fade)
    save_jpg(back, "Deploy", "itch", "background.jpg", quality=86)


def thumbnail(back, kind, cut):
    im = cover(back, 1280, 720, **cut)
    lg = logo(620)
    im.paste(lg, (36, 30), lg)
    d, f = ImageDraw.Draw(im), ImageFont.truetype(FONT, 88)
    w = d.textlength(kind.upper(), font=f) + 90
    d.rounded_rectangle((40, 566, 40 + w, 686), 30, fill=(24, 40, 30))
    d.text((40 + w / 2, 626), kind.upper(), font=f, fill=AMBER, anchor="mm", stroke_width=3, stroke_fill=AMBER)
    save_jpg(im, "dist", "trailer", f"evergreen-open_{kind}.jpg", quality=92)


if __name__ == "__main__":
    what, names = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "shoot":
        with ThreadPoolExecutor(3) as pool:
            list(pool.map(shoot, names or [*SHOTS, *KEYS]))
    elif what == "make":
        make()
    else:
        sys.exit(__doc__)
