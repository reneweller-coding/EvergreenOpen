#!/usr/bin/env python
"""Loudness of everything the game plays, as ITU-R BS.1770 counts it (K weighting, 400 ms blocks, gates), per file and
with the weights the mix plays it with (mixgain.txt, written by --audio-test, and the default volume settings).

    Evergreen --audio-test all --out work/audio
    Evergreen --audio-test raw --out work/audio        # the generated music, beds and voices decoded
    python tools/loudness.py work/audio --json work/audio/before.json
    python tools/loudness.py work/audio --compare work/audio/before.json     # the table of docs/AUDIO.md

Long sounds (music, beds, ambience, voices) get the gated integrated loudness, short ones (effects) their loudest
400 ms (momentary maximum). "out" is what reaches the speakers: file + mix weight + the default volumes.
"""
import argparse, glob, json, os, sys, wave
import numpy as np
from scipy.signal import lfilter

MASTER, MUSIC_VOL = 0.8, 0.8      # Config.h's defaults; effects, ambience and voices are 1


def load(path):
    with wave.open(path, 'rb') as w:
        n, ch, rate = w.getnframes(), w.getnchannels(), w.getframerate()
        a = np.frombuffer(w.readframes(n), dtype='<i2').astype(np.float64) / 32768.0
    return a.reshape(-1, ch), rate


def k_filter(rate):
    """The two stages of BS.1770's K weighting for any sample rate (as pyloudnorm designs them)."""
    out = []
    for kind, fc, q, g in (('shelf', 1681.974450955533, 0.7071752369554196, 3.999843853973347),
                           ('high', 38.13547087602444, 0.5003270373238773, 0.0)):
        K = np.tan(np.pi * fc / rate)
        if kind == 'shelf':
            vh = 10 ** (g / 20.0)
            vb = vh ** 0.4996667741545416
            a0 = 1 + K / q + K * K
            b = [(vh + vb * K / q + K * K) / a0, 2 * (K * K - vh) / a0, (vh - vb * K / q + K * K) / a0]
        else:
            a0 = 1 + K / q + K * K
            b = [1.0, -2.0, 1.0]
        out.append((b, [1.0, 2 * (K * K - 1) / a0, (1 - K / q + K * K) / a0]))
    return out


def loudness(x, rate, momentary):
    for b, a in k_filter(rate):
        x = lfilter(b, a, x, axis=0)
    block, hop = int(0.4 * rate), int(0.1 * rate)
    if len(x) < block:
        x = np.concatenate([x, np.zeros((block - len(x), x.shape[1]))])
    # A mono file plays in both speakers: count it twice, as stereo.
    twice = 2.0 if x.shape[1] == 1 else 1.0
    z = np.array([twice * (x[i:i + block] ** 2).mean(axis=0).sum() for i in range(0, len(x) - block + 1, hop)])
    lk = -0.691 + 10 * np.log10(z + 1e-20)
    if momentary:
        return float(lk.max())
    z1 = z[lk > -70]
    if not len(z1):
        return -70.0
    rel = -0.691 + 10 * np.log10(z1.mean()) - 10
    z2 = z[(lk > -70) & (lk > rel)]
    return float(-0.691 + 10 * np.log10(z2.mean()))


def group_of(name):
    """(group, weight's key, volume, momentary), or None for a file that is not measured."""
    if name.endswith('_soft') or name.endswith('_synth') or name.endswith(('_v2', '_v3')):
        return None
    if name.startswith('rawmusic_'):
        return 'music', 'music', MUSIC_VOL, False
    if name.startswith('music_') and not name.startswith('music_sting'):
        return 'music (synth)', 'music', MUSIC_VOL, False
    if name.startswith('rawbed_'):
        return 'ambience bed', 'bed', 1.0, False
    if name.startswith('amb_rain') or name.startswith('amb_weather'):
        return 'rain', 'ambience', 1.0, False
    if name.startswith('amb_creature'):
        return 'animals (far)', 'ambience', 1.0, True
    if name.startswith('amb_'):
        return 'ambience', 'ambience', 1.0, False
    if name.startswith('rawvoice_'):
        return 'voice', 'voice', 1.0, False
    if name.startswith('sfx_'):
        s = name[4:]
        if s.startswith(('menu', 'meter', 'toast', 'page', 'sticker', 'ball_pick', 'photo_pin')):
            g = 'menu and paper'
        elif s.startswith(('dog', 'badger', 'fox', 'hedgehog', 'duck', 'sheep', 'squirrel', 'pet', 'chirp', 'quack', 'squeak', 'frog')):
            g = 'animals (near)'
        elif s.startswith(('jingle', 'cheer', 'applause', 'fanfare', 'sting', 'motif', 'ooh', 'aww', 'perfect', 'village')):
            g = 'jingles and gallery'
        else:
            g = 'play (ball, club)'
        return g, name, 1.0, True
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dir')
    ap.add_argument('--json')
    ap.add_argument('--compare')
    args = ap.parse_args()
    gains = {}
    for line in open(os.path.join(args.dir, 'mixgain.txt')):
        k, v = line.split()
        gains[k] = float(v)
    res = {}
    for f in sorted(glob.glob(os.path.join(args.dir, '*.wav'))):
        name = os.path.basename(f)[:-4]
        g = group_of(name)
        if not g:
            continue
        x, rate = load(f)
        group, key, vol, momentary = g
        lufs = loudness(x, rate, momentary)
        out = lufs + 20 * np.log10(max(gains.get(key, 1.0) * vol * MASTER, 1e-6))
        res[name] = dict(group=group, file=round(lufs, 1), out=round(out, 1), peak=round(float(np.abs(x).max()) * gains.get(key, 1.0) * vol * MASTER, 3))
    if args.json:
        json.dump(res, open(args.json, 'w'))
    before = json.load(open(args.compare)) if args.compare else None
    groups = {}
    for n, r in res.items():
        groups.setdefault(r['group'], []).append(n)
    print('| group | files | before: median (min .. max) | after: median (min .. max) | loudest peak |')
    print('|---|---|---|---|---|')

    def span(src, names):
        v = [src[n]['out'] for n in names if n in src and src[n]['out'] > -69]
        return '%.1f (%.1f .. %.1f)' % (np.median(v), min(v), max(v)) if v else '-'
    for g, names in sorted(groups.items()):
        print('| %s | %d | %s | %s | %.2f |' % (g, len(names), span(before or res, names), span(res, names), max(res[n]['peak'] for n in names)))
    print()
    print('| file | before | after |')
    print('|---|---|---|')
    for n, r in res.items():
        if r['group'] != 'voice':
            print('| %s | %.1f | %.1f |' % (n, (before or res).get(n, r)['out'], r['out']))


if __name__ == '__main__':
    main()
