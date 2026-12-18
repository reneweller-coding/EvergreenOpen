#!/usr/bin/env python
"""Numeric checks of the WAV files written by `Evergreen --audio-test all --out DIR`.

For every file: length, peak, RMS (dBFS), DC offset, clipped samples, NaNs, spectral centroid, and the biggest
sample-to-sample jump (a click). Music loops are checked at their seam (the jump from the last to the first sample
against the ordinary jumps, and the level either side), ambiences for steady levels and for repeats.

    python tools/audio_check.py work/audio            # prints a table, exits 1 when a check fails
"""
import sys, glob, os, wave
import numpy as np


def load(path):
    with wave.open(path, 'rb') as w:
        n, ch, sw = w.getnframes(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(n)
    a = np.frombuffer(raw, dtype='<i2').astype(np.float64) / 32768.0
    return a.reshape(-1, ch), w.getframerate()


def centroid(x, rate):
    m = x.mean(axis=1)
    if len(m) < 64:
        return 0.0
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m))))
    f = np.fft.rfftfreq(len(m), 1.0 / rate)
    return float((spec * f).sum() / max(spec.sum(), 1e-12))


KEYS = {  # music file -> (root pitch class, scale)
    'music_title': (2, 'major'), 'music_parkland': (7, 'major'), 'music_lakes': (9, 'lydian'), 'music_links': (4, 'major'),
    'music_autumn': (5, 'major'), 'music_alpine': (0, 'major'), 'music_orchard': (10, 'lydian'),
}
SCALES = {'major': [0, 2, 4, 5, 7, 9, 11], 'lydian': [0, 2, 4, 6, 7, 9, 11]}


def in_key_share(x, rate, root, scale):
    """The share of the spectral energy (80 Hz .. 2.2 kHz, the pitched part) that sits on the scale's pitch classes."""
    m = x.mean(axis=1)
    n = 8192
    win = np.hanning(n)
    f = np.fft.rfftfreq(n, 1.0 / rate)
    sel = (f > 80) & (f < 2200)
    pc = np.round(12 * np.log2(f[sel] / 440.0) + 69).astype(int) % 12
    dev = np.abs(12 * np.log2(f[sel] / 440.0) + 69 - np.round(12 * np.log2(f[sel] / 440.0) + 69))
    ok = np.isin(pc, [(root + d) % 12 for d in SCALES[scale]])
    tot = np.zeros(12)
    for i in range(0, len(m) - n, n // 2):
        mag = np.abs(np.fft.rfft(m[i:i + n] * win))[sel] ** 2
        tot += np.bincount(pc, weights=mag * (dev < 0.35), minlength=12)
    inside = sum(tot[(root + d) % 12] for d in SCALES[scale])
    return inside / max(tot.sum(), 1e-12), tot


def tuning(x, rate, midi):
    """The cents the loudest partial near the expected pitch is off, and how loud the fundamental is."""
    m = x.mean(axis=1)[int(0.05 * rate):int(0.9 * rate)]
    n = 1 << 17
    spec = np.abs(np.fft.rfft(m * np.hanning(len(m)), n))
    f = np.fft.rfftfreq(n, 1.0 / rate)
    want = 440.0 * 2 ** ((midi - 69) / 12.0)
    sel = (f > want * 0.94) & (f < want * 1.06)
    k = np.argmax(np.where(sel, spec, 0))
    return 1200.0 * np.log2(f[k] / want)


def db(v):
    return 20.0 * np.log10(max(v, 1e-9))


def main(d):
    files = sorted(glob.glob(os.path.join(d, '*.wav')))
    bad = 0
    print('%-28s %6s %6s %7s %8s %6s %7s %7s  %s' % ('file', 'sec', 'peak', 'rms dB', 'dc', 'clip', 'centrd', 'jump', 'notes'))
    for f in files:
        name = os.path.basename(f)[:-4]
        x, rate = load(f)
        notes = []
        if np.isnan(x).any():
            notes.append('NaN')
        peak = float(np.abs(x).max())
        rms = float(np.sqrt((x ** 2).mean()))
        dc = float(abs(x.mean(axis=0)).max())
        clip = int((np.abs(x) >= 0.9999).sum())
        m = x.mean(axis=1)
        d1 = np.abs(np.diff(m))
        jump = float(d1.max()) if len(d1) else 0.0
        cen = centroid(x, rate)
        sec = len(x) / rate
        if clip:
            notes.append('CLIPS')
        if dc > 0.01:
            notes.append('DC')
        if peak < 0.02:
            # a stem of a part the piece does not have (the Links piece has no bells) is silent by design
            notes.append('silent (no such part)' if name.startswith('stem_') else 'SILENT')
        # a click: a jump much larger than the sound's own movement (not for the sharp impacts)
        tail = np.abs(m[-int(0.005 * rate):]).max() if len(m) > 300 else 0.0
        if name.startswith('sfx_') and tail > 0.01:
            notes.append('TAIL %.3f' % tail)
        head = abs(m[0])
        if name.startswith('sfx_') and head > 0.05:
            notes.append('HEAD %.3f' % head)
        if name.startswith('music_') and name not in ('music_fanfare',) and not name.startswith('music_sting'):
            # the loop seam: the step from the last to the first sample against the 99.9 % of ordinary steps
            seam = abs(m[0] - m[-1])
            ordinary = float(np.percentile(d1, 99.9))
            seam_l = np.sqrt((m[-int(0.05 * rate):] ** 2).mean())
            seam_r = np.sqrt((m[:int(0.05 * rate)] ** 2).mean())
            notes.append('seam %.4f (ordinary %.4f) rms end %.1f / start %.1f dB' % (seam, ordinary, db(seam_l), db(seam_r)))
            # the seam against the steps right round it (the second half second of both ends, the seam left out)
            near = np.concatenate([d1[-int(0.25 * rate):-1], d1[:int(0.25 * rate)]])
            if seam > 2.0 * float(near.max()):
                notes.append('SEAM CLICK')
            if name in KEYS:
                share, tot = in_key_share(x, rate, *KEYS[name])
                notes.append('in key %.0f %%' % (share * 100))
                if share < 0.85:
                    notes.append('OUT OF KEY')
        if name.startswith('amb_'):
            w = int(2 * rate)
            levels = [np.sqrt((m[i:i + w] ** 2).mean()) for i in range(0, len(m) - w + 1, w)]
            notes.append('2s levels %.1f..%.1f dB' % (db(min(levels)), db(max(levels))))
            if d1.max() > 0.25:
                notes.append('CLICK')
        if name.startswith('tune_'):
            midi = int(name.split('_')[-1])
            cents = tuning(x, rate, midi)
            notes.append('%+.1f cents' % cents)
            if abs(cents) > 12:
                notes.append('OUT OF TUNE')
        if peak > 0.98:
            notes.append('PEAK>0.98')
        if any(n in ('NaN', 'CLIPS', 'DC', 'SILENT', 'SEAM CLICK', 'CLICK', 'PEAK>0.98', 'OUT OF KEY') for n in notes):
            bad += 1
        print('%-28s %6.2f %6.3f %7.1f %8.5f %6d %7.0f %7.3f  %s' % (name, sec, peak, db(rms), dc, clip, cen, jump, '; '.join(notes)))
    print('%d files, %d with problems' % (len(files), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else 'work/audio'))
