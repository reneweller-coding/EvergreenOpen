"""
Writes assets/licenses/licenses.txt: who and what is in the game, with the licence texts, taken from the sources in
third_party/ and assets/. The page "Über das Spiel" (src/MenuAbout.cpp) shows it; it travels in every package.

  python tools/make_licenses.py

A section starts with "=== name | licence | used for (German) | used for (English)", its text follows.
"""
import os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXT = "third_party/raylib/src/external/"


def read(path):
    return open(path if os.path.isabs(path) else f"{ROOT}/{path}", encoding="utf-8-sig", errors="replace").read().replace("\r\n", "\n")


def clean(text):
    """Comment signs and rules away, no more than one empty line at a time."""
    out = []
    for l in text.split("\n"):
        l = re.sub(r"^\s*(//|/\*|\*\*|\*/|\*)( |$)", "", l).rstrip()
        l = re.sub(r"\*/$", "", l).rstrip()
        out.append("" if re.fullmatch(r"[-=*/ ]{6,}", l) else l)
    return re.sub(r"\n{3,}", "\n\n", "\n".join(out)).strip()


def between(path, start, end, last=False):
    """From the first (or last) line with start to the end of the next one with end."""
    t = read(path)
    i = t.rindex(start) if last else t.index(start)
    i = t.rfind("\n", 0, i) + 1
    j = t.index(end, i) + len(end)
    return clean(t[i:j])


MIT_END = "SOFTWARE."
SECTIONS = [
    ("Evergreen Open", "AGPL 3.0", "Dieses Spiel selbst; Quellcode: github.com/reneweller-coding/EvergreenOpen", "This game itself; source: github.com/reneweller-coding/EvergreenOpen",
     lambda: "Copyright (C) 2026 Rene Weller\n\n" + clean(read("LICENSE"))),
    ("raylib 5.5", "zlib", "Fenster, Grafik, Ton und Eingabe", "Window, graphics, sound and input", lambda: clean(read("third_party/raylib/LICENSE"))),
    ("GLFW", "zlib", "Fenster und Gamepads unter Windows und Linux", "Windows and gamepads on Windows and Linux", lambda: clean(read(EXT + "glfw/LICENSE.md"))),
    ("miniaudio, dr_wav, dr_mp3", "Public Domain / MIT-0", "Tonausgabe", "Sound output",
     lambda: between(EXT + "miniaudio.h", "This software is available as a choice of the following licenses", MIT_END, True)),
    ("stb (image, truetype, vorbis ...)", "Public Domain / MIT", "Bilder, Schrift, OGG-Musik", "Pictures, type, OGG music",
     lambda: between(EXT + "stb_image.h", "This software is available under 2 licenses", "WITH THE SOFTWARE", True)),
    ("cgltf", "MIT", "Figuren laden", "Loading the figures", lambda: between(EXT + "cgltf.h", "Copyright (c) 2018", MIT_END, True)),
    ("glad, Khronos-Header", "MIT", "OpenGL", "OpenGL", lambda: between(EXT + "glad.h", "Copyright (c) 2008-2018 The Khronos Group", "MATERIALS.")),
    ("qoi, qoa, qoaplay", "MIT", "Bild- und Tonformate in raylib", "Picture and sound formats in raylib",
     lambda: between(EXT + "qoaplay.c", "Copyright (c) 2023 Dominic Szablewski", MIT_END)),
    ("m3d", "MIT", "Modellformat in raylib", "A model format in raylib", lambda: between(EXT + "m3d.h", "Copyright (C) 2020 bzt", "SOFTWARE.")),
    ("tinyobj_loader_c", "MIT", "Modellformat in raylib", "A model format in raylib", lambda: between(EXT + "tinyobj_loader_c.h", "The MIT License (MIT)", "THE SOFTWARE.")),
    ("vox_loader", "MIT", "Modellformat in raylib", "A model format in raylib", lambda: between(EXT + "vox_loader.h", "The MIT License (MIT)", "THE SOFTWARE.")),
    ("par_shapes", "MIT", "Formen in raylib", "Shapes in raylib", lambda: between(EXT + "par_shapes.h", "Copyright (c) 2019 Philip Rideout", MIT_END)),
    ("msf_gif", "MIT / Public Domain", "Bildformat in raylib", "A picture format in raylib", lambda: between(EXT + "msf_gif.h", "This software is available under 2 licenses", MIT_END)),
    ("sinfl, sdefl", "MIT / Public Domain", "Packen in raylib", "Compression in raylib", lambda: between(EXT + "sinfl.h", "This software is available under 2 licenses", MIT_END)),
    ("jar_xm, jar_mod", "WTFPL / Public Domain", "Musikformate in raylib", "Music formats in raylib", lambda: clean("\n".join(read(EXT + "jar_xm.h").split("\n")[1:13]))),
    ("Android native_app_glue", "Apache 2.0", "Start der App (nur Android)", "Starting the app (Android only)", lambda: APACHE),
    ("Barlow", "SIL Open Font License 1.1", "Die Schrift im Spiel", "The game's typeface", lambda: clean(read("assets/fonts/Barlow-OFL.txt"))),
    ("Quaternius", "CC0", "Körper der Figuren und Bewegungsdaten", "The figures' bodies and motion data", lambda: clean(read("assets/models/quaternius/LICENSE.txt"))),
]


def apache():
    """The licence's text from the NDK, whose glue it covers."""
    ndk = "C:/Android-Buildtools/sdk/ndk/27.2.12479018"
    t = read(f"{ndk}/NOTICE")
    i = t.index("Apache License\n")
    i = t.rfind("\n", 0, i) + 1
    end = "END OF TERMS AND CONDITIONS"
    body = "\n".join(l.strip() for l in t[i:t.index(end, i) + len(end)].split("\n"))
    return "Copyright (C) 2010 The Android Open Source Project\n\n" + clean(body)


if __name__ == "__main__":
    APACHE = apache()
    out = []
    for name, licence, de, en, text in SECTIONS:
        body = text()
        assert len(body) > 60, name
        out.append(f"=== {name} | {licence} | {de} | {en}\n{body}\n")
        print(f"{name}: {len(body)} characters, {body.splitlines()[0][:70]!r} ... {body.splitlines()[-1][-50:]!r}")
    os.makedirs(f"{ROOT}/assets/licenses", exist_ok=True)
    with open(f"{ROOT}/assets/licenses/licenses.txt", "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
