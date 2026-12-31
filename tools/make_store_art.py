#!/usr/bin/env python3
"""The pictures for the shop pages: photographed in the game, put together with the logo.

    python G:\\Tools\\Games\\gpu_card.py run --label "Evergreen: pictures" --below-normal -- python tools\\make_store_art.py shoot [NAME ...]
    python tools\\make_store_art.py make

shoot takes the pictures into work/art (hidden windows, a settings folder of its own). make writes
    docs/shots/*.jpg            the README's pictures (1280 wide)
    docs/social-preview.png     GitHub's social picture (1280x640, under 1 MB)
    Deploy/itch/cover.png       itch.io's cover (630x500)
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


def shoot(name):
    at, args, env, extra = SHOTS[name]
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

SCREENS = ["beech", "putt", "heath", "title", "winter", "lakes"]   # itch.io's screenshots, in this order
KEY = "key"                                                        # the picture behind the logo: golfer and dachshund, nothing written on it


def picture(name):
    return Image.open(os.path.join(OUT, name + ".png")).convert("RGB")


def cover(im, w, h, ax=0.5, ay=0.5, zoom=1.0):
    """The picture cut to w x h, larger by zoom, the cut at ax, ay."""
    k = max(w / im.width, h / im.height) * zoom
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    x, y = round((im.width - w) * ax), round((im.height - h) * ay)
    return im.crop((x, y, x + w, y + h))


def logo(width):
    im = Image.open(LOGO).convert("RGBA")
    return im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)


def shade(im, box, dark):
    """A soft dark patch, so that light words can be read on a light picture."""
    m = Image.new("L", im.size, 0)
    ImageDraw.Draw(m).rounded_rectangle(box, 60, fill=dark)
    im.paste((12, 26, 18), (0, 0), m.filter(ImageFilter.GaussianBlur(45)))


def words(im, xy, text, size, fill=CREAM, anchor="mm"):
    d, f = ImageDraw.Draw(im), ImageFont.truetype(FONT, size)
    d.text((xy[0], xy[1] + 2), text, font=f, fill=(0, 0, 0), anchor=anchor, stroke_width=max(2, size // 11), stroke_fill=(16, 28, 20))
    d.text(xy, text, font=f, fill=fill, anchor=anchor, stroke_width=1, stroke_fill=fill)


def framed(im, small, xy, tilt):
    """A small picture like a photo on the pin board."""
    b = 9
    p = Image.new("RGBA", (small.width + 2 * b, small.height + 2 * b), (255, 250, 238, 255))
    p.paste(small, (b, b))
    p = p.rotate(tilt, Image.BICUBIC, expand=True)
    s = Image.new("RGBA", p.size, (0, 0, 0, 0))
    s.putalpha(p.getchannel("A").point(lambda v: v * 120 // 255))
    big = Image.new("RGBA", im.size, (0, 0, 0, 0))
    big.paste(s, (xy[0] + 4, xy[1] + 8), s)
    im.paste(Image.alpha_composite(im.convert("RGBA"), big.filter(ImageFilter.GaussianBlur(7))).convert("RGB"))
    im.paste(p, xy, p)


def save_jpg(im, *rel, quality=88):
    p = os.path.join(ROOT, *rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    im.save(p, quality=quality, optimize=True)


def make():
    for n in SHOTS:
        save_jpg(picture(n).resize((1280, 720), Image.LANCZOS), "docs", "shots", n + ".jpg")
    for k, n in enumerate(SCREENS):
        save_jpg(picture(n), "Deploy", "itch", "shots", f"{k + 1}_{n}.jpg", quality=92)
    key = picture(KEY)
    social(key)
    itch_cover(key)
    for kind in ("trailer", "gameplay"):
        thumbnail(key if kind == "trailer" else picture("beech"), kind)


def social(key):
    im = cover(key, 1280, 640)
    lg = logo(560)
    im.paste(lg, (50, 40), lg)
    words(im, (330, 420), "A cosy arcade golf game", 40)
    words(im, (330, 476), "Free and open source", 32, AMBER)
    words(im, (330, 520), "Windows  ·  Linux  ·  Steam Deck", 32)
    for k, (n, t) in enumerate((("putt", 3), ("cherry", -2), ("heath", 2))):
        framed(im, picture(n).resize((256, 144), Image.LANCZOS), (984, 22 + 200 * k), t)
    p = os.path.join(ROOT, "docs", "social-preview.png")
    im.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG).save(p, optimize=True)
    print("docs/social-preview.png", os.path.getsize(p) // 1024, "KB")


def itch_cover(key):
    im = cover(key, 630, 500)
    lg = logo(420)
    im.paste(lg, ((630 - lg.width) // 2, 14), lg)
    im.save(os.path.join(ROOT, "Deploy", "itch", "cover.png"), optimize=True)


def thumbnail(back, kind):
    im = cover(back, 1280, 720)
    lg = logo(760)
    im.paste(lg, (40, 40), lg)
    d, f = ImageDraw.Draw(im), ImageFont.truetype(FONT, 84)
    w = d.textlength(kind.upper(), font=f) + 90
    d.rounded_rectangle((40, 560, 40 + w, 680), 30, fill=(24, 40, 30))
    d.text((40 + w / 2, 620), kind.upper(), font=f, fill=AMBER, anchor="mm", stroke_width=2, stroke_fill=AMBER)
    save_jpg(im, "dist", "trailer", f"evergreen-open_{kind}.jpg", quality=92)


if __name__ == "__main__":
    what, names = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "shoot":
        with ThreadPoolExecutor(3) as pool:
            list(pool.map(shoot, names or SHOTS))
    elif what == "make":
        make()
    else:
        sys.exit(__doc__)
