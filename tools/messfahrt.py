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

# Feinmessung: Velocity-Ziel am Gerät muss 0 sein, sonst reagiert Distortion nicht
def feinmessung():
    ev, plan, tm = [], [], 1.
    def step(what, val, ln, gap=.3, **k):
        nonlocal tm
        cc(ev, tm - .2, **k); note(ev, tm, 51, ln); plan.append((what, val, round(tm, 3), ln)); tm += ln + gap
    cc(ev, 0, **OPEN)
    for w in range(99): step('wave', w, 1.2, wave=w)
    for d in list(range(0, 127, 16)) + [127]: step('dist', d, .7, wave=0, dist=d)
    for v in list(range(16, 127, 16)) + [127]: step('vol', v, .5, dist=0, vol=v)
    for r in (0, 24, 48, 72, 96):
        for c in (32, 48, 64, 80, 96, 110, 127): step('grid', (c, r), .5, vol=100, cut=c, cutl=0, res=r)
    for c in list(range(0, 127, 4)) + [127]: step('osc', c, .4, wave=99, res=127, cut=c)          # Welle 99 ist stumm: reiner Filterton
    for r in (100, 106, 112, 118, 122): step('schwelle', r, .8, cut=80, res=r)
    for e in (0, 32, 96, 127): step('env', e, .8, cut=70, res=127, env=e, dec=80)
    for d in (0, 32, 64, 80, 96, 104, 112, 118): step('dec', d, 1.5 if d < 100 else 3, cut=40, env=110, dec=d)
    for r in (64, 88, 96, 104, 108, 112, 116, 120): step('rel', r, .3, .6 if r < 100 else 5, cut=127, cutl=127, wave=0, res=0, env=64, rel=r)
    step('decaymodus', 90, 1.2, rel=90, mode=127)
    step('lfo', 127, 3, mode=0, rel=0, mod=127); cc(ev, tm, mod=0)
    smf(ev, '3_Feinmessung.mid'); return plan, tm
if __name__ == '__main__': print('3_Feinmessung.mid: %d Töne, %.0f s' % ((lambda q: (len(q[0]), q[1]))(feinmessung())))
