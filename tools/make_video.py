#!/usr/bin/env python3
"""Films the game for its trailer and its gameplay video, and cuts them.

    python G:\\Tools\\Games\\gpu_card.py run --label "Evergreen: video" --below-normal -- python tools\\make_video.py record [TAKE ...]
    python tools\\make_video.py sheet [TAKE ...]     a contact sheet per take (a picture a second, with its time)
    python tools\\make_video.py trailer | gameplay   cut, with sound, into dist/trailer
    python tools\\make_video.py texts               dist/trailer/youtube.json: titles, descriptions, tags

The game films itself (`--film`, src/Film.h): a hidden window, 60 pictures a second in real time, the computer plays. Its sound
comes from the game's own mixer without the music; the music (the same pieces the game plays) is laid under the cut, so that it
does not jump at every cut. Everything goes to work/video (not in the repository). Needs ffmpeg, numpy, Pillow.
"""
import hashlib
import json
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "work", "video")
EXE = os.path.join(ROOT, "bin", "msvc", "Evergreen.exe")
FONT = os.path.join(ROOT, "assets", "fonts", "Barlow-Regular.ttf")
LOGO = os.path.join(ROOT, "docs", "logo.png")
W, H, FPS, RATE = 1920, 1080, 60, 44100
AT_ONCE = 3
ANIMALS = """squirrel sparrow duck swan mole rabbit hedgehog frog fish dachshund butterfly dragonfly firefly deer heron gull fox sheep marmot
           bee cat owl badger""".split()

# name: (seconds, arguments, environment, settings). Whole holes with their flyover; the cuts take from them.
TAKES = {
    "title":  (14, "--title --season 1 --xmas 0", {}, ""),
    "winterhouse": (12, "--title --season 3 --xmas 1", {}, ""),
    "park":   (95, "--demo --course 0 --hole 11 --holes 18 --weather 1 --character 0", {}, ""),
    "lakes":  (60, "--demo --course 1 --hole 10 --holes 18 --weather 1 --character 1", {}, ""),
    "dune":   (75, "--demo --course 2 --hole 4 --holes 18 --weather 1 --character 3", {}, ""),
    "beech":  (95, "--demo --course 3 --hole 10 --holes 18 --weather 0 --character 4", {}, ""),
    "alm":    (66, "--demo --course 4 --hole 8 --holes 18 --weather 1 --character 2", {}, ""),
    "cherry": (40, "--demo --course 5 --hole 16 --holes 18 --weather 0 --character 5", {}, ""),
    "heath":  (95, "--demo --course 6 --hole 13 --holes 18 --weather 5 --character 6", {}, ""),
    "vine":   (90, "--demo --course 7 --hole 9 --holes 18 --weather 0 --character 7", {}, ""),
    "winter": (90, "--demo --course 0 --hole 3 --holes 18 --season 3 --xmas 1 --character 1", {}, ""),
    "night":  (80, "--demo --course 1 --hole 3 --holes 18 --weather 0 --character 4", {"EVERGREEN_NIGHT": "1", "EVERGREEN_MOOD": "3"}, ""),
    "crowd":  (66, "--demo --course 0 --hole 18 --holes 18 --weather 1 --character 5", {"EVERGREEN_CROWD": "3"}, ""),
    "mini":   (70, "--demo --hole 1 --character 0", {"EVERGREEN_EVENT": "minigolf"}, ""),
    "walk":   (60, "--demo --course 5 --hole 5 --character 5", {"EVERGREEN_EVENT": "walk"}, ""),
}


def run(args, **kw):
    kw.setdefault("check", True)
    return subprocess.run([str(a) for a in args], **kw)


def path(*p):
    q = os.path.join(OUT, *p)
    os.makedirs(os.path.dirname(q), exist_ok=True)
    return q


# --- filming ------------------------------------------------------------------------------------------------------------

def film(name):
    seconds, args, env, extra = TAKES[name]
    home = path("set", name, "settings.ini")
    known = "".join(f"stat:critter:{a}=1\n" for a in ANIMALS)   # nothing is discovered for the first time: no messages in the picture
    with open(home, "w", encoding="utf-8") as f:
        f.write("tutorial_seen=1\nlanguage=1\ngraphics=2\nvolume=1\nmusic=0\neffectsvolume=1\nambiencevolume=0.8\nvoicevolume=0.9\n" + known + extra)
    encode = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", f"{W}x{H}", "-r", str(FPS), "-i", "-",
                               "-c:v", "libx264", "-preset", "veryfast", "-crf", "13", "-g", "30", "-pix_fmt", "yuv420p", path("rec", name + ".mp4")],
                              stdin=subprocess.PIPE)
    started = time.time()
    with open(path("log", name + ".txt"), "w") as log:
        code = subprocess.run([EXE, *args.split(), "--size", f"{W}x{H}", "--film", path("rec", name + ".f32"), "--settings-dir", os.path.dirname(home),
                               "--quit-after", str(seconds)], stdout=encode.stdin, stderr=log, env={**os.environ, **env}, timeout=seconds * 4 + 60).returncode
    encode.stdin.close()
    encode.wait()
    print(f"{name}: exit {code}, {length(name):.1f} s in {time.time() - started:.0f} s", flush=True)


def length(name):
    return os.path.getsize(path("rec", name + ".f32")) / (8 * RATE)


def sheet(name):
    step = 2 if length(name) > 40 else 1
    n = int(length(name) / step)
    run(["ffmpeg", "-y", "-v", "error", "-i", path("rec", name + ".mp4"), "-vf",
         f"fps=1/{step}:start_time=0:round=up,scale=384:-1,tile=6x{(n + 6) // 6}", "-frames:v", "1", path("sheet", name + ".png")])
    im = Image.open(path("sheet", name + ".png")).convert("RGB")
    d, f = ImageDraw.Draw(im), ImageFont.truetype(FONT, 26)
    for k in range(n + 1):
        d.text(((k % 6) * 384 + 8, (k // 6) * 216 + 180), f"{k * step}", font=f, fill="yellow", stroke_width=2, stroke_fill="black")
    im.save(path("sheet", name + ".jpg"), quality=82)
    os.remove(path("sheet", name + ".png"))


# --- cutting ------------------------------------------------------------------------------------------------------------

BAR = 60.0 / 94 * 4             # a bar of the title's music (measured), the trailer's measure
MUSIC = {"title": "title", "park": "parkland", "lakes": "lakes", "dune": "links", "beech": "autumn", "alm": "alpine", "cherry": "orchard", "heath": "heath",
         "vine": "vineyard", "winter": "alpine", "night": "lakes", "crowd": "parkland", "mini": "orchard", "walk": "orchard"}
CREAM, AMBER, GLASS = (255, 246, 224), (255, 196, 84), (24, 40, 30)
LINKS = ["reneweller-coding.itch.io/evergreen-open", "github.com/reneweller-coding/EvergreenOpen"]

# The trailer: take, start (s), length (bars), words. The gameplay video: take, start, seconds, title, line below. The first shot
# carries the logo, the last one the links.
TRAILER = [
    ("beech", 0.0, 2, "A cosy arcade golf game"),
    ("park", 8.6, 2, "Eight classic courses"),
    ("lakes", 11.2, 1, ""),
    ("dune", 13.0, 1, ""),
    ("cherry", 11.4, 1, ""),
    ("alm", 15.3, 1, ""),
    ("beech", 12.6, 1, ""),
    ("vine", 12.4, 1, ""),
    ("heath", 7.7, 2, "Three clicks make the swing"),
    ("cherry", 26.4, 2, "Read the green, hole the putt"),
    ("lakes", 43.4, 2, "A dachshund holds the flag"),
    ("winter", 5.3, 2, "Four seasons"),
    ("night", 5.3, 2, "Night rounds by lantern light"),
    ("crowd", 62.1, 1, "Tournaments with a crowd"),
    ("mini", 41.8, 2, "Minigolf"),
    ("walk", 8.4, 1, "And time for a rest"),
    ("title", 2.0, 3, ""),
]
GAMEPLAY = [
    ("park", 0.0, 7.4, "Lindenhain", "Eight courses, played by the game itself"),
    ("park", 7.4, 30.4, "Lindenhain", "A park with ponds and old trees  ·  Ole"),
    ("lakes", 0.0, 59.4, "Silbersee", "Woods and lakes  ·  Tilda"),
    ("dune", 0.0, 37.0, "Dünenkamm", "Links golf by the sea  ·  Mats"),
    ("beech", 0.0, 44.4, "Goldbuche", "Beech woods below the castle  ·  Frieda"),
    ("alm", 24.8, 40.4, "Almwiese", "Alpine meadows  ·  Hinnerk"),
    ("cherry", 0.0, 32.0, "Kirschgarten", "Cherry trees in blossom  ·  Juna"),
    ("heath", 0.0, 52.8, "Heidekamp", "Heather and a windmill  ·  Bruno"),
    ("vine", 0.0, 45.4, "Rebenhang", "Vineyards on terraces  ·  Selma"),
    ("winter", 0.0, 55.4, "Winter", "Every course in every season"),
    ("night", 4.4, 28.8, "Night round", "Lanterns, fireflies and a ball that glows"),
    ("crowd", 35.4, 29.2, "Tournament", "The last hole, with a crowd around the green"),
    ("mini", 34.4, 13.2, "Minigolf", "Nine lanes behind the clubhouse"),
    ("walk", 0.0, 26.0, "A walk", "Stroll across the course, sit down, somebody joins you"),
    ("title", 1.0, 11.0, "Get the game", ""),
]


def font(size):
    return ImageFont.truetype(FONT, size)


def words(d, xy, text, size, fill, anchor="ma", shade=170):
    """Text as the game sets it: a little shadow, thicker than the plain typeface."""
    f = font(size)
    d.text((xy[0], xy[1] + size * 0.05), text, font=f, fill=(0, 0, 0, shade), anchor=anchor, stroke_width=max(1, size // 22), stroke_fill=(0, 0, 0, shade))
    d.text(xy, text, font=f, fill=fill + (255,), anchor=anchor, stroke_width=max(1, size // 40), stroke_fill=fill + (255,))


def logo(width):
    im = Image.open(LOGO).convert("RGBA")
    return im.resize((width, im.height * width // im.width), Image.LANCZOS)


def card_words(text, out):
    """The trailer's words: one line in a dark glass at the bottom, clear of the game's own bar."""
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    w = d.textlength(text, font=font(64)) + 110
    d.rounded_rectangle(((W - w) / 2, 800, (W + w) / 2, 906), 53, fill=GLASS + (205,))
    words(d, (W / 2, 853), text, 64, CREAM, "mm", 0)
    im.save(out)


def card_place(title, line, out):
    """The gameplay video's caption: the place and a line about it, left below the middle."""
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    w = max(d.textlength(title, font=font(56)), d.textlength(line, font=font(34))) + 84
    d.rounded_rectangle((44, 690, 44 + w, 836), 26, fill=GLASS + (215,))
    words(d, (84, 706), title, 56, CREAM, "la", 0)
    words(d, (84, 778), line, 34, AMBER, "la", 0)
    im.save(out)


def card_logo(line, out):
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    lg = logo(1000)
    im.alpha_composite(lg, ((W - lg.width) // 2, 130))
    if line:
        words(ImageDraw.Draw(im), (W / 2, 800), line, 58, CREAM)
    im.save(out)


def card_end(out):
    im = Image.new("RGBA", (W, H), (10, 24, 16, 120))
    lg = logo(860)
    im.alpha_composite(lg, ((W - lg.width) // 2, 90))
    d = ImageDraw.Draw(im)
    words(d, (W / 2, 640), "Free and open source  ·  Windows  ·  Linux  ·  Steam Deck", 52, CREAM)
    for k, l in enumerate(LINKS):
        words(d, (W / 2, 740 + 78 * k), l, 48, AMBER)
    im.save(out)


def piece(k, take, start, seconds, card, out, blur=False, fade=(0.0, 0.0), card_for=None):
    """One shot of the cut: its pictures with the card over them. Every shot is a whole number of pictures long."""
    n = round(seconds * FPS)
    look = "gblur=sigma=14," if blur else ""
    graph = f"[0:v]{look}setpts=PTS-STARTPTS"
    if fade[0]:
        graph += f",fade=t=in:st=0:d={fade[0]}"
    if fade[1]:
        graph += f",fade=t=out:st={n / FPS - fade[1]:.3f}:d={fade[1]}"
    cmd = ["ffmpeg", "-y", "-v", "error", "-ss", f"{start:.3f}", "-i", path("rec", take + ".mp4")]
    if card:
        until = min(card_for or n / FPS, n / FPS)
        cmd += ["-loop", "1", "-framerate", FPS, "-i", card]
        graph += f"[v];[1:v]format=rgba,fade=t=in:st=0.15:d=0.3:alpha=1,fade=t=out:st={until - 0.4:.3f}:d=0.3:alpha=1[c];[v][c]overlay=0:0:shortest=0"
    run(cmd + ["-filter_complex", graph + ",format=yuv420p[o]", "-map", "[o]", "-an", "-frames:v", n, "-r", FPS, "-c:v", "libx264", "-preset", "faster",
               "-crf", "17", "-threads", "6", out])
    return n


def sound_of(take, start, n):
    """The game's own sound of a shot, with soft edges."""
    a = np.memmap(path("rec", take + ".f32"), dtype=np.float32, mode="r").reshape(-1, 2)
    i, m = int(start * RATE), n * RATE // FPS
    s = np.zeros((m, 2), np.float32)
    part = a[i:i + m]
    s[:len(part)] = part
    e = RATE // 25
    s[:e] *= np.linspace(0, 1, e)[:, None]
    s[-e:] *= np.linspace(1, 0, e)[:, None]
    return s


def music_of(name):
    raw = run(["ffmpeg", "-v", "error", "-i", os.path.join(ROOT, "assets", "music", name + ".ogg"), "-f", "f32le", "-ac", "2", "-ar", RATE, "-"],
              capture_output=True).stdout
    a = np.frombuffer(raw, np.float32).reshape(-1, 2).copy()
    return a / np.sqrt(np.mean(a ** 2)) * 0.1   # all pieces equally loud


def finish(parts, mix, out):
    """The shots in a row, the sound at -14 LUFS (measured first, then set, so that nothing pumps)."""
    listing = path("cut", "parts.txt")
    with open(listing, "w") as f:
        f.writelines(f"file '{p}'\n" for p in parts)
    wav = path("cut", "mix.f32")
    mix.astype(np.float32).tofile(wav)
    raw = ["-f", "f32le", "-ar", RATE, "-ac", "2", "-i", wav]
    said = run(["ffmpeg", "-hide_banner", *raw, "-af", "loudnorm=I=-14:TP=-1.5:LRA=11:print_format=json", "-f", "null", "-"], capture_output=True).stderr.decode()
    m = json.loads(said[said.rindex("{"):said.rindex("}") + 1])
    norm = (f"loudnorm=I=-14:TP=-1.5:LRA=11:linear=true:measured_I={m['input_i']}:measured_TP={m['input_tp']}:measured_LRA={m['input_lra']}:"
            f"measured_thresh={m['input_thresh']}:offset={m['target_offset']}")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    run(["ffmpeg", "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", listing, *raw, "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af", norm,
         "-c:a", "aac", "-b:a", "256k", "-ar", "48000", "-shortest", "-movflags", "+faststart", out])
    print(f"{os.path.relpath(out, ROOT)}: {len(mix) / RATE:.1f} s, {os.path.getsize(out) / 1e6:.0f} MB")


def recipe(j):
    """Everything a shot's file depends on: its arguments, its take, its card."""
    (_, take, _, seconds, card, _), _ = j
    drawn = hashlib.md5(Image.open(card).tobytes()).hexdigest() if card else ""
    return round(seconds * FPS), f"{j} {os.path.getmtime(path('rec', take + '.mp4'))} {drawn}"


def make(jobs):
    """Cuts all shots, some at a time; each job is the arguments of piece(). A shot that has not changed keeps its file."""
    def one(j):
        n, says = recipe(j)
        out = j[0][5]
        note = out + ".txt"
        if not (os.path.exists(out) and os.path.exists(note) and open(note, encoding="utf-8").read() == says):
            piece(*j[0], **j[1])
            with open(note, "w", encoding="utf-8") as f:
                f.write(says)
        return n
    with ThreadPoolExecutor(4) as pool:
        return list(pool.map(one, jobs))


def trailer():
    jobs, parts = [], []
    for k, (take, start, bars, text) in enumerate(TRAILER):
        out, card = path("cut", f"t{k:02d}.mp4"), path("cut", f"t{k:02d}.png")
        last = k == len(TRAILER) - 1
        if k == 0:
            card_logo(text, card)
        elif last:
            card_end(card)
        elif text:
            card_words(text, card)
        jobs.append(((k, take, start, bars * BAR, card if text or last else None, out), {"blur": last, "fade": (0.5 if k == 0 else 0.0, 1.2 if last else 0.0),
                                                                                         "card_for": 99 if last else None}))
        parts.append(out)
    ns = make(jobs)
    own = np.concatenate([sound_of(j[0][1], j[0][2], n) for j, n in zip(jobs, ns)])
    tune = music_of("title")[:len(own)]
    mix = own * 0.55
    mix[:len(tune)] += tune
    e = int(RATE * 2.2)
    mix[-e:] *= np.linspace(1, 0, e)[:, None] ** 1.5
    finish(parts, mix, os.path.join(ROOT, "dist", "trailer", "evergreen-open_trailer.mp4"))


def gameplay():
    jobs, parts, marks, at = [], [], [], 0.0
    for k, (take, start, seconds, title, line) in enumerate(GAMEPLAY):
        out, card = path("cut", f"g{k:02d}.mp4"), path("cut", f"g{k:02d}.png")
        first, last = k == 0, k == len(GAMEPLAY) - 1
        card_logo(line, card) if first else card_end(card) if last else card_place(title, line, card)
        cut = GAMEPLAY[k + 1][:2] != (take, start + seconds) if not last else True   # the next shot goes on where this one ends: no fade
        into = not first and GAMEPLAY[k - 1][0] == take
        jobs.append(((k, take, start, seconds, card, out), {"blur": last, "fade": (0.0 if into else 0.4, 1.2 if last else 0.4 if cut else 0.0), "card_for": 99 if last else 6.5}))
        parts.append(out)
        if not marks or marks[-1][1] != title:
            marks.append((int(at), title))
        at += round(seconds * FPS) / FPS
    ns = make(jobs)
    total = sum(ns) * RATE // FPS
    mix, i = np.zeros((total + RATE * 2, 2), np.float32), 0
    for (j, _), n in zip(jobs, ns):
        m = n * RATE // FPS
        mix[i:i + m] += sound_of(j[1], j[2], n) * 0.8
        tune = music_of(MUSIC[j[1]])
        tune = np.concatenate([tune] * (1 + (m + RATE) // len(tune)))[:m + RATE]   # a second longer: the pieces overlap
        e = int(RATE * 1.0)
        tune[:e] *= np.linspace(0, 1, e)[:, None]
        tune[-e:] *= np.linspace(1, 0, e)[:, None]
        mix[i:i + m + RATE] += tune * 0.7
        i += m
    mix = mix[:total]
    e = int(RATE * 2.5)
    mix[-e:] *= np.linspace(1, 0, e)[:, None]
    finish(parts, mix, os.path.join(ROOT, "dist", "trailer", "evergreen-open_gameplay.mp4"))
    texts(marks)


# --- texts --------------------------------------------------------------------------------------------------------------

ABOUT = """A cosy arcade golf game: eight classic courses with woods, lakes and greens, round little golfers, and an animal that trots along and holds the flag for you. Three clicks make a swing, the metres stand on the bar, and the pin is always in the picture.

144 holes, four seasons, night rounds and weather. Tournaments, match play and a tour against sixteen friends who each have a story. Teams on one device, a hole of the day, minigolf, target games, walks, fishing, a sticker book and a terrace to furnish. For one to four players, in English and German, with difficulties and aids for everyone."""
WHERE = """Download it free on itch.io: https://reneweller-coding.itch.io/evergreen-open
Source code on GitHub: https://github.com/reneweller-coding/EvergreenOpen

Early access: version 0.9 is complete to play and looking for people who tell me how it feels.

Free and open source under the AGPL-3.0, for Windows, Linux and the Steam Deck. The music (ACE-Step 1.5), the voices (Qwen3-TTS), some sounds and two ground textures come from AI models run on my own computer; the code was written together with Claude."""
TAGS = ["Evergreen Open", "golf game", "arcade golf", "cosy game", "cozy game", "cute game", "minigolf", "relaxing game", "local multiplayer", "indie game",
        "free game", "open source game", "open source", "raylib", "Windows", "Linux", "Steam Deck"]


def texts(marks=None):
    """dist/trailer/youtube.json, as the upload script reads it; the chapters come with the gameplay video's cut."""
    p = os.path.join(ROOT, "dist", "trailer", "youtube.json")
    j = json.load(open(p, encoding="utf-8")) if os.path.exists(p) else {"game": "Evergreen Open", "videos": {}}
    old = j["videos"].get("gameplay", {}).get("chapters", "")
    chapters = "\n".join(f"{t // 60}:{t % 60:02d} {name}" for t, name in marks) if marks else old
    j["videos"]["trailer"] = {**j["videos"].get("trailer", {}), "file": "evergreen-open_trailer.mp4", "thumbnail": "evergreen-open_trailer.jpg",
                              "title": "Evergreen Open – Trailer | a cosy golf game, free and open source for Windows, Linux and Steam Deck",
                              "description": ABOUT + "\n\n" + WHERE, "tags": TAGS, "category": "Gaming", "language": "en", "notify_subscribers": True}
    j["videos"]["gameplay"] = {**j["videos"].get("gameplay", {}), "file": "evergreen-open_gameplay.mp4", "thumbnail": "evergreen-open_gameplay.jpg",
                               "title": "Evergreen Open – Gameplay | All eight golf courses of the cosy arcade golf game",
                               "description": ABOUT + "\n\nPlayed by the game's own autopilot, with music from its soundtrack.\n\n" + chapters + "\n\n" + WHERE,
                               "chapters": chapters, "tags": TAGS + ["gameplay"], "category": "Gaming", "language": "en", "notify_subscribers": False}
    for v in j["videos"].values():
        assert len(v["title"]) <= 100 and len(v["description"]) <= 5000 and len(",".join(v["tags"])) <= 480, v["title"]
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        json.dump(j, f, indent=1, ensure_ascii=False)


if __name__ == "__main__":
    what, names = (sys.argv[1] if len(sys.argv) > 1 else ""), sys.argv[2:]
    if what == "record":
        with ThreadPoolExecutor(AT_ONCE) as pool:
            list(pool.map(film, names or TAKES))
    elif what == "sheet":
        with ThreadPoolExecutor(6) as pool:
            list(pool.map(sheet, names or [t for t in TAKES if os.path.exists(path("rec", t + ".f32"))]))
    elif what in ("trailer", "gameplay"):
        {"trailer": trailer, "gameplay": gameplay}[what]()
    elif what == "texts":
        texts()
    else:
        sys.exit(__doc__)
