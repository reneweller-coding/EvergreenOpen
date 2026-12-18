r"""Makes EVERGREEN OPEN's music: tools/music.json -> the AudioGenerator's soundtrack mode (ACE-Step 1.5, local on the
GPU) -> work/music, then every cue's takes levelled to one loudness, chained into one loop (take 1, take 2: each take
whole bars long, the next one coming in under an equal-power crossfade of whole beats before the bar line), resampled
to the engine's 44.1 kHz and written as OGG Vorbis to assets/music/<cue>.ogg. The game streams that file looping
(src/Audio.cpp), so the takes alternate without a gap and without leaving the beat. The fanfare (a oneshot) keeps the
take that ends most clearly, its ring-out faded. Taken from Earthshine's tools/make_music.py (the loop handling of
07.11.2026: a take whose song ends early is cut at the bar line before its ending).

    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_music.py [--only CUE ...]
        [--encode-only] [--force] [--check]

Every GPU run goes through the GPU card (several sessions share the card):

    python G:\Tools\Games\gpu_card.py run --label "Evergreen audio" --timeout 14400 -- ^
        G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_music.py

The generator runs below normal priority, its library copy goes to work/music/library (the generator's own folder
stays untouched). Needs numpy, scipy and soundfile (the AudioGenerator's venv has them) and ffmpeg with libvorbis on
the PATH. --encode-only and --check use the CPU only (no card needed).
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile

import numpy as np
import soundfile as sf
from scipy.signal import lfilter, resample_poly

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SPEC = os.path.join(ROOT, "tools", "music.json")
AUDIOGEN = r"G:\Tools\PythonSkripts\AudioGenerator"
RATE = 44100         # the engine's rate (src/Synth.h): the stream needs no resampling at run time

# The synthesized pieces measure about -20.4 LUFS (the title -19.9, the fanfare -15.9; Evergreen --audio-test music);
# the generated ones sit there too, so the engine's levels (ROUND 0.85, ROUND_SOFT 0.28 of the music volume) keep
# their balance with the effects (hits -15 .. -18, jingles -16 .. -19).
LUFS = {"title": -20.0, "results": -21.0, "fanfare": -16.5}
LUFS_DEFAULT = -20.5
PEAK_DB = -1.0
QUALITY = 3          # OGG Vorbis ~110 kbit/s stereo: all the music in ~15 MB
FORCE = False
XFADE = 1.5          # seconds the next take takes to come in (rounded to whole beats, 1..2 s)
SILENT_DB = 20.0     # a take's end is silent where it stays this far under the take's level
MICRO = 0.010        # the join of a cut take into its own start: crossfaded over this long (no click)
NOWIN = 0x08000000 if os.name == "nt" else 0


def kweight(x, fs):
    """BS.1770 K-weighting: a high shelf (+4 dB above ~1.7 kHz) and a high pass at ~38 Hz."""
    g, q, fc = 3.999843853973347, 0.7071752369554196, 1681.974450955533
    a = 10.0 ** (g / 40.0)
    w0 = 2.0 * np.pi * fc / fs
    alpha = np.sin(w0) / (2.0 * q)
    c, s = np.cos(w0), 2.0 * np.sqrt(a) * alpha
    b1 = [a * ((a + 1) + (a - 1) * c + s), -2 * a * ((a - 1) + (a + 1) * c), a * ((a + 1) + (a - 1) * c - s)]
    a1 = [(a + 1) - (a - 1) * c + s, 2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - s]
    q, fc = 0.5003270373238773, 38.13547087602444
    w0 = 2.0 * np.pi * fc / fs
    alpha = np.sin(w0) / (2.0 * q)
    b2 = [1.0, -2.0, 1.0]
    a2 = [1.0 + alpha, -2.0 * np.cos(w0), 1.0 - alpha]
    return lfilter(b2, a2, lfilter(b1, a1, x, axis=0), axis=0)


def lufs(x, fs):
    """Integrated loudness (BS.1770-4: 400 ms blocks, 75 % overlap, absolute and relative gate)."""
    if x.ndim == 1:
        x = x[:, None]
    y = kweight(x, fs)
    block, hop = int(0.4 * fs), int(0.1 * fs)
    if len(y) < block:
        block = hop = len(y)
    power = np.array([np.mean(y[i:i + block] ** 2, axis=0).sum() for i in range(0, len(y) - block + 1, hop)])
    loud = -0.691 + 10.0 * np.log10(np.maximum(power, 1e-12))
    power = power[loud > -70.0]
    if not len(power):
        return -70.0
    rel = -0.691 + 10.0 * np.log10(power.mean()) - 10.0
    gated = power[-0.691 + 10.0 * np.log10(power) > rel]
    return -0.691 + 10.0 * np.log10(gated.mean())


def peak_db(x):
    return 20.0 * np.log10(max(1e-9, float(np.max(np.abs(x)))))


def encode(data, fs, path, quality):
    """Writes OGG Vorbis through ffmpeg and checks the decoded length (a loop must stay sample-exact)."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    fd, tmp = tempfile.mkstemp(suffix=".wav")
    os.close(fd)
    try:
        sf.write(tmp, data.astype(np.float32), fs, subtype="FLOAT")
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", str(quality),
                        path], check=True, creationflags=NOWIN)
    finally:
        os.remove(tmp)


def decode(path):
    """Reads an OGG back as the game hears it (through ffmpeg: soundfile's Vorbis may be missing)."""
    fd, tmp = tempfile.mkstemp(suffix=".wav")
    os.close(fd)
    try:
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", path, "-c:a", "pcm_f32le", tmp], check=True,
                       creationflags=NOWIN)
        x, fs = sf.read(tmp, dtype="float32", always_2d=True)
    finally:
        os.remove(tmp)
    return x, fs


def nice_run(cmd, cwd, log):
    """Runs the generator below normal priority, its output into a log file."""
    env = dict(os.environ, PYTHONUTF8="1")
    flags = 0x08004000 if os.name == "nt" else 0   # BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW
    with open(log, "w", encoding="utf-8") as out:
        r = subprocess.run(cmd, cwd=cwd, env=env, stdout=out, stderr=subprocess.STDOUT, creationflags=flags)
    if r.returncode:
        sys.exit("generator failed (%d), see %s" % (r.returncode, log))


def below_normal():
    """Runs this process below normal priority (the machine is shared)."""
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00004000)
    else:
        try:
            os.nice(10)
        except OSError:
            pass


def block_db(x, fs, sec=0.05):
    """The level of every `sec` block (mono, dBFS RMS)."""
    mono = x.mean(axis=1)
    w = max(1, int(sec * fs))
    b = len(mono) // w
    if b == 0:
        return np.array([-120.0]), w
    rms = np.sqrt(np.mean(mono[:b * w].reshape(b, w) ** 2, axis=1) + 1e-12)
    return 20.0 * np.log10(rms), w


def music_end(x, fs):
    """Where the music stops: the end of the last 50 ms block within SILENT_DB of the take's level."""
    db, w = block_db(x, fs)
    whole = 20.0 * np.log10(np.sqrt(np.mean(x.mean(axis=1) ** 2)) + 1e-12)
    loud = np.nonzero(db > whole - SILENT_DB)[0]
    return len(x) if not len(loud) else min(len(x), (int(loud[-1]) + 1) * w)


def bar_length(cue, take, n, fs):
    """A take's bar in samples, on the file's own grid: its length over its whole bars."""
    bpm = float(take.get("bpm_measured") or cue.get("bpm") or 120.0)
    beats = int(str(cue.get("timesig", "4")).split("/")[0] or 4)
    bars = int(take.get("bars") or 0) or max(1, int(round(n / (fs * 60.0 / bpm * beats))))
    return n / bars, bars, beats


def seam_jumps(x):
    """True where the end does not meet the start: a jump well above the take's own steps at its end."""
    jump = float(np.max(np.abs(x[-1] - x[0])))
    steps = np.max(np.abs(np.diff(x[-2048:], axis=0)), axis=1)
    return jump > 0.01 and jump > 4.0 * float(np.percentile(steps, 99))


class Take:
    """One take made ready for the chain (see Earthshine's make_music.py): `src` the whole file (levelled), `body` the
    part that plays (whole bars from the start), `runin` where its run-in ends in `src`."""

    def __init__(self, src, body_len, runin, beat, bar, note):
        self.src, self.n, self.runin, self.beat, self.bar, self.note = src, body_len, runin, beat, bar, note

    @property
    def body(self):
        return self.src[:self.n]

    def run_in(self, x):
        return self.src[self.runin - x:self.runin]

    def carry(self, k):
        rest = self.src[self.runin:self.runin + k] if self.runin < len(self.src) else self.src[:k]
        if len(rest) < k:
            rest = np.concatenate([rest, np.zeros((k - len(rest), self.src.shape[1]), np.float32)])
        return rest

    def scale(self, g):
        self.src = self.src * np.float32(g)


def tidy(x, fs, cue, take):
    """One take as a loop of whole bars; a take whose song ends early is cut at the bar line before its ending."""
    bar, bars, beats = bar_length(cue, take, len(x), fs)
    beat = bar / beats
    end = music_end(x, fs)
    tail = len(x) - end
    if tail <= 0.25 * fs:
        keep, note = bars, "whole"
        if seam_jumps(x):
            d = int(0.003 * fs)
            ramp = (0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, d)))[:, None].astype(np.float32)
            x = x.copy()
            x[:d] *= ramp
            x[-d:] *= ramp[::-1]
            note = "whole, seam dipped"
        n = len(x)
    else:
        keep = max(1, min(bars, int(np.floor(end / bar + 0.15))))
        n = int(round(keep * bar))
        note = "cut to %d of %d bars (silent %.2f s)" % (keep, bars, tail / fs)
    whole = 20.0 * np.log10(np.sqrt(np.mean(x[:n].mean(axis=1) ** 2)) + 1e-12)
    lines = [keep] + [b for b in range(4 * ((keep - 1) // 4), 3, -4)]
    runin, best = n, -200.0
    for b in lines:
        e = n if b == keep else int(round(b * bar))
        db, _ = block_db(x[max(0, e - int(0.3 * fs)):e], fs)
        lvl = float(np.min(db))
        if lvl > best:
            runin, best = e, lvl
        if lvl > whole - 18.0:
            runin = e
            break
    if runin != n:
        note += ", runs in at bar %d" % int(round(runin / bar))
    return Take(x, n, runin, beat, bar, note)


def chain(takes, fs):
    """The takes as one loop: each body plays whole; over its last X samples it fades out (cos) while the next take's
    run-in fades in (sin). The last take leads into the first: the file loops seamlessly. Returns (loop, beats)."""
    beat = min(t.beat for t in takes)
    nbeats = max(1, int(round(XFADE * fs / beat)))
    while nbeats > 1 and nbeats * beat > 2.0 * fs:
        nbeats -= 1
    while nbeats * beat < 1.0 * fs and nbeats < 8:
        nbeats += 1
    total = sum(t.n for t in takes)
    out = np.zeros((total, takes[0].src.shape[1]), np.float32)
    k = int(MICRO * fs)
    ramp = np.linspace(1.0, 0.0, k, dtype=np.float32)[:, None]
    pos = 0
    for i, take in enumerate(takes):
        nxt = takes[(i + 1) % len(takes)]
        x = int(round(min(nbeats * beat, 0.45 * take.n, 0.9 * nxt.runin)))
        t = (np.arange(x, dtype=np.float64) + 0.5) / x
        fout = np.cos(0.5 * np.pi * t)[:, None].astype(np.float32)
        fin = np.sin(0.5 * np.pi * t)[:, None].astype(np.float32)
        body, n = take.body, take.n
        out[pos:pos + n - x] += body[:n - x]
        out[pos + n - x:pos + n] += body[n - x:] * fout + nxt.run_in(x) * fin
        at = (pos + n) % total
        seg = nxt.carry(k) * ramp
        first = min(k, total - at)
        out[at:at + first] += seg[:first]
        if first < k:
            out[:k - first] += seg[first:]
        pos += n
    pos = 0
    for take in takes:
        m = min(k, take.n)
        out[pos:pos + m] -= take.body[:m] * ramp[:m]
        pos += take.n
    return out, nbeats


def to_rate(x, fs):
    """The engine's rate (48 kHz -> 44.1 kHz: 147/160)."""
    if fs == RATE:
        return x
    from math import gcd
    g = gcd(RATE, int(fs))
    return resample_poly(x, RATE // g, int(fs) // g, axis=0).astype(np.float32)


def oneshot(sources, fs_of):
    """The fanfare: of its takes the one that ends most clearly (the last half second quietest against its body), from
    its first sound, the ring-out faded over its last 0.6 s."""
    best = None
    for s in sources:
        x, fs = sf.read(s, dtype="float32", always_2d=True)
        end = music_end(x, fs)
        x = x[:min(len(x), end + int(0.4 * fs))]
        db, w = block_db(x, fs)
        body = float(np.max(db))
        last = float(np.mean(db[-int(0.5 * fs / w):]))
        score = body - last
        if best is None or score > best[0]:
            best = (score, x, fs, os.path.basename(s))
    score, x, fs = best[0], best[1], best[2]
    f = int(0.6 * fs)
    x = x.copy()
    x[-f:] *= np.cos(np.linspace(0.0, 1.0, f, dtype=np.float32) * np.pi / 2)[:, None]
    return x, fs, "kept %s (ends %.1f dB under its peak)" % (best[3], score)


def check(path):
    """How the file plays in the game: length, loudness, mono loss, the longest hole under -45 dBFS across two passes,
    the step at the wrap against the file's own steps. Returns a line."""
    x, fs = decode(path)
    two = np.concatenate([x, x[:int(5 * fs)]])
    db, w = block_db(two, fs)
    quiet = db < -45.0
    run = best = 0
    for q in quiet[int(0.5 * fs / w):]:
        run = run + 1 if q else 0
        best = max(best, run)
    jump = float(np.max(np.abs(x[-1] - x[0])))
    steps = float(np.percentile(np.max(np.abs(np.diff(x[:20000], axis=0)), axis=1), 99))
    loud = lufs(x, fs)
    mono = lufs(x.mean(axis=1, keepdims=True).repeat(2, axis=1), fs)
    return "%6.1f s %5.1f LUFS peak %5.1f dB, mono %+.1f dB, longest hole %.2f s, wrap step %.4f (steps %.4f), %d Hz" % (
        len(x) / fs, loud, peak_db(x), mono - loud, best * w / fs, jump, steps, fs)


FIT = ["cosy warm acoustic folk music", "gentle cafe jazz with piano and brushes", "calm storybook film music",
       "light playful acoustic music with ukulele and marimba", "gentle alpine folk waltz with accordion",
       "breezy celtic folk with tin whistle"]
OFF = ["loud rock with electric guitars", "EDM dance club track", "dark ominous horror score", "aggressive heavy metal",
       "hip hop beat with rap", "epic orchestral battle music", "harsh noise"]
VOCAL = ["instrumental music without singing", "a person singing, vocals, lyrics"]


def hear(paths):
    """CLAP (a listening model, on the CPU; as Dark Concordance's redo_music.py) hears each file at one loudness: how
    sure it is the piece is instrumental, how much of it the cosy genres claim against loud and dark ones. A take that
    sings or strays is printed with "REDO" (make it again: --only CUE --force)."""
    os.environ.setdefault("HF_HUB_OFFLINE", "1")
    import torch
    from transformers import ClapModel, ClapProcessor
    torch.set_num_threads(6)
    model = ClapModel.from_pretrained("laion/clap-htsat-unfused").eval()
    proc = ClapProcessor.from_pretrained("laion/clap-htsat-unfused")
    texts = VOCAL + FIT + OFF
    with torch.no_grad():
        t = model.get_text_features(**proc(text=texts, return_tensors="pt", padding=True))
    t = t / t.norm(dim=-1, keepdim=True)
    scale = float(model.logit_scale_a.exp())
    for path in paths:
        x, fs = decode(path)
        x = resample_poly(x.mean(axis=1), 160, 147).astype(np.float32) if fs == 44100 else x.mean(axis=1)
        x = x * np.float32(10.0 ** ((-20.0 - lufs(x, 48000)) / 20.0))
        n = 10 * 48000
        waves = [x[int(len(x) * p):int(len(x) * p) + n] for p in (0.05, 0.3, 0.55, 0.8)]
        waves = [w for w in waves if len(w) > 48000]
        with torch.no_grad():
            try:
                inp = proc(audio=waves, sampling_rate=48000, return_tensors="pt", padding=True)
            except TypeError:
                inp = proc(audios=waves, sampling_rate=48000, return_tensors="pt", padding=True)
            a = model.get_audio_features(**inp)
            a = a / a.norm(dim=-1, keepdim=True)
            sims = a @ t.T
        instr = torch.softmax(sims[:, :2] * scale, dim=1)[:, 0]
        genre = torch.softmax(sims[:, 2:] * scale, dim=1)
        cosy = genre[:, :len(FIT)].sum(dim=1)
        best = FIT[int(genre[:, :len(FIT)].mean(dim=0).argmax())]
        bad = float(instr.min()) < 0.5 or float(cosy.min()) < 0.5
        print("%-14s instrumental %.2f (min %.2f)  cosy %.2f (min %.2f)  sounds like: %s%s" % (
            os.path.basename(path), float(instr.mean()), float(instr.min()), float(cosy.mean()), float(cosy.min()),
            best, "  REDO" if bad else ""), flush=True)


def specs(work):
    """The soundtrack specs to run: music.json without the "more" keys (so the main takes' hashes stay as they were),
    and for the cues with "more" a second soundtrack of just those takes (its seeds after the main ones', its own bar
    count), whose files land in work/music/<name>_more. Returns [(spec path, log name)]."""
    spec = json.load(open(SPEC, encoding="utf-8"))
    main = dict(spec, cues=[{k: v for k, v in c.items() if k != "more"} for c in spec["cues"]])
    extra = []
    for c in spec["cues"]:
        if "more" in c:
            cue = {k: v for k, v in c.items() if k != "more"}
            cue.update({k: v for k, v in c["more"].items() if k != "takes"})
            extra.append(cue)
    out = [(os.path.join(work, "spec_main.json"), "gen.log")]
    with open(out[0][0], "w", encoding="utf-8") as f:
        json.dump(main, f, indent=1)
    if extra:
        more = dict(spec, name=spec["name"] + " more", cues=extra, seed=int(spec.get("seed", 1000)) + int(spec.get("takes", 1)),
                    takes=max(int(c["more"].get("takes", 1)) for c in spec["cues"] if "more" in c))
        out.append((os.path.join(work, "spec_more.json"), "gen_more.log"))
        with open(out[1][0], "w", encoding="utf-8") as f:
            json.dump(more, f, indent=1)
    return out


def target(cue):
    return LUFS.get(cue, LUFS_DEFAULT)


def main():
    global FORCE
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--encode-only", action="store_true", help="only level and encode what work/music holds")
    ap.add_argument("--force", action="store_true", help="generate (with --only) / encode again even where unchanged")
    ap.add_argument("--only", nargs="*", default=[], help="only these cues")
    ap.add_argument("--work", default=os.path.join(ROOT, "work", "music"), help="the generator's output")
    ap.add_argument("--check", action="store_true", help="only report how assets/music/*.ogg play")
    ap.add_argument("--hear", action="store_true", help="only let CLAP hear assets/music/*.ogg (CPU)")
    args = ap.parse_args()
    FORCE = args.force
    out = os.path.join(ROOT, "assets", "music")
    if args.hear:
        below_normal()
        hear([os.path.join(out, n) for n in sorted(os.listdir(out)) if n.endswith(".ogg") and
              (not args.only or n[:-4] in args.only)])
        return
    if args.check:
        total = 0
        for name in sorted(os.listdir(out)):
            if name.endswith(".ogg"):
                total += os.path.getsize(os.path.join(out, name))
                print("%-14s %s" % (name, check(os.path.join(out, name))), flush=True)
        print("music: %.1f MB" % (total / 1e6))
        return
    below_normal()
    work = args.work
    os.makedirs(work, exist_ok=True)
    if not args.encode_only:
        for spec, log in specs(work):
            cmd = [os.path.join(AUDIOGEN, "venv", "Scripts", "python.exe"), "main.py", "--soundtrack", spec,
                   "--soundtrack-out", work, "--out", os.path.join(work, "library")]
            if args.only:
                cmd += ["--only", ",".join(args.only)]
                if args.force:
                    cmd += ["--force"]
            nice_run(cmd, AUDIOGEN, os.path.join(work, log))
    found = sorted(d for d in os.listdir(work) if os.path.isfile(os.path.join(work, d, "manifest.json")))
    if not found:
        sys.exit("no manifest.json under " + work)
    total = 0
    # A cue with "more" takes has them in a second soundtrack folder (<name>_more, sorted after the main one): its
    # takes follow the main ones in the chain.
    merged = {}
    for d in found:
        for c in json.load(open(os.path.join(work, d, "manifest.json"), encoding="utf-8"))["cues"]:
            srcs = [os.path.join(work, d, f) for f in c["levels"][0]["files"]]
            if c["id"] in merged:
                merged[c["id"]][1].extend(srcs)
                merged[c["id"]][0]["takes"] = merged[c["id"]][0].get("takes", []) + c.get("takes", [])
            else:
                merged[c["id"]] = (dict(c), srcs)
    for cue, sources in merged.values():
        if args.only and cue["id"] not in args.only:
            continue
        path = os.path.join(out, "%s.ogg" % cue["id"])
        newest = max(os.path.getmtime(s) for s in sources)
        if not FORCE and os.path.isfile(path) and os.path.getmtime(path) >= newest:
            total += os.path.getsize(path)
            print("%-10s =" % cue["id"])
            continue
        if cue["type"] != "loop":
            x, fs, note = oneshot(sources, None)
            x = x * np.float32(10.0 ** ((target(cue["id"]) - lufs(x, fs)) / 20.0))
            x = to_rate(x, fs)
            over = peak_db(x) - PEAK_DB
            if over > 0.0:
                x *= np.float32(10.0 ** (-over / 20.0))
            encode(x, RATE, path, QUALITY + 1)
            total += os.path.getsize(path)
            print("%-10s %5.1f s oneshot; %s" % (cue["id"], len(x) / RATE, note), flush=True)
            continue
        takes, notes = [], []
        fs = None
        for t, source in enumerate(sources):
            x, fs_t = sf.read(source, dtype="float32", always_2d=True)
            if fs is None:
                fs = fs_t
            elif fs_t != fs:
                sys.exit("%s: takes at different rates" % cue["id"])
            meta = cue["takes"][t] if t < len(cue.get("takes", [])) else {}
            take = tidy(x, fs, dict(cue, timesig=cue.get("timesig", "4")), meta)
            gain = target(cue["id"]) - lufs(take.body, fs)
            take.scale(10.0 ** (gain / 20.0))
            takes.append(take)
            notes.append("t%d %+.1f dB %s" % (t + 1, gain, take.note))
        loop, nbeats = chain(takes, fs)
        # Resampled as a whole loop with its own start appended and cut again: the filter sees across the seam.
        pad = int(0.05 * fs)
        wrapped = to_rate(np.concatenate([loop[-pad:], loop, loop[:pad]]), fs)
        cut = int(round(pad * RATE / fs))
        n = int(round(len(loop) * RATE / fs))
        loop = wrapped[cut:cut + n]
        over = peak_db(loop) - PEAK_DB
        if over > 0.0:
            loop *= np.float32(10.0 ** (-over / 20.0))
        encode(loop, RATE, path, QUALITY)
        total += os.path.getsize(path)
        print("%-10s %5.1f s, %d beats crossfade%s; %s" % (cue["id"], len(loop) / RATE, nbeats,
                                                         ", -%.1f dB peak" % over if over > 0 else "",
                                                         "; ".join(notes)), flush=True)
    print("music: %.1f MB in %s" % (total / 1e6, out))


if __name__ == "__main__":
    main()
