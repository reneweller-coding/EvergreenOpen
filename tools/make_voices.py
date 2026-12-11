r"""Speaks Evergreen Open's lines with Qwen3-TTS (local, G:\Tools\VoiceLab): every line of tools/voice_lines.json (the
announcer's calls and comments, the golfers' exclamations) and the hole calls ("Loch sieben, Par drei." for holes 1-18,
par 3-5), in German and English, in the voice of its speaker (tools/voices.json). Taken from Dark Concordance's
make_voices.py and Earthshine's make_barks.py.

    design   a voice per figure and language from its description (VoiceDesign 1.7B), spoken on its sample text ->
             tools/voices/<who>_<lang>.flac and .txt (kept, so lines written later keep the same voice); a figure with
             a pitch range gets a few takes, the one nearest the middle of the range is kept. All voices of a language
             one after the other -> work/voice/voices_<lang>.wav (to listen to)
    speak    every line cloned from that voice (Base 1.7B) -> work/voice/<lang>/<who>/<category>_<n>.wav, again when its
             length does not fit its text (the model rambles or breaks off now and then)
    encode   trimmed, levelled (VOICE_LUFS, a peak limiter), 10 ms fades, mono OGG Vorbis at the model's 24 kHz ->
             assets/voice/<lang>/<who>/<category>_<n>.ogg, and the list the game reads, assets/voice/voices.txt
             ("<lang> <who> <category> <variants>")

    set PYTHONNOUSERSITE=1
    python G:\Tools\Games\gpu_card.py run --label "Evergreen audio: voices" --timeout 14400 -- ^
        G:\Tools\VoiceLab\env-qwen\python.exe tools\make_voices.py [--lang de en] [--who announcer mats ...]
        [--only CATEGORY_OR_FILE ...] [--force]
    G:\Tools\VoiceLab\env-qwen\python.exe tools\make_voices.py --list | --encode-only

--only takes categories ("result_birdie", "hole_07_par3") or single files ("result_birdie_2"); --force speaks the
chosen lines again (after tools/check_voices.py found a bad take: it writes work/voice/redo_<lang>.txt). Runs below
normal priority; the GPU only through gpu_card.py (one GPU job at a time). Needs ffmpeg with libvorbis on the PATH.
"""
import argparse
import collections
import glob
import json
import os
import re
import sys

import numpy as np
import soundfile as sf

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_music import encode, lufs, below_normal  # noqa: E402  (loudness and encoding, the same as the music's)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODELS = r"G:\Tools\VoiceLab\models"
REFS = os.path.join(ROOT, "tools", "voices")
WORK = os.path.join(ROOT, "work", "voice")
OUT = os.path.join(ROOT, "assets", "voice")
LANGS = {"de": "German", "en": "English"}

VOICE_LUFS = -17.0   # about the jingles (-16 .. -19) and the hits (-15 .. -18): it carries over the music
GOLFER_LUFS = -18.0  # the golfers' little exclamations a touch under the announcer
QUALITY = 2          # OGG Vorbis, mono 24 kHz: ~40 kbit/s
PEAK_DB = -2.0       # before encoding (Vorbis overshoots by up to a decibel)
BATCH = 16           # lines per generation (sorted by length, so a batch ends together)
CANDIDATES = 4       # design takes of a voice with a pitch range

NUMBERS = {
    "de": ["eins", "zwei", "drei", "vier", "fünf", "sechs", "sieben", "acht", "neun", "zehn", "elf", "zwölf",
           "dreizehn", "vierzehn", "fünfzehn", "sechzehn", "siebzehn", "achtzehn"],
    "en": ["one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve",
           "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen"],
}


def hole_call(lang, hole, par):
    """The hole's call: "Loch sieben, Par drei." / "Hole seven, par three." (numbers spelled: the model reads them)."""
    n, p = NUMBERS[lang][hole - 1], NUMBERS[lang][par - 1]
    return "Loch %s, Par %s." % (n, p) if lang == "de" else "Hole %s, par %s." % (n, p)


def inventory():
    """Every spoken line: {(lang, "<who>/<category>_<n>"): (who, category, text)}."""
    spec = json.load(open(os.path.join(ROOT, "tools", "voice_lines.json"), encoding="utf-8"))
    out = {}
    for lang in LANGS:
        for hole in range(1, 19):
            for par in (3, 4, 5):
                cat = "hole_%02d_par%d" % (hole, par)
                out[(lang, "announcer/%s_1" % cat)] = ("announcer", cat, hole_call(lang, hole, par))
        for cat, texts in spec["announcer"].items():
            for n, t in enumerate(texts.get(lang, []), 1):
                out[(lang, "announcer/%s_%d" % (cat, n))] = ("announcer", cat, t)
        for who, cats in spec["golfers"].items():
            for cat, texts in cats.items():
                for n, t in enumerate(texts.get(lang, []), 1):
                    out[(lang, "%s/%s_%d" % (who, cat, n))] = (who, cat, t)
    return out


def chosen(file, who, cat, a):
    """Whether a line is asked for by --who / --only."""
    if a.who and who not in a.who:
        return False
    if a.only:
        base = file.split("/", 1)[1]
        return cat in a.only or base in a.only or file in a.only
    return True


def plausible(wav, sr, text):
    """Whether a take's length fits its text (German and English run at about 12-16 characters a second; an
    exclamation is allowed a little air)."""
    seconds = len(trim(np.asarray(wav, dtype=np.float64), sr)) / sr
    return len(text) / 30.0 + 0.25 <= seconds <= len(text) / 6.0 + 1.2


def pitch(wav, sr):
    """The median pitch of a voice (Hz)."""
    import librosa
    x = librosa.resample(np.asarray(wav, dtype=np.float32), orig_sr=sr, target_sr=16000)
    f0, _, _ = librosa.pyin(x, fmin=60, fmax=500, sr=16000, frame_length=1024)
    return float(np.nanmedian(f0)) if np.any(np.isfinite(f0)) else 1.0


def design(voices, langs, whos):
    """A voice per figure and language that has none yet."""
    need = [(v, lang) for v in voices for lang in langs if (not whos or v in whos)
            and not os.path.exists(os.path.join(REFS, "%s_%s.flac" % (v, lang)))]
    if not need:
        return
    import torch
    from qwen_tts import Qwen3TTSModel
    model = Qwen3TTSModel.from_pretrained(os.path.join(MODELS, "Qwen3-TTS-12Hz-1.7B-VoiceDesign"), device_map="cuda:0",
                                          dtype=torch.bfloat16, attn_implementation="sdpa")
    os.makedirs(REFS, exist_ok=True)
    todo = [(v, lang, voices[v]["sample"][lang]) for v, lang in need]
    todo = [d for d in todo for _ in range(CANDIDATES if "pitch" in voices[d[0]] else 1)]
    takes = collections.defaultdict(list)
    for attempt in range(3):
        again = []
        for i in range(0, len(todo), BATCH):
            batch = todo[i:i + BATCH]
            wavs, sr = model.generate_voice_design(text=[d[2] for d in batch],
                                                   instruct=[voices[d[0]]["describe"] for d in batch],
                                                   language=[LANGS[d[1]] for d in batch])
            for (v, lang, text), wav in zip(batch, wavs):
                if plausible(wav, sr, text) or attempt == 2:
                    takes[(v, lang, text)].append((wav, sr))
                else:
                    again.append((v, lang, text))
        todo = again
    for (v, lang, text), got in sorted(takes.items()):
        wav, sr = got[0]
        if "pitch" in voices[v]:
            lo, hi = voices[v]["pitch"]
            heard = [(pitch(w, r), w, r) for w, r in got]
            f0, wav, sr = min(heard, key=lambda h: abs(np.log(h[0] / np.sqrt(lo * hi))))
            print("  %s %s: %s Hz, kept %.0f (wanted %d-%d)" % (v, lang, " ".join("%.0f" % h[0] for h in heard), f0,
                                                                lo, hi))
        sf.write(os.path.join(REFS, "%s_%s.flac" % (v, lang)), wav, sr)
        with open(os.path.join(REFS, "%s_%s.txt" % (v, lang)), "w", encoding="utf-8") as f:
            f.write(text + "\n")
        print("designed", v, lang, flush=True)
    del model
    torch.cuda.empty_cache()


def listening_sheet(lang):
    """All voices of a language one after the other (a second of silence between them)."""
    parts, rate, names = [], None, []
    for path in sorted(glob.glob(os.path.join(REFS, "*_%s.flac" % lang))):
        x, sr = sf.read(path, dtype="float32")
        rate = rate or sr
        if sr != rate:
            continue
        x = x * 10.0 ** ((VOICE_LUFS - lufs(x, sr)) / 20.0)
        parts += [x, np.zeros(sr, dtype=np.float32)]
        names.append(os.path.basename(path)[:-len("_%s.flac" % lang)])
    if parts:
        os.makedirs(WORK, exist_ok=True)
        sf.write(os.path.join(WORK, "voices_%s.wav" % lang), np.concatenate(parts), rate)
        print("voices_%s.wav: %s" % (lang, ", ".join(names)))


def speak(jobs, a):
    """Every chosen line that has no take yet, cloned from its figure's voice."""
    groups = collections.defaultdict(list)
    for (lang, file), (who, cat, text) in jobs.items():
        if lang not in a.lang or not chosen(file, who, cat, a):
            continue
        raw = os.path.join(WORK, lang, file + ".wav")
        if a.force and os.path.exists(raw):
            os.remove(raw)
        if not os.path.exists(raw):
            groups[(who, lang)].append((file, text))
    if not groups:
        return
    import torch
    from qwen_tts import Qwen3TTSModel
    model = Qwen3TTSModel.from_pretrained(os.path.join(MODELS, "Qwen3-TTS-12Hz-1.7B-Base"), device_map="cuda:0",
                                          dtype=torch.bfloat16, attn_implementation="sdpa")
    total = sum(len(g) for g in groups.values())
    done = 0
    for (who, lang), lines in sorted(groups.items()):
        ref = os.path.join(REFS, "%s_%s.flac" % (who, lang))
        if not os.path.exists(ref):
            print("no voice for", who, lang)
            continue
        prompt = model.create_voice_clone_prompt(ref_audio=ref,
                                                 ref_text=open(ref[:-5] + ".txt", encoding="utf-8").read().strip())
        lines.sort(key=lambda l: len(l[1]))
        for i in range(0, len(lines), BATCH):
            todo = lines[i:i + BATCH]
            for attempt in range(4):
                if not todo:
                    break
                said = [t for _, t in todo]
                wavs, sr = model.generate_voice_clone(text=said, language=[LANGS[lang]] * len(said),
                                                      voice_clone_prompt=prompt * len(said),
                                                      max_new_tokens=int(12 * (len(max(said, key=len)) / 6.0 + 4)))
                again = []
                for (file, text), wav in zip(todo, wavs):
                    if plausible(wav, sr, text) or attempt == 3:
                        path = os.path.join(WORK, lang, file + ".wav")
                        os.makedirs(os.path.dirname(path), exist_ok=True)
                        sf.write(path, wav, sr)
                        done += 1
                        if attempt == 3 and not plausible(wav, sr, text):
                            print("  kept a doubtful take (length): %s %s" % (lang, file))
                    else:
                        again.append((file, text))
                todo = again
        print("%d/%d  %s %s" % (done, total, who, lang), flush=True)
    del model
    torch.cuda.empty_cache()


def trim(x, sr):
    """Off with the silence before and after (40 ms kept before, 120 ms after)."""
    hop = int(0.01 * sr)
    frames = np.array([np.sqrt(np.mean(x[i:i + hop] ** 2) + 1e-12) for i in range(0, max(1, len(x) - hop), hop)])
    loud = np.where(20.0 * np.log10(frames / frames.max()) > -40.0)[0]
    if not len(loud):
        return x
    return x[max(0, loud[0] * hop - int(0.04 * sr)):min(len(x), (loud[-1] + 1) * hop + int(0.12 * sr))]


def limit(x, sr, ceiling):
    """A peak limiter: the gain dips around a peak (20 ms, smoothly) instead of the whole line getting quieter."""
    from scipy.ndimage import maximum_filter1d, minimum_filter1d, uniform_filter1d
    w = int(0.02 * sr) | 1
    gain = np.minimum(1.0, 10.0 ** (ceiling / 20.0) / np.maximum(maximum_filter1d(np.abs(x), size=w), 1e-9))
    return x * uniform_filter1d(minimum_filter1d(gain, size=w), size=w)


def finish(x, sr, level):
    """Trimmed, levelled, limited, faded."""
    x = trim(x, sr)
    for _ in range(2):   # the limiter takes a little loudness, the second pass gives it back
        x = limit(x * 10.0 ** (min(12.0, level - lufs(x, sr)) / 20.0), sr, PEAK_DB)
    f = min(len(x) // 4, int(0.01 * sr))
    x[:f] *= np.linspace(0.0, 1.0, f)
    x[len(x) - f:] *= np.linspace(1.0, 0.0, f)
    return x


def encode_all(jobs, a):
    """The takes levelled as OGG Vorbis, then the list of what is there."""
    n = 0
    for (lang, file), (who, cat, text) in sorted(jobs.items()):
        raw = os.path.join(WORK, lang, file + ".wav")
        out = os.path.join(OUT, lang, file + ".ogg")
        if lang not in a.lang or not os.path.exists(raw):
            continue
        # a new take is younger than its file anyway: --force encodes again only with --encode-only
        if not (a.force and a.encode_only and chosen(file, who, cat, a)) and os.path.exists(out) and \
                os.path.getmtime(out) >= os.path.getmtime(raw):
            continue
        x, sr = sf.read(raw, dtype="float64")
        if x.ndim > 1:
            x = x.mean(axis=1)
        x = finish(x, sr, VOICE_LUFS if who == "announcer" else GOLFER_LUFS)
        encode(x.astype(np.float32), sr, out, QUALITY)
        n += 1
    print("encoded", n)
    write_list(jobs)


def write_list(jobs):
    """assets/voice/voices.txt: per language, speaker and category how many variants are there (1..n without a gap)."""
    cats = collections.OrderedDict()
    for (lang, file), (who, cat, _) in sorted(jobs.items()):
        cats.setdefault((lang, who, cat), 0)
    lines = ["# Made by tools/make_voices.py: language, speaker, category, variants (assets/voice/<lang>/<who>/"
             "<category>_<n>.ogg, n = 1..variants)."]
    size = 0
    for (lang, who, cat) in cats:
        k = 0
        while os.path.exists(os.path.join(OUT, lang, who, "%s_%d.ogg" % (cat, k + 1))):
            k += 1
            size += os.path.getsize(os.path.join(OUT, lang, who, "%s_%d.ogg" % (cat, k)))
        if k:
            lines.append("%s %s %s %d" % (lang, who, cat, k))
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, "voices.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("voices.txt: %d categories, %.2f MB of voice" % (len(lines) - 1, size / 1e6))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lang", nargs="*", default=list(LANGS), help="only these languages")
    ap.add_argument("--who", nargs="*", default=[], help="only these speakers (announcer, ole, tilda ...)")
    ap.add_argument("--only", nargs="*", default=[], help="only these categories or files")
    ap.add_argument("--force", action="store_true", help="speak (and encode) the chosen lines again")
    ap.add_argument("--list", action="store_true", help="only count the lines per speaker")
    ap.add_argument("--design-only", action="store_true", help="only design the missing voices")
    ap.add_argument("--encode-only", action="store_true", help="only encode the takes there are")
    ap.add_argument("--candidates", type=int, default=CANDIDATES, help="design takes of a voice with a pitch range")
    a = ap.parse_args()
    globals()["CANDIDATES"] = a.candidates
    voices = {k: v for k, v in json.load(open(os.path.join(ROOT, "tools", "voices.json"), encoding="utf-8")).items()
              if k != "_"}
    jobs = inventory()
    if a.list:
        count, chars = collections.Counter(), collections.Counter()
        for (lang, _), (who, _, t) in jobs.items():
            count[(lang, who)] += 1
            chars[(lang, who)] += len(t)
        for lang in a.lang:
            print(lang, sum(n for (l, _), n in count.items() if l == lang), "lines")
            for (l, v), n in sorted(count.items()):
                if l == lang:
                    print("  %-10s %4d lines %6d characters" % (v, n, chars[(l, v)]))
        return
    missing = {who for (_, _), (who, _, _) in jobs.items()} - set(voices)
    if missing:
        sys.exit("no voice in tools/voices.json for " + ", ".join(sorted(missing)))
    below_normal()
    if not a.encode_only:
        design(voices, a.lang, a.who)
        for lang in a.lang:
            listening_sheet(lang)
        if a.design_only:
            return
        speak(jobs, a)
    encode_all(jobs, a)


if __name__ == "__main__":
    main()
