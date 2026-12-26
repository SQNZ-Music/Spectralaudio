#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fasst eigene Originaldaten zusammen; packen mit fm1-docks tools/hbmod.py --pack KASKADE-DATA daten.bin
   python3 make_datapack.py Syntrack_Wellen.bin V1_14.HEX dump.syx daten.bin"""
import sys
waves, hexf, syx, out = sys.argv[1:5]
w = open(waves, 'rb').read()[:25600]; assert len(w) == 25600, 'Wellen: 25600 Byte erwartet'
rom = {}
for l in open(hexf):
    if l.startswith(':'):
        b = bytes.fromhex(l.strip()[1:]); assert sum(b) & 255 == 0, 'HEX beschädigt'
        if b[3] == 0: rom.update({b[1] * 256 + b[2] + i: x for i, x in enumerate(b[4:4 + b[0]])})
ee = {}
for m in open(syx, 'rb').read().split(b'\xf0')[1:]:
    v = m[:m.index(0xF7)][-4:]; ee[(v[0] << 7 | v[1]) - 1] = (v[2] << 7 | v[3]) & 255
snd = bytes(rom[0x1F00 + i] for i in range(29 * 7)) + b''.join(bytes(ee[(9 + 7 * (p - 29) if p < 64 else 256 + 7 * (p - 64)) + k] for k in range(7)) for p in range(29, 99))
data = b'KSD1' + bytes((x - 128) & 255 for x in w) + snd + bytes(ee[i] for i in range(8))
assert len(data) == 4 + 25600 + 693 + 8
open(out, 'wb').write(data); print(out, len(data), 'Byte')
