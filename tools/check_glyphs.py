"""Every character of every text in src/ must be in the font as Ui::init() loads it (src/Ui.cpp), or the screen shows "?".

    python tools/check_glyphs.py        # exit 1 and a list when a character is missing

Reads the string literals (comments left out, \\x and \\u escapes resolved) and the code point list of Ui::init().
"""
import collections
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.stdout.reconfigure(encoding="utf-8")


def loaded():
    """The code points Ui::init() asks the font for."""
    text = open(os.path.join(ROOT, "src", "Ui.cpp"), encoding="utf-8-sig").read()
    have = set()
    for lo, op, hi in re.findall(r"for \( int c = (0x[0-9A-Fa-f]+|\d+); c (<=|<) (0x[0-9A-Fa-f]+|\d+);", text):
        have |= set(range(int(lo, 0), int(hi, 0) + (op == "<=")))
    for group in re.findall(r"for \( int c : \{([^}]*)\}", text):
        have |= {int(x, 0) for x in group.split(",")}
    return have


def decode(raw):
    """A string literal's text."""
    out, i = bytearray(), 0
    while i < len(raw):
        if raw[i] == "\\" and i + 1 < len(raw):
            c = raw[i + 1]
            if c == "x":
                digits = re.match(r"[0-9a-fA-F]+", raw[i + 2:]).group(0)
                out.append(int(digits, 16) & 255)
                i += 2 + len(digits)
                continue
            if c in "uU":
                n = 4 if c == "u" else 8
                out += chr(int(raw[i + 2:i + 2 + n], 16)).encode()
                i += 2 + n
                continue
            i += 2
            continue
        out += raw[i].encode()
        i += 1
    return out.decode("utf-8", "replace")


def main():
    have, missing = loaded(), collections.defaultdict(list)
    for path in sorted(glob.glob(os.path.join(ROOT, "src", "*.cpp")) + glob.glob(os.path.join(ROOT, "src", "*.h"))):
        text = open(path, encoding="utf-8-sig").read()
        for m in re.finditer(r"//[^\n]*|/\*.*?\*/|\"(?:\\.|[^\"\\\n])*\"|'(?:\\.|[^'\\\n])'", text, re.S):
            if m.group(0)[0] != '"':
                continue
            for ch in decode(m.group(0)[1:-1]):
                if ord(ch) >= 32 and ord(ch) not in have and ch != "\ufffd":
                    missing[ch].append("%s:%d %s" % (os.path.basename(path), text.count("\n", 0, m.start()) + 1, m.group(0)[:90]))
    for ch, places in sorted(missing.items()):
        print("U+%04X %s" % (ord(ch), ch))
        for p in sorted(set(places)):
            print("    " + p)
    print("%d characters loaded, %d missing" % (len(have), len(missing)))
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
