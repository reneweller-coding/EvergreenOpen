r"""Makes the ambience beds: tools/ambience.txt -> TextureGen (Stable Audio Open, local on the GPU) -> work/ambience,
then of each landscape's two takes the steadier one cut into a seamless loop (the end laid over the start with an
equal-power crossfade, LOOP_S long) -> work/ambience/loops, then judged, then the accepted ones levelled and written
as OGG Vorbis -> assets/sound/amb_<name>.ogg, which src/Audio.cpp plays quietly under the synthesized ambience. Taken
from Dark Concordance's make_audio.py (ambience).

    generate  the takes (GPU: through the GPU card)
    judge     CLAP (a listening model, on the CPU) hears the synthesized ambience of each landscape alone and with the
              bed under it (at the level it gets in the game), against the landscape's description and against "a
              real outdoor field recording" vs "synthetic electronic noise": a bed is a clear gain where the mix sounds
              clearly more natural and no less like its place -> work/ambience/judge.json. Needs the synthesized
              ambience rendered first: Evergreen --audio-test amb --out work/audio_amb
    encode    the accepted beds (judge.json, or --only NAME ...) as OGG; the others' files are removed

    python G:\Tools\Games\gpu_card.py run --label "Evergreen audio: ambience" --timeout 14400 -- ^
        G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_ambience.py generate
    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_ambience.py judge
    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_ambience.py encode [--only NAME ...]
"""
import argparse
import json
import os
import sys

import numpy as np
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_music import below_normal, encode, lufs, nice_run, peak_db  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEXTUREGEN = r"G:\Tools\VRAudio\AmbientSynth\Tools\TextureGen"
PROMPTS = os.path.join(ROOT, "tools", "ambience.txt")
WORK = os.path.join(ROOT, "work", "ambience")
OUT = os.path.join(ROOT, "assets", "sound")
THEMES = ["parkland", "lakes", "links", "autumn", "alpine", "orchard", "heath", "vineyard"]   # ThemeE's order

BED_LUFS = -33.0    # the synthesized ambience measures -27 .. -32 LUFS (--audio-test amb): the bed sits under it
PEAK_DB = -3.0
LOOP_S = 28.0       # the loop's length (s)
XFADE_S = 4.0       # its seam
QUALITY = 2         # OGG Vorbis stereo 44.1 kHz, ~90 kbit/s: a bed ~300 KB
GAIN_NATURAL = 0.08  # how much more natural the mix must sound to count as a clear gain


def names():
    return [line.split("name=")[1].split()[0] for line in open(PROMPTS, encoding="utf-8")
            if "name=" in line and not line.lstrip().startswith("#")]


def describe(name):
    for line in open(PROMPTS, encoding="utf-8"):
        if "name=%s" % name in line and not line.lstrip().startswith("#"):
            return line.split("|")[0].strip()
    return name


def steadiness(x, fs):
    """How even a bed is: the spread of its loudness in 1 s windows (lower is steadier)."""
    win = fs
    rms = [np.sqrt(np.mean(x[i:i + win] ** 2)) for i in range(0, len(x) - win + 1, win // 2)]
    return float(np.std(20.0 * np.log10(np.maximum(rms, 1e-9))))


def generate(only=()):
    """Generates the takes of every bed (or of --only NAME ...: a temporary prompts file of just those lines)."""
    os.makedirs(WORK, exist_ok=True)
    prompts = PROMPTS
    if only:
        prompts = os.path.join(WORK, "prompts_only.txt")
        with open(prompts, "w", encoding="utf-8") as f:
            for line in open(PROMPTS, encoding="utf-8"):
                if "name=" in line and not line.lstrip().startswith("#") and line.split("name=")[1].split()[0] in only:
                    f.write(line)
    nice_run([os.path.join(TEXTUREGEN, ".venv", "Scripts", "python.exe"), "texturegen_worker.py", "--batch", prompts,
              "--model", "sao", "--seconds", "40", "--count", "2", "--seed", "77", "--out-dir", WORK,
              "--negative", "music, melody, singing, speech, talking, voices, traffic, engine, car", "--resume", "--nice"],
             TEXTUREGEN, os.path.join(WORK, "gen.log"))
    loops()


def loops():
    """Each landscape's steadier take as a seamless loop of LOOP_S at BED_LUFS -> work/ambience/loops/<name>.wav."""
    os.makedirs(os.path.join(WORK, "loops"), exist_ok=True)
    for name in names():
        takes = sorted(f for f in os.listdir(WORK) if f.startswith(name + "_") and f.endswith(".wav"))
        if not takes:
            print("%-9s no takes" % name)
            continue
        loaded = [(f,) + sf.read(os.path.join(WORK, f), dtype="float32", always_2d=True) for f in takes]
        f, x, fs = min(loaded, key=lambda t: steadiness(t[1], t[2]))
        x = x[int(0.5 * fs):len(x) - fs]   # the model eases in and out
        n, k = int(LOOP_S * fs), int(XFADE_S * fs)
        x = x[:n + k]
        t = np.linspace(0.0, 1.0, k, dtype=np.float32)[:, None]
        loop = x[:n].copy()
        loop[:k] = x[:k] * np.sin(t * np.pi / 2) + x[n:n + k] * np.cos(t * np.pi / 2)
        gain = min(BED_LUFS - lufs(loop, fs), PEAK_DB - peak_db(loop))
        loop = loop * np.float32(10.0 ** (gain / 20.0))
        sf.write(os.path.join(WORK, "loops", name + ".wav"), loop, fs, subtype="FLOAT")
        print("%-9s %s, %.1f s, steadiness %.2f dB, gain %+.1f dB, %.1f LUFS" % (name, f, len(loop) / fs,
                                                                             steadiness(loop, fs), gain, lufs(loop, fs)))


class Ear:
    """CLAP on the CPU (as Dark Concordance's redo_music.py)."""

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
            x = resample_poly(x, 160, 147).astype(np.float32) if fs == 44100 else resample_poly(x, 48000, fs)
        x = x * np.float32(10.0 ** ((-23.0 - lufs(x, 48000)) / 20.0))
        n = 10 * 48000
        waves = [x[s:s + n] for s in (0, len(x) // 3, max(0, len(x) - n)) if len(x[s:s + n]) > 48000]
        with self.torch.no_grad():
            try:
                inp = self.proc(audio=waves, sampling_rate=48000, return_tensors="pt", padding=True)
            except TypeError:
                inp = self.proc(audios=waves, sampling_rate=48000, return_tensors="pt", padding=True)
            a = self.model.get_audio_features(**inp)
            a = a / a.norm(dim=-1, keepdim=True)
            return (a @ self.text.T).mean(dim=0)


def judge():
    """Synthesized ambience alone against the same with the bed under it."""
    below_normal()
    pair = ["a real outdoor nature field recording", "synthetic electronic noise, artificial computer sound"]
    themes = [n for n in names() if os.path.isfile(os.path.join(WORK, "loops", n + ".wav"))]
    texts = pair + [describe(n) for n in themes]
    ear = Ear(texts)
    result = {}
    for i, name in enumerate(themes):
        synth = os.path.join(ROOT, "work", "audio_amb", "amb_%s_afternoon.wav" % name)
        if not os.path.isfile(synth):
            sys.exit("render the synthesized ambience first: Evergreen --audio-test amb --out work/audio_amb")
        s, fs = sf.read(synth, dtype="float32", always_2d=True)
        b, fb = sf.read(os.path.join(WORK, "loops", name + ".wav"), dtype="float32", always_2d=True)
        if fb != fs:
            sys.exit("rates differ")
        bed = np.concatenate([b] * (len(s) // len(b) + 1))[:len(s)]
        mix = s + bed   # the bed at its game level (the engine plays it at 1.0 of the ambience volume)
        row = {"synth_lufs": round(lufs(s, fs), 1), "bed_lufs": round(lufs(b, fb), 1)}
        for what, x in (("synth", s), ("bed", b), ("mix", mix)):
            sims = ear.hear(x, fs)
            natural = float(self_softmax(sims[:2] * ear.scale, ear.torch)[0])
            row[what] = {"natural": round(natural, 3), "place": round(float(sims[2 + i]), 3)}
        row["gain"] = row["mix"]["natural"] - row["synth"]["natural"] >= GAIN_NATURAL and \
            row["mix"]["place"] >= row["synth"]["place"] - 0.01
        result[name] = row
        print("%-9s synth %.2f nat / %.3f place   bed %.2f / %.3f   mix %.2f / %.3f  -> %s" % (
            name, row["synth"]["natural"], row["synth"]["place"], row["bed"]["natural"], row["bed"]["place"],
            row["mix"]["natural"], row["mix"]["place"], "bed" if row["gain"] else "synth only"), flush=True)
    with open(os.path.join(WORK, "judge.json"), "w", encoding="utf-8") as f:
        json.dump(result, f, indent=1)


def self_softmax(v, torch):
    return torch.softmax(v, dim=0)


def encode_beds(only):
    verdict = {}
    path = os.path.join(WORK, "judge.json")
    if os.path.isfile(path):
        verdict = json.load(open(path, encoding="utf-8"))
    accept = only or [n for n, r in verdict.items() if r.get("gain")]
    total = 0
    for name in names():
        if name not in verdict and name not in only:   # not judged here: its file stays as it is
            continue
        out = os.path.join(OUT, "amb_%s.ogg" % name)
        src = os.path.join(WORK, "loops", name + ".wav")
        if name not in accept or not os.path.isfile(src):
            if os.path.isfile(out):
                os.remove(out)
            print("%-9s synthesized only" % name)
            continue
        x, fs = sf.read(src, dtype="float32", always_2d=True)
        encode(x, fs, out, QUALITY)
        total += os.path.getsize(out)
        print("%-9s %.1f s, %.1f LUFS, %d KB" % (name, len(x) / fs, lufs(x, fs), os.path.getsize(out) // 1024))
    print("beds: %.2f MB" % (total / 1e6))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=["generate", "loops", "judge", "encode"])
    ap.add_argument("--only", nargs="*", default=[], help="generate / encode: only these beds (encode: whatever the judge said)")
    a = ap.parse_args()
    {"generate": lambda: generate(a.only), "loops": loops, "judge": judge}.get(a.what, lambda: encode_beds(a.only))()
