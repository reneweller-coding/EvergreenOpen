r"""Makes the generated short sounds: tools/sfx.txt -> TextureGen (Stable Audio Open, local on the GPU) -> work/sfx,
then the calls cut out of every take -> work/sfx/cuts, then judged by CLAP against the synthesized sound, then the clear
winners levelled and written as OGG Vorbis -> assets/sound/sfx/<name>_<n>.ogg (mono one-shots; rain.ogg a stereo loop).
src/Samples.cpp loads them; a sound without files stays synthesized (src/Sfx.cpp, src/Ambience.cpp).

    generate  the takes (GPU: through the GPU card)
    cut       every take's calls (an onset follower: the loud stretches, short gaps merged) -> work/sfx/cuts/*.wav;
              rain: a seamless loop
    judge     CLAP (a listening model, on the CPU) hears every cut and the synthesized sound (rendered by
              Evergreen --audio-test sfx amb --out work/audio_synth) against the sound's description, its neighbours'
              descriptions and "synthetic electronic sound": a cut counts where it names itself clearly better than the
              synthesized sound does -> work/sfx/judge.json
    encode    the accepted cuts (judge.json, or --only NAME ...: its best cuts) levelled to the synthesized sound's
              loudness as OGG; the others' files are removed. The rain is a stereo loop, assets/sound/rain.ogg: CLAP
              found the take alone no clear gain over the synthesized rain, but the two together (the take as the bed,
              the synthesized drops over it) clearly more like rain and less like a hiss -- judged in the mix (verify)
    verify    the game's renders (Evergreen --audio-test sfx amb --out work/audio): each sound as played against the
              synthesized one alone (<ref>_synth.wav), heard and measured (LUFS)

    python G:\Tools\Games\gpu_card.py run --label "Evergreen sound" --below-normal --timeout 3600 -- ^
        G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_sfx.py generate [--only NAME ...]
    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_sfx.py cut
    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_sfx.py judge
    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_sfx.py encode [--only NAME ...]
    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_sfx.py verify
"""
import argparse
import glob
import json
import os
import sys

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_music import below_normal, encode, lufs, nice_run, peak_db  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEXTUREGEN = r"G:\Tools\VRAudio\AmbientSynth\Tools\TextureGen"
PROMPTS = os.path.join(ROOT, "tools", "sfx.txt")
WORK = os.path.join(ROOT, "work", "sfx")
CUTS = os.path.join(WORK, "cuts")
OUT = os.path.join(ROOT, "assets", "sound", "sfx")
TAKES = 4           # takes a prompt
QUALITY = 3         # OGG Vorbis mono 44.1 kHz: a one-shot second ~10 KB
GAIN = 0.12         # how much more surely a cut must name itself than the synthesized sound does

# Per sound: the synthesized reference (a WAV of --audio-test), what CLAP should hear, the length a cut may have (s),
# the gap that still joins two calls into one cut (s), how many variants to keep, the target loudness (LUFS; None: the
# reference's own; the far creatures at -20, src/Ambience.cpp brings them to their place in the mix) and the group whose
# descriptions compete.
SOUNDS = {
    "sheep": ("amb_creature_sheep", "a sheep bleating", 0.35, 2.2, 0.35, 3, -20.0, "far"),
    "raven": ("amb_creature_raven", "a raven croaking", 0.2, 2.5, 0.4, 3, -20.0, "far"),
    "churchbell": ("amb_creature_churchbell", "a church bell ringing", 1.5, 7.0, 0.6, 2, -20.0, "far"),
    "lark": ("amb_creature_lark", "a skylark singing", 2.0, 8.0, 0.4, 2, -20.0, "far"),
    "gull": ("amb_creature_gull", "seagulls calling", 0.3, 3.0, 0.3, 3, -20.0, "far"),
    "rain": ("amb_rain_heavy", "rain falling on leaves and grass", 10.0, 10.0, 0.0, 1, -24.0, "far"),
    "dog_bark": ("sfx_dog_bark", "a small dog barking", 0.08, 0.7, 0.08, 3, None, "pet"),
    "dog_yip": ("sfx_dog_yip", "a puppy yipping", 0.06, 0.8, 0.08, 3, None, "pet"),
    "dog_whine": ("sfx_dog_whine", "a dog whining", 0.3, 1.6, 0.15, 3, None, "pet"),
    "badger": ("sfx_badger_huff", "a badger huffing and grunting", 0.1, 0.9, 0.1, 3, None, "pet"),
    "fox": ("sfx_fox_yip", "a fox yipping", 0.08, 0.8, 0.08, 3, None, "pet"),
    "hedgehog": ("sfx_hedgehog_sniff", "a hedgehog sniffing and snuffling", 0.15, 1.2, 0.12, 3, None, "pet"),
    "duck": ("sfx_duck_quack", "a duck quacking", 0.1, 0.9, 0.1, 3, None, "pet"),
    "squirrel": ("sfx_squirrel_chitter", "a squirrel chattering", 0.2, 1.4, 0.1, 3, None, "pet"),
    "sticker_peel": ("sfx_sticker_peel", "peeling a sticker off paper", 0.15, 1.0, 0.1, 2, None, "foley"),
    "page_turn": ("sfx_page_turn", "turning a page of a book", 0.2, 1.2, 0.12, 2, None, "foley"),
    "windmill": ("sfx_mini_windmill", "a wooden windmill creaking and turning", 0.5, 2.5, 0.25, 2, None, "foley"),
}
SYNTHETIC = "a synthetic electronic sound effect, computer beeps and tones"
# The rain is no call: it competes with what a poor rain sounds like (as the synthesized one did: a hiss).
RAIN_RIVALS = ["white noise, static hiss", "frying food sizzling in a pan", "applause of a crowd", "water running from a tap",
               "a crackling fire"]


def names():
    return [line.split("name=")[1].split()[0] for line in open(PROMPTS, encoding="utf-8")
            if "name=" in line and not line.lstrip().startswith("#")]


def generate(only=()):
    """The takes of every sound (or of --only NAME ...)."""
    os.makedirs(WORK, exist_ok=True)
    prompts = os.path.join(WORK, "prompts_run.txt")
    with open(prompts, "w", encoding="utf-8") as f:
        for line in open(PROMPTS, encoding="utf-8"):
            if "name=" in line and not line.lstrip().startswith("#") and (not only or line.split("name=")[1].split()[0] in only):
                f.write(line)
    nice_run([os.path.join(TEXTUREGEN, ".venv", "Scripts", "python.exe"), "texturegen_worker.py", "--batch", prompts,
              "--model", "sao", "--count", str(TAKES), "--seed", "301", "--out-dir", WORK,
              "--negative", "music, melody, singing, speech, talking, voices, traffic, engine, wind noise, hum",
              "--resume", "--nice"], TEXTUREGEN, os.path.join(WORK, "gen.log"))


def takes_of(name):
    return sorted(f for f in glob.glob(os.path.join(WORK, name + "_sao_*.wav")))


def envelope(m, fs, hop=0.01):
    h = int(hop * fs)
    n = len(m) // h
    return 20.0 * np.log10(np.sqrt(np.mean(m[:n * h].reshape(n, h) ** 2, axis=1)) + 1e-9), h


def segments(m, fs, lo, hi, gap, from_start=False):
    """The calls of a take: stretches within `drop` dB of its loudest 10 ms, gaps shorter than `gap` joined, widened to
    where they fall 40 dB under their own peak; those between lo and hi seconds long. Tried at ever narrower drops (a
    take full of calls only parts at a high threshold), overlapping finds dropped."""
    db, h = envelope(m, fs)
    top = float(np.max(db))
    out = []
    for drop in (26.0, 20.0, 14.0, 9.0):
        on = db > top - drop
        segs, i, n = [], 0, len(on)
        while i < n:
            if not on[i]:
                i += 1
                continue
            j = i
            while j < n:
                k = j + 1
                while k < n and not on[k]:
                    k += 1
                if k < n and (k - j) * h / fs <= gap:
                    j = k
                    continue
                break
            segs.append((i, j + 1))
            i = j + 1
        for a, b in segs:
            p = float(np.max(db[a:b]))
            floor = p - 40.0 if drop >= 20.0 else p - 25.0
            while a > 0 and db[a - 1] > floor and (b - a + 1) * h / fs < hi:
                a -= 1
            while b < n and db[b] > floor and (b - a + 1) * h / fs < hi:
                b += 1
            dur = (b - a) * h / fs
            clean = db[a] < p - 15.0 or (from_start and a == 0)   # not cut off at the start (a bell may strike at once)
            if lo <= dur <= hi and clean and not any(a * h < y and b * h > x for x, y, _ in out):
                out.append((a * h, min(len(m), b * h), p))
    return out


def tidy(x, fs):
    """High pass at 70 Hz (the model's rumble), a 4 ms fade in, a 40 ms fade out."""
    sos = butter(2, 70.0, "highpass", fs=fs, output="sos")
    x = sosfilt(sos, x, axis=0).astype(np.float32)
    a, b = int(0.004 * fs), int(0.04 * fs)
    x[:a] *= np.linspace(0.0, 1.0, a, dtype=np.float32)[:, None] if x.ndim > 1 else np.linspace(0.0, 1.0, a, dtype=np.float32)
    x[-b:] *= np.linspace(1.0, 0.0, b, dtype=np.float32)[:, None] if x.ndim > 1 else np.linspace(1.0, 0.0, b, dtype=np.float32)
    return x


def declick(x, fs, factor=5.0):
    """The model's odd spikes (a single sample-to-sample jump far above the take's own): a few ms around each replaced
    by a straight line, so the rain keeps its drops and loses its clicks."""
    m = x.mean(axis=1)
    d = np.abs(np.diff(m))
    limit_ = factor * float(np.percentile(d, 99.9))
    w = int(0.002 * fs)
    fixed = 0
    for k in np.nonzero(d > limit_)[0]:
        a, b = max(0, k - w), min(len(x) - 1, k + w)
        t = np.linspace(0.0, 1.0, b - a + 1, dtype=np.float32)[:, None]
        x[a:b + 1] = x[a] * (1.0 - t) + x[b] * t
        fixed += 1
    return x, fixed


def loop(x, fs, seconds, xfade=3.0):
    """A seamless stereo loop: the end laid over the start with an equal-power crossfade."""
    x = x[int(0.5 * fs):]
    n, k = int(seconds * fs), int(xfade * fs)
    x = x[:n + k]
    t = np.linspace(0.0, 1.0, k, dtype=np.float32)[:, None]
    y = x[:n].copy()
    y[:k] = x[:k] * np.sin(t * np.pi / 2) + x[n:n + k] * np.cos(t * np.pi / 2)
    return y


def cut():
    os.makedirs(CUTS, exist_ok=True)
    for f in glob.glob(os.path.join(CUTS, "*.wav")):
        os.remove(f)
    for name in names():
        ref, desc, lo, hi, gap, keep, target, group = SOUNDS[name]
        count = 0
        for t, path in enumerate(takes_of(name)):
            x, fs = sf.read(path, dtype="float32", always_2d=True)
            if name == "rain":
                y, fixed = declick(loop(x, fs, lo), fs)
                # softer: rain on leaves and grass, not on a tin roof (and no crackle left to click)
                y = sosfilt(butter(2, 7500.0, "lowpass", fs=fs, output="sos"), y, axis=0).astype(np.float32)
                sf.write(os.path.join(CUTS, "rain_%d_0.wav" % t), y, fs, subtype="FLOAT")
                count += 1
                continue
            m = x.mean(axis=1)
            segs = sorted(segments(m, fs, lo, hi, gap, name == "churchbell"), key=lambda s: -s[2])[:4]
            for k, (a, b, p) in enumerate(sorted(segs)):
                pre = int(0.02 * fs)
                y = tidy(m[max(0, a - pre):b].copy(), fs)
                sf.write(os.path.join(CUTS, "%s_%d_%d.wav" % (name, t, k)), y, fs, subtype="FLOAT")
                count += 1
        print("%-13s %d takes -> %d cuts" % (name, len(takes_of(name)), count))


class Ear:
    """CLAP on the CPU (as make_ambience.py), for short sounds: a clip is heard whole (repeat-padded by the processor)."""

    def __init__(self, texts):
        os.environ.setdefault("HF_HUB_OFFLINE", "1")
        import torch
        from transformers import ClapModel, ClapProcessor
        torch.set_num_threads(6)
        self.torch = torch
        self.model = ClapModel.from_pretrained("laion/clap-htsat-unfused").eval()
        self.proc = ClapProcessor.from_pretrained("laion/clap-htsat-unfused")
        with torch.no_grad():
            t = self.model.get_text_features(**self.proc(text=texts, return_tensors="pt", padding=True))
        self.text = t / t.norm(dim=-1, keepdim=True)
        self.scale = float(self.model.logit_scale_a.exp())

    def hear(self, x, fs):
        from scipy.signal import resample_poly
        x = x.mean(axis=1) if x.ndim > 1 else x
        if fs != 48000:
            x = resample_poly(x, 160, 147).astype(np.float32) if fs == 44100 else resample_poly(x, 48000, fs).astype(np.float32)
        x = x * np.float32(10.0 ** ((-20.0 - lufs(x, 48000)) / 20.0))
        x = x[:10 * 48000]
        with self.torch.no_grad():
            try:
                inp = self.proc(audio=[x], sampling_rate=48000, return_tensors="pt", padding=True)
            except TypeError:
                inp = self.proc(audios=[x], sampling_rate=48000, return_tensors="pt", padding=True)
            a = self.model.get_audio_features(**inp)
            a = a / a.norm(dim=-1, keepdim=True)
            return (a @ self.text.T)[0]


def events(x, fs, gap=0.5):
    """The separate events of a reference file (--audio-test writes a creature three times, a second apart)."""
    m = x.mean(axis=1)
    db, h = envelope(m, fs)
    on = db > float(np.max(db)) - 45.0
    out, i = [], 0
    while i < len(on):
        if not on[i]:
            i += 1
            continue
        j = i
        while j < len(on) and (on[j] or (j + int(gap / 0.01) < len(on) and on[j:j + int(gap / 0.01)].any())):
            j += 1
        out.append(x[i * h:j * h])
        i = j
    return out or [x]


def scorer(ear, name):
    """How surely CLAP names a sound as itself among its group's descriptions and "synthetic" -> (own, synthetic)."""
    order = list(SOUNDS)
    rivals = [i for i, n in enumerate(order) if SOUNDS[n][7] == SOUNDS[name][7] and n != "rain"] + [len(order)]
    if name == "rain":   # rain against a hiss, a sizzle ...; "synthetic" is the white noise
        rivals = [order.index("rain"), len(order) + 1] + list(range(len(order) + 2, len(order) + 1 + len(RAIN_RIVALS)))
    own = rivals.index(order.index(name))

    def score(x, fs):
        sims = ear.hear(x, fs)
        p = ear.torch.softmax(sims[rivals] * ear.scale, dim=0)
        return float(p[own]), float(p[1] if name == "rain" else p[-1])
    return score


def make_ear():
    return Ear([SOUNDS[n][1] for n in SOUNDS] + [SYNTHETIC] + RAIN_RIVALS)


def verify(audio_dir):
    """In the game's own mix (Evergreen --audio-test sfx amb --out DIR writes <ref>.wav as played and <ref>_synth.wav
    where a generated take stands in): both heard and measured."""
    below_normal()
    ear = make_ear()
    for name in SOUNDS:
        ref = SOUNDS[name][0]
        a, b = os.path.join(audio_dir, ref + ".wav"), os.path.join(audio_dir, ref + "_synth.wav")
        if not os.path.isfile(b):
            continue
        score = scorer(ear, name)
        row = []
        for path in (a, b):
            x, fs = sf.read(path, dtype="float32", always_2d=True)
            parts = [x] if name == "rain" else [p for p in events(x, fs) if len(p) > 0.05 * fs]
            s = [score(p, fs) for p in parts]
            row.append((float(np.mean([u for u, _ in s])), float(np.mean([v for _, v in s])), lufs(x, fs)))
        print("%-13s played %.2f (synthetic %.2f) %6.1f LUFS   synthesized %.2f (synthetic %.2f) %6.1f LUFS" % (
            name, row[0][0], row[0][1], row[0][2], row[1][0], row[1][1], row[1][2]), flush=True)


def judge(synth_dir):
    below_normal()
    todo = [n for n in names() if glob.glob(os.path.join(CUTS, n + "_*.wav"))]
    ear = make_ear()
    result = {}
    for name in todo:
        ref, desc, lo, hi, gap, keep, target, group = SOUNDS[name]
        score = scorer(ear, name)

        rpath = os.path.join(synth_dir, ref + ".wav")
        row = {"cuts": {}}
        if os.path.isfile(rpath):
            r, fr = sf.read(rpath, dtype="float32", always_2d=True)
            parts = [r] if name == "rain" else events(r, fr)
            s = [score(p, fr) for p in parts if len(p) > 0.05 * fr]
            row["synth"] = round(float(np.mean([a for a, _ in s])), 3)
            row["synth_synthetic"] = round(float(np.mean([b for _, b in s])), 3)
            row["synth_lufs"] = round(lufs(r, fr), 1)
        else:
            print("%-13s no reference %s: render it first (Evergreen --audio-test sfx --out %s)" % (name, rpath, synth_dir))
            row["synth"], row["synth_synthetic"] = 0.0, 1.0
        for path in sorted(glob.glob(os.path.join(CUTS, name + "_*.wav"))):
            x, fs = sf.read(path, dtype="float32", always_2d=True)
            a, b = score(x, fs)
            row["cuts"][os.path.basename(path)[:-4]] = {"own": round(a, 3), "synthetic": round(b, 3), "sec": round(len(x) / fs, 2)}
        best = sorted(row["cuts"].items(), key=lambda kv: -kv[1]["own"])
        accept = [k for k, v in best if v["own"] >= row["synth"] + GAIN and v["own"] >= 0.35 and v["synthetic"] < 0.5][:keep]
        row["accept"] = accept
        result[name] = row
        print("%-13s synth %.2f (synthetic %.2f)  best cuts %s  -> %s" % (
            name, row["synth"], row["synth_synthetic"],
            ", ".join("%s %.2f" % (k.split(name + "_")[1], v["own"]) for k, v in best[:4]),
            "%d generated" % len(accept) if accept else "synthesized"), flush=True)
    with open(os.path.join(WORK, "judge.json"), "w", encoding="utf-8") as f:
        json.dump(result, f, indent=1)


def limit(x, ceiling_db=-1.0, soft_db=6.0):
    """Peaks over the ceiling: up to soft_db rounded off softly (tanh: a drop's or a bark's spike, the body keeps its
    loudness), the rest by turning the whole sound down."""
    c = 10.0 ** (ceiling_db / 20.0)
    over = peak_db(x) - ceiling_db
    if over > soft_db:
        x = x * np.float32(10.0 ** (-(over - soft_db) / 20.0))
    if over > 0.0:
        x = (c * np.tanh(x / c)).astype(np.float32)
    return x


def encode_all(only, levels):
    verdict = json.load(open(os.path.join(WORK, "judge.json"), encoding="utf-8"))
    os.makedirs(OUT, exist_ok=True)
    total = 0
    for name, row in verdict.items():
        if only and name not in only:
            continue
        if name == "rain" and not only:   # judged in the mix (verify), encoded only when asked for: --only rain
            continue
        ref, desc, lo, hi, gap, keep, target, group = SOUNDS[name]
        for f in glob.glob(os.path.join(OUT, name + "_*.ogg")) + ([os.path.join(os.path.dirname(OUT), "rain.ogg")] if name == "rain" and
                                                                  os.path.isfile(os.path.join(os.path.dirname(OUT), "rain.ogg")) else []):
            os.remove(f)
        accept = row["accept"] if not only else sorted(row["cuts"], key=lambda k: -row["cuts"][k]["own"])[:keep]
        if not accept:
            print("%-13s synthesized" % name)
            continue
        goal = levels.get(name, target if target is not None else row.get("synth_lufs", -24.0))
        for i, cutname in enumerate(accept, start=1):
            x, fs = sf.read(os.path.join(CUTS, cutname + ".wav"), dtype="float32", always_2d=True)
            x = x if name == "rain" else x.mean(axis=1, keepdims=True)
            x = x * np.float32(10.0 ** ((goal - lufs(x, fs)) / 20.0))
            # the rain's loudest drops rounded off well under full scale: a bed, never a crackle
            x = limit(x, -9.0, 12.0) if name == "rain" else limit(x)
            out = os.path.join(os.path.dirname(OUT), "rain.ogg") if name == "rain" else os.path.join(OUT, "%s_%d.ogg" % (name, i))
            encode(x, fs, out, QUALITY)
            total += os.path.getsize(out)
            print("%-13s %-22s %.2f s %6.1f LUFS %5.1f dB peak %5d B" % (name, os.path.basename(out), len(x) / fs, lufs(x, fs),
                                                                       peak_db(x), os.path.getsize(out)))
    print("sfx: %.2f MB" % (total / 1e6))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=["generate", "cut", "judge", "encode", "verify"])
    ap.add_argument("--only", nargs="*", default=[], help="generate / encode: only these sounds")
    ap.add_argument("--synth", default=os.path.join(ROOT, "work", "audio_synth"), help="judge: the synthesized references")
    ap.add_argument("--level", nargs="*", default=[], help="encode: NAME=LUFS overrides")
    ap.add_argument("--audio", default=os.path.join(ROOT, "work", "audio"), help="verify: the game's renders")
    a = ap.parse_args()
    if a.what == "generate":
        generate(a.only)
    elif a.what == "cut":
        cut()
    elif a.what == "judge":
        judge(a.synth)
    elif a.what == "verify":
        verify(a.audio)
    else:
        encode_all(a.only, {k: float(v) for k, v in (s.split("=") for s in a.level)})
