"""Draws Evergreen Open's icon: a round putting green on a lush hill, the red flag in the hole, a white ball rolling
up to it and a little squirrel watching, round trees and firs behind, warm evening sky; soft shapes with the game's
dark comic outline, in a rounded badge.

Writes
    res/evergreen.ico                       16 to 256 px, the Windows program icon (res/evergreen.rc puts it on the exe)
    res/evergreen.png                       1024 px
    src/IconPng.h                           a 128 px PNG as bytes: the window's icon on every platform
    android/res/mipmap-*dpi/ic_launcher.png the legacy launcher icon (48 to 192 px)
    android/res/mipmap-*dpi/ic_launcher_foreground.png, ic_launcher_background.png and
    android/res/mipmap-anydpi-v26/ic_launcher.xml   the adaptive icon (108 dp layers, the flag inside the 66 dp
                                            safe zone); tools/build_android.ps1 uses android/res/ when it exists

    python tools/make_icon.py

The small sizes (32 px and below) are drawn simpler: no trees, no squirrel, a thicker flag and a bigger ball.

@author Rene Weller
"""
import io
import math
import os

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = 2048                # drawn this large, then scaled down smoothly

INK = (44, 36, 30)      # the game's comic outline: a warm dark brown, not black
SKY = [(0.0, (126, 190, 230)), (0.40, (196, 222, 226)), (0.62, (255, 228, 176)), (1.0, (255, 208, 140))]


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(len(a)))


def gradient(size, stops, box=None):
    """A vertical gradient through (t, colour) stops, over box's height (y0, y1) or the whole picture."""
    w, h = size
    y0, y1 = box if box else (0, h)
    col = Image.new('RGB', (1, h))
    px = col.load()
    for y in range(h):
        t = min(1.0, max(0.0, (y - y0) / max(1, y1 - y0 - 1)))
        for k in range(len(stops) - 1):
            if stops[k][0] <= t <= stops[k + 1][0]:
                px[0, y] = lerp(stops[k][1], stops[k + 1][1], (t - stops[k][0]) / (stops[k + 1][0] - stops[k][0]))
                break
    return col.resize((w, h)).convert('RGBA')


class Canvas:
    """Shapes in unit coordinates (0..1 of the picture), each filled and ringed with the comic outline. A transform
    k moves the foreground towards the middle (the adaptive icon's safe zone)."""

    def __init__(self, size=S, k=1.0, line=1.0):
        self.size, self.k, self.line = size, k, line
        self.img = Image.new('RGBA', (size, size), (0, 0, 0, 0))

    def p(self, x, y):
        return (self.size * (0.5 + (x - 0.5) * self.k), self.size * (0.5 + (y - 0.5) * self.k))

    def r(self, v):
        return self.size * v * self.k

    def mask(self, draw_fn):
        m = Image.new('L', (self.size, self.size), 0)
        draw_fn(ImageDraw.Draw(m))
        return m

    def put(self, m, fill, outline=INK, width=0.012):
        """fill: a colour or a picture as big as the canvas; the outline grows out of the mask."""
        if outline and width:
            # Grown by blurring and cutting low: fast at this size, and the corners come out round.
            w = max(2.0, self.r(width) * self.line)
            ring = m.filter(ImageFilter.GaussianBlur(w / 1.87)).point(lambda v: 255 if v > 8 else 0)
            self.img.paste(Image.new('RGBA', m.size, outline + (255,)), (0, 0), ring)
        src = fill if isinstance(fill, Image.Image) else Image.new('RGBA', m.size, fill + (255,))
        self.img.paste(src, (0, 0), m)

    def ellipse(self, cx, cy, rx, ry, fill, **kw):
        a, b = self.p(cx - rx, cy - ry), self.p(cx + rx, cy + ry)
        self.put(self.mask(lambda d: d.ellipse((a, b), fill=255)), fill, **kw)

    def polygon(self, pts, fill, **kw):
        q = [self.p(x, y) for x, y in pts]
        self.put(self.mask(lambda d: d.polygon(q, fill=255)), fill, **kw)

    def soft(self, cx, cy, rx, ry, colour, alpha, blur):
        """A soft light or shadow, no outline."""
        a, b = self.p(cx - rx, cy - ry), self.p(cx + rx, cy + ry)
        m = Image.new('L', (self.size, self.size), 0)
        ImageDraw.Draw(m).ellipse((a, b), fill=alpha)
        self.img.paste(Image.new('RGBA', m.size, colour + (255,)), (0, 0), m.filter(ImageFilter.GaussianBlur(self.r(blur))))


def background(c, small):
    """The sky, the sun's glow, the trees on the horizon and the big round hill (full bleed)."""
    c.img.alpha_composite(gradient((c.size, c.size), SKY))
    c.soft(0.74, 0.50, 0.30, 0.22, (255, 240, 200), 150, 0.08)
    if not small:
        # A soft cloud.
        def cloud(d):
            for x, y, r in ((0.19, 0.235, 0.055), (0.26, 0.20, 0.075), (0.335, 0.225, 0.06), (0.26, 0.245, 0.06)):
                d.ellipse((c.p(x - r, y - r * 0.85), c.p(x + r, y + r * 0.85)), fill=255)
        c.put(c.mask(cloud), (255, 250, 238), outline=(236, 214, 190), width=0.008)
        # The forest: firs and round trees on a dark band, the hill comes in front.
        dark, mid, light = (40, 96, 62), (70, 140, 64), (104, 168, 72)
        for x, top, w in ((0.05, 0.30, 0.09), (0.86, 0.27, 0.10), (0.97, 0.33, 0.08)):
            c.polygon([(x, top), (x + w, 0.58), (x - w, 0.58)], dark, width=0.008)
        for x, y, r, col in ((0.16, 0.44, 0.10, mid), (0.30, 0.47, 0.085, light), (0.70, 0.45, 0.10, mid),
                             (0.80, 0.49, 0.08, light), (0.42, 0.50, 0.07, mid)):
            c.ellipse(x, y, r, r * 0.92, col, width=0.008)
            c.soft(x - r * 0.3, y - r * 0.35, r * 0.45, r * 0.35, (170, 214, 110), 110, 0.02)
    # The hill: one big round dome of lush grass, lighter at its crest.
    hill = gradient((c.size, c.size), [(0.0, (124, 198, 74)), (1.0, (54, 136, 52))],
                    box=(int(c.p(0, 0.50)[1]), c.size))
    c.ellipse(0.5, 1.22, 0.98, 0.68, hill, width=0.012 if not small else 0.02)


def foreground(c, small):
    """The putting green, the hole, the flag, the ball and the squirrel."""
    w = 0.012 if not small else 0.016
    # The green: a lighter oval with a soft sheen.
    c.ellipse(0.52, 0.665, 0.34, 0.10, (156, 222, 96), width=w)
    c.soft(0.46, 0.645, 0.20, 0.04, (196, 240, 140), 140, 0.02)
    hx, hy = 0.60, 0.665
    c.ellipse(hx, hy, 0.045, 0.016, (40, 52, 30), outline=None)
    # The pole and the flag, waving right.
    pw = 0.016 if not small else 0.05
    top = 0.13 if not small else 0.12
    c.polygon([(hx - pw / 2, top), (hx + pw / 2, top), (hx + pw / 2, hy), (hx - pw / 2, hy)], (250, 248, 240), width=w)
    fl = [(hx + pw / 2, top + 0.005)]
    n = 12
    length, depth = (0.27, 0.17) if not small else (0.30, 0.24)
    for i in range(n + 1):   # the upper edge, a soft wave
        t = i / n
        fl.append((hx + pw / 2 + length * t, top + 0.005 + depth * 0.5 * t - 0.022 * math.sin(t * 3.4)))
    for i in range(n, -1, -1):   # the lower edge back
        t = i / n
        fl.append((hx + pw / 2 + length * t, top + depth - depth * 0.5 * t - 0.022 * math.sin(t * 3.4)))
    c.polygon(fl, (226, 52, 44), width=w)
    if not small:
        c.soft(hx + 0.08, top + 0.05, 0.08, 0.025, (255, 120, 96), 150, 0.012)
        c.ellipse(hx, top - 0.004, 0.017, 0.017, (250, 210, 80), width=0.008)   # the pole's gold knob
    # The ball, near the hole, with a shadow and a dimple or two.
    bx, by, br = (0.43, 0.675, 0.055) if not small else (0.34, 0.66, 0.085)
    c.soft(bx + 0.02, by + br * 0.8, br * 1.1, br * 0.35, (40, 90, 30), 120, 0.01)
    c.ellipse(bx, by, br, br, (252, 252, 248), width=w)
    c.soft(bx + br * 0.25, by + br * 0.35, br * 0.6, br * 0.45, (206, 210, 214), 200, 0.008)
    c.soft(bx - br * 0.35, by - br * 0.4, br * 0.28, br * 0.22, (255, 255, 255), 255, 0.004)
    if not small:
        for dx, dy in ((0.25, -0.05), (-0.05, 0.25), (0.35, 0.3), (0.0, -0.3)):
            c.ellipse(bx + br * dx, by + br * dy, br * 0.09, br * 0.09, (214, 218, 220), outline=None)
        squirrel(c, 0.225, 0.70)


def squirrel(c, x, y):
    """A little red squirrel sitting up, facing the flag: a big curled tail behind, round body, round head, an ear,
    a button eye."""
    fur, light, dark = (226, 112, 40), (246, 206, 150), (178, 76, 26)
    # The tail: two overlapping round lobes curling up behind the back.
    c.ellipse(x - 0.075, y - 0.11, 0.075, 0.12, fur, width=0.010)
    c.ellipse(x - 0.045, y - 0.215, 0.06, 0.05, fur, width=0.010)
    c.soft(x - 0.09, y - 0.12, 0.03, 0.07, (246, 150, 70), 170, 0.01)
    # The body and the belly.
    c.ellipse(x, y - 0.035, 0.055, 0.07, fur, width=0.010)
    c.ellipse(x + 0.02, y - 0.025, 0.03, 0.048, light, outline=None)
    # The head and its ear.
    hx, hy = x + 0.03, y - 0.125
    c.polygon([(hx - 0.015, hy - 0.03), (hx + 0.005, hy - 0.085), (hx + 0.022, hy - 0.025)], fur, width=0.010)
    c.ellipse(hx, hy, 0.048, 0.044, fur, width=0.010)
    c.ellipse(hx + 0.03, hy + 0.012, 0.022, 0.018, light, outline=None)   # the muzzle
    c.ellipse(hx + 0.016, hy - 0.008, 0.0105, 0.012, INK, outline=None)   # the button eye
    c.ellipse(hx + 0.019, hy - 0.012, 0.0035, 0.0035, (255, 255, 255), outline=None)
    c.ellipse(hx + 0.050, hy + 0.006, 0.006, 0.005, INK, outline=None)    # the nose
    c.soft(hx + 0.0, hy + 0.022, 0.012, 0.008, (240, 120, 110), 160, 0.004)   # a rosy cheek
    # The front paws.
    c.ellipse(x + 0.042, y - 0.06, 0.016, 0.013, dark, width=0.006)


def badge(scene, size=S, ring=True):
    """The scene in the family's rounded square, with a warm cream rim and the dark outline around it."""
    out = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    inset = int(size * 0.012)
    rad = int(size * 0.22)
    tile = Image.new('L', (size, size), 0)
    ImageDraw.Draw(tile).rounded_rectangle((inset, inset, size - 1 - inset, size - 1 - inset), radius=rad, fill=255)
    out.paste(Image.new('RGBA', (size, size), INK + (255,)), (0, 0), tile)
    if ring:
        rim = int(size * 0.022)
        cream = Image.new('L', (size, size), 0)
        ImageDraw.Draw(cream).rounded_rectangle((inset + rim, inset + rim, size - 1 - inset - rim, size - 1 - inset - rim),
                                                radius=rad - rim, fill=255)
        out.paste(Image.new('RGBA', (size, size), (255, 244, 214, 255)), (0, 0), cream)
        inner_off = rim + int(size * 0.026)
    else:
        inner_off = int(size * 0.03)
    inner = Image.new('L', (size, size), 0)
    ImageDraw.Draw(inner).rounded_rectangle((inset + inner_off, inset + inner_off, size - 1 - inset - inner_off,
                                             size - 1 - inset - inner_off), radius=rad - inner_off, fill=255)
    out.paste(scene, (0, 0), inner)
    return out


def icon(small=False):
    c = Canvas(line=1.0 if not small else 1.0)
    background(c, small)
    foreground(c, small)
    return badge(c.img, ring=not small)


def adaptive():
    """The Android adaptive icon's two 108 dp layers: the background full bleed, the foreground pulled into the
    66 dp safe zone."""
    bg = Canvas()
    background(bg, False)
    fg = Canvas(k=0.64, line=1.0 / 0.64)
    foreground(fg, False)
    return bg.img, fg.img


def write_android(big, bg, fg):
    dens = {'mdpi': 1.0, 'hdpi': 1.5, 'xhdpi': 2.0, 'xxhdpi': 3.0, 'xxxhdpi': 4.0}
    res = os.path.join(ROOT, 'android', 'res')
    for name, k in dens.items():
        d = os.path.join(res, 'mipmap-' + name)
        os.makedirs(d, exist_ok=True)
        big.resize((round(48 * k),) * 2, Image.LANCZOS).save(os.path.join(d, 'ic_launcher.png'), optimize=True)
        n = round(108 * k)
        bg.resize((n, n), Image.LANCZOS).convert('RGB').save(os.path.join(d, 'ic_launcher_background.png'), optimize=True)
        fg.resize((n, n), Image.LANCZOS).save(os.path.join(d, 'ic_launcher_foreground.png'), optimize=True)
    d = os.path.join(res, 'mipmap-anydpi-v26')
    os.makedirs(d, exist_ok=True)
    xml = ('<?xml version="1.0" encoding="utf-8"?>\n'
           '<!-- The adaptive icon (tools/make_icon.py draws both layers). -->\n'
           '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
           '    <background android:drawable="@mipmap/ic_launcher_background" />\n'
           '    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
           '</adaptive-icon>\n')
    open(os.path.join(d, 'ic_launcher.xml'), 'w', newline='\n').write(xml)


def main():
    big, small = icon(), icon(small=True)
    os.makedirs(os.path.join(ROOT, 'res'), exist_ok=True)
    sizes = [256, 128, 64, 48, 40, 32, 24, 20, 16]
    frames = [(big if s > 32 else small).resize((s, s), Image.LANCZOS) for s in sizes]
    frames[0].save(os.path.join(ROOT, 'res', 'evergreen.ico'), sizes=[(s, s) for s in sizes], append_images=frames[1:])
    big.resize((1024, 1024), Image.LANCZOS).save(os.path.join(ROOT, 'res', 'evergreen.png'), optimize=True)
    buf = io.BytesIO()
    big.resize((128, 128), Image.LANCZOS).save(buf, 'PNG', optimize=True)
    data = buf.getvalue()
    lines = ['/**', ' * @file IconPng.h', " * @brief The program's icon as a 128 px PNG (tools/make_icon.py writes it).",
             ' * @author Rene Weller', ' */', '#pragma once', '', 'namespace evergreen', '{', '',
             '/** @brief The PNG file. */', 'inline constexpr unsigned char IconPng[] = {']
    for i in range(0, len(data), 20):
        lines.append('    ' + ', '.join(str(b) for b in data[i:i + 20]) + ',')
    lines += ['};', '', '}   // namespace evergreen', '']
    open(os.path.join(ROOT, 'src', 'IconPng.h'), 'w', newline='\n').write('\n'.join(lines))
    bg, fg = adaptive()
    write_android(big, bg, fg)
    print('icon:', len(data), 'bytes of PNG')


if __name__ == '__main__':
    main()
