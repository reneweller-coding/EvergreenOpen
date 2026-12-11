r"""Listens to the spoken lines (tools/make_voices.py's takes in work/voice) with Whisper and compares what it hears with
the text: a take that rambles, swallows half a line or speaks another language shows up, and its file goes to
work/voice/redo_<lang>.txt, ready for `make_voices.py --lang <lang> --only $(cat ...) --force`. Taken from Dark
Concordance's check_voices.py; the lines here are short, so it runs on the CPU (no GPU card needed) in a few minutes.

    G:\Tools\Text2Video\venv\Scripts\python.exe tools\check_voices.py [--lang de] [--below 0.75] [--device cuda]
        [--refs] [--only FILE ...]

Prints per take the likeness (0..1) where it is low, and at the end per language and speaker how many passed.
Exclamations ("Juhuu!", "Hoho") are compared letter by letter with repeated letters folded, against a lower bar.
Needs faster-whisper (Text2Video's venv has it, the model large-v3-turbo in the Hugging Face cache).
"""
import argparse
import collections
import difflib
import glob
import json
import os
import re
import sys
import unicodedata

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(ROOT, "work", "voice")
REFS = os.path.join(ROOT, "tools", "voices")
NVIDIA = r"G:\Tools\miniforge3\Lib\site-packages\nvidia"
GOLFER_BELOW = 0.5   # exclamations: Whisper writes "Juhu", "Ja", "Haha" as it likes

NUMBER = re.compile(r"^(?:\d+|(?:und|ein|eine|eins|zwei|drei|vier|fünf|sechs|sieben|acht|neun|zehn|elf|zwölf|"
                    r"zehn|one|two|three|four|five|six|seven|eight|nine|ten|eleven|twelve|thirteen|fourteen|"
                    r"fifteen|sixteen|seventeen|eighteen|teen)+)$")


def inventory():
    """The lines as make_voices.py has them (imported lazily: it needs no torch for the list)."""
    import make_voices
    return make_voices.inventory()


def words(text, numbers=True):
    """Lower case words, umlauts kept, repeated letters folded ("jaaa" -> "ja"); numbers left out unless asked."""
    text = unicodedata.normalize("NFKC", text).lower().replace("ß", "ss").replace("-", " ")
    text = re.sub(r"(\w)\1{2,}", r"\1", text)
    out = re.sub(r"[^\wäöü ]+", " ", text).split()
    return " ".join(w for w in out if numbers or not NUMBER.match(w))


def likeness(text, heard):
    """0..1, word by word; a short line letter by letter where that is better."""
    want, got = words(text).split(), words(heard).split()
    by_words = difflib.SequenceMatcher(None, want, got, autojunk=False).ratio()
    if len(want) > 6:
        return by_words
    fold = lambda s: re.sub(r"(\w)\1+", r"\1", s)   # noqa: E731
    return max(by_words, difflib.SequenceMatcher(None, fold("".join(want)), fold("".join(got)),
                                                 autojunk=False).ratio())


def hole_ok(text, heard, lang):
    """A hole call: the hole's number and the par must be heard (as a word or as digits)."""
    import make_voices
    nums = make_voices.NUMBERS[lang]
    want = [w for w in words(text).split() if w in [words(n) for n in nums]]
    got = words(heard).split()
    have = set()
    for w in got:
        if w.isdigit() and 1 <= int(w) <= 18:
            have.add(words(nums[int(w) - 1]))
        else:
            have.add(w)
    return all(w in have for w in want)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--lang", nargs="*", default=["de", "en"])
    ap.add_argument("--below", type=float, default=0.75, help="a take whose likeness to its text is lower is redone")
    ap.add_argument("--device", default="cpu", help="cpu (default, no GPU card needed) or cuda")
    ap.add_argument("--refs", action="store_true", help="only the voices in tools/voices against their texts")
    ap.add_argument("--only", nargs="*", default=[], help="only these files (<who>/<category>_<n>)")
    a = ap.parse_args()
    os.environ.setdefault("HF_HUB_OFFLINE", "1")
    from faster_whisper import WhisperModel
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00004000)
    if a.device == "cuda":
        for sub in ("cublas", "cudnn"):
            lib = os.path.join(NVIDIA, sub, "bin")
            if os.path.isdir(lib):
                os.add_dll_directory(lib)
                os.environ["PATH"] = lib + os.pathsep + os.environ["PATH"]
    model = WhisperModel("large-v3-turbo", device=a.device,
                         compute_type="int8_float16" if a.device == "cuda" else "int8", cpu_threads=6)

    def hear(path, lang):
        segments, _ = model.transcribe(path, language=lang, beam_size=1, vad_filter=False,
                                       condition_on_previous_text=False)
        return " ".join(s.text.strip() for s in segments)

    for lang in a.lang if not a.only else []:
        for ref in sorted(glob.glob(os.path.join(REFS, "*_%s.flac" % lang))):
            text = open(ref[:-5] + ".txt", encoding="utf-8").read().strip()
            heard = hear(ref, lang)
            like = likeness(text, heard)
            print("voice %-16s %.2f%s" % (os.path.basename(ref)[:-5], like,
                                          "" if like >= a.below else "\n      text:  %s\n      heard: %s" % (text, heard)),
                  flush=True)
    if a.refs:
        return
    jobs = inventory()
    report = {}
    for lang in a.lang:
        bad, tally = [], collections.Counter()
        for (l, file), (who, cat, text) in sorted(jobs.items()):
            raw = os.path.join(WORK, l, file + ".wav")
            if l != lang or not os.path.exists(raw) or (a.only and file not in a.only):
                continue
            heard = hear(raw, lang)
            if cat.startswith("hole_"):
                like = 1.0 if hole_ok(text, heard, lang) else 0.0
            else:
                like = likeness(text, heard)
            bar = a.below if who == "announcer" else GOLFER_BELOW
            tally[(who, "all")] += 1
            report["%s/%s" % (lang, file)] = {"text": text, "heard": heard, "likeness": round(like, 3)}
            if like < bar:
                bad.append(file)
                tally[(who, "bad")] += 1
                print("%.2f  %s %-28s %s\n      heard: %s" % (like, lang, file, text, heard), flush=True)
        if not a.only:
            with open(os.path.join(WORK, "redo_%s.txt" % lang), "w", encoding="utf-8") as f:
                f.write("\n".join(sorted(set(bad))) + ("\n" if bad else ""))
        whos = sorted({w for w, _ in tally})
        print("%s: %d of %d below the bar; %s" % (lang, len(bad), sum(tally[(w, "all")] for w in whos),
                                                  ", ".join("%s %d/%d" % (w, tally[(w, "all")] - tally[(w, "bad")],
                                                                          tally[(w, "all")]) for w in whos)),
              flush=True)
    if report:
        with open(os.path.join(WORK, "heard.json"), "w", encoding="utf-8") as f:
            json.dump(report, f, indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
