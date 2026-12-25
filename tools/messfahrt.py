#!/usr/bin/env python3
"""Schreibt zwei MIDI-Dateien, die das Original Welle für Welle bzw. Regler für Regler abfahren."""
import struct
TPQ, BPM = 480, 120
def t(sec): return round(sec * TPQ * BPM / 60)
def smf(ev, path):
    ev.sort(key=lambda e: e[0]); out, last = bytearray(b'\x00\xff\x51\x03' + (60000000 // BPM).to_bytes(3, 'big')), 0
    for tm, d in ev:
        n = t(tm) - last; last += n; b = [n & 127]; n >>= 7
        while n: b.insert(0, n & 127 | 128); n >>= 7
        out += bytes(b) + bytes(d)
    out += b'\x83\x60\xff\x2f\x00'
    open(path, 'wb').write(b'MThd' + struct.pack('>IHHH', 6, 0, 1, TPQ) + b'MTrk' + struct.pack('>I', len(out)) + out)
def cc(ev, tm, **k):
    m = dict(mod=1, cut=2, cutl=34, vol=7, res=17, env=18, envl=50, dec=19, dist=20, rel=21, wave=22, mode=68)
    for i, (a, v) in enumerate(k.items()): ev.append((tm + i * .003, [0xB0, m[a], v]))
def note(ev, tm, n, ln, v=100): ev += [(tm, [0x90, n, v]), (tm + ln, [0x80, n, 0])]
OPEN = dict(mod=0, cut=127, cutl=127, res=0, env=64, envl=0, dec=0, dist=0, rel=0, mode=0, vol=100)

ev = []; cc(ev, 0, **OPEN)
for w in range(100): cc(ev, 1 + w * 1.5 - .2, wave=w); note(ev, 1 + w * 1.5, 51, 1.2)
smf(ev, '1_Wellen.mid')

ev = []; cc(ev, 0, **OPEN); cc(ev, .1, wave=0); tm = 1.
for c in list(range(0, 127, 8)) + [127]: cc(ev, tm - .2, cut=c, cutl=0, res=127); note(ev, tm, 51, 1.2); tm += 1.5      # Cutoff-Kennlinie (17)
for r in range(0, 128, 16): cc(ev, tm - .2, cut=64, res=r); note(ev, tm, 51, 1.2); tm += 1.5                             # Resonanz (8)
for d in range(0, 128, 16): cc(ev, tm - .2, cut=90, res=0, dist=d); note(ev, tm, 51, 1.2); tm += 1.5                     # Distortion (8)
for e in (0, 32, 48, 80, 96, 127): cc(ev, tm - .2, cut=50, res=110, dist=0, env=e, dec=64); note(ev, tm, 51, 1.8); tm += 2.5  # Env Mod (6)
for d in (0, 32, 64, 96, 127): cc(ev, tm - .2, cut=30, res=110, env=100, dec=d); note(ev, tm, 51, 2.8); tm += 3.5         # Decay (5)
for r in (0, 32, 64, 96, 127): cc(ev, tm - .2, cut=127, res=0, env=64, rel=r); note(ev, tm, 51, .5); tm += 4              # Release (5)
smf(ev, '2_Regler.mid')
