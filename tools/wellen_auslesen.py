#!/usr/bin/env python3
"""Macht aus der Aufnahme von 1_Wellen.mid einen Wellenspeicher für Kaskade.
Aufruf:  python3 wellen_auslesen.py aufnahme.wav meine_wellen.bin      (braucht numpy, scipy)"""
import sys, numpy as np
from scipy.io import wavfile
SPACING, HOLD, COUNT = 1.5, 1.2, 100

def main(src, dst):
    sr, x = wavfile.read(src)
    x = x.astype(float) / (np.iinfo(x.dtype).max if x.dtype.kind == 'i' else 1)
    if x.ndim > 1: x = x[:, np.argmax((x ** 2).sum(0))]
    x -= x.mean()
    n = int(sr * .005); env = np.sqrt(np.convolve(x[:int(sr * 30)] ** 2, np.ones(n) / n, 'same'))
    start = int(np.argmax(env > env.max() * .1)) / sr
    if start + SPACING * (COUNT - 1) + HOLD * .8 > len(x) / sr: sys.exit('Aufnahme ist zu kurz: es werden 150 s ab dem ersten Ton gebraucht.')
    out, weak, f0s = [], [], []
    segs = [x[int((start + i * SPACING + .25) * sr):][:int(.8 * sr)] for i in range(COUNT)]
    # Grundfrequenz einmal aus Welle 0 bestimmen und dann über alle Wellen festhalten
    def proj(s, f): t = np.arange(len(s)) / sr; w = np.hanning(len(s)); return (s * w * np.exp(-2j * np.pi * f * t)).sum() / w.sum() * 2
    grid = np.arange(143, 169, .1); f0 = grid[np.argmax([abs(proj(segs[0], f)) for f in grid])]
    for step in (.02, .002, .0002): g = f0 + np.arange(-8, 9) * step; f0 = g[np.argmax([abs(proj(segs[0], f)) for f in g])]
    level = np.median([np.sqrt((s ** 2).mean()) for s in segs])
    H = min(127, int(sr * .46 / f0)); h = np.arange(1, H + 1); ph = np.arange(256) / 256
    for i, s in enumerate(segs):
        if np.sqrt((s ** 2).mean()) < level * .02: weak.append(i)
        c = np.array([proj(s, k * f0) for k in h])
        c *= np.minimum((1 + (h * f0 / 20000) ** 2) ** 2, 4)            # Höhenabfall des offenen Filters ausgleichen
        lead = int(np.argmax(np.abs(c[:8]))); c *= np.exp(-1j * h / (lead + 1) * (np.angle(c[lead]) + np.pi / 2))
        y = (c[:, None] * np.exp(2j * np.pi * h[:, None] * ph)).sum(0).real
        out.append(np.round(y / max(1e-9, np.abs(y).max()) * 127).astype(int) + 128)
    np.array(out, np.uint8).tofile(dst)
    print(f'{COUNT} Wellen geschrieben: {dst}   (Grundton {f0:.2f} Hz, soll etwa 155,56)')
    if weak: print('Sehr leise, bitte prüfen:', weak)
if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(*sys.argv[1:])
