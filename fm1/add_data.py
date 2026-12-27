#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Legt weitere .dock-Dateien (etwa das eigene Datenpaket KASKADE-DATA) in ein fertiges FM-1-Paket (.fwsc) von fm1-dock.

  add_data.py --dock PFAD/zu/fm1-dock EIN.fwsc DATEI.dock [...] AUS.fwsc

Das Ergebnis enthält die eigenen Originaldaten und ist deshalb nur für den eigenen Gebrauch."""
import argparse, struct, sys
from pathlib import Path

ap = argparse.ArgumentParser(); ap.add_argument("--dock", type=Path, required=True); ap.add_argument("--sdk", type=Path, help="schreibt die SDK-Dateien aus EIN dorthin"); ap.add_argument("ein", type=Path)
ap.add_argument("docks", type=Path, nargs="*"); ap.add_argument("aus", type=Path); a = ap.parse_args()
sys.path.insert(0, str(a.dock / "tools"))
import fm1pkg_make as fm, hbmod  # noqa: E402

XIP, TABLE = 0x02000120, 0x02014000


def unpack(raw):
    """(Kennung, flash.bin, ota.bin)"""
    ident, log = "", bytearray()
    for i in range(20):
        m = raw[i * 48 + 47]; log += raw[i * 48:i * 48 + 47]
        if m != 0x7D: ident += chr((m - i - 1) & 0xFF)
    log += raw[960:]; hdr = bytearray(log[:0x40]); fm.enc(hdr, 0, 0x40); files = {}
    for i in range(struct.unpack_from("<H", hdr, 8)[0]):
        e = bytearray(log[0x40 + i * 0x50:0x90 + i * 0x50]); fm.enc(e, 0, 0x50)
        off, n = struct.unpack_from("<HHHHIII", e)[4:6]
        files[e[0x40:].split(b"\0")[0].decode()] = bytes(log[off:off + n])
    return ident, files["flash.bin"], files["ota.bin"]


def ents(buf, at):
    while True:
        c, d, off, n, fl, _, ix, nm = struct.unpack_from("<HHIIBBH16s", buf, at)
        if fm.crc16(buf[at + 2:at + 32]) != c: return
        yield nm.split(b"\0")[0].decode("latin-1"), off, n; at += 32


ident, flash, ota = unpack(a.ein.read_bytes())
head = bytearray(flash[:0xA0])
for o in range(0, 0xA0, 32): fm.enc(head, o, 32)
spl = next((o, n) for nm, o, n in ents(head, 32) if nm == "uboot.boot")
area = bytearray(flash[0x4000:]); fm.sfc(area, 0, len(area), 0, fm.KEY)
E = {nm: (o, n) for nm, o, n in ents(area, 32)}
img = bytearray(area[E["app.bin"][0]:sum(E["app.bin"])])
cfg_at = sum(E["cfg_tool.bin"]); eq = next((o, n) for nm, o, n in ents(area, cfg_at + 32) if nm == "eq_cfg_hw.bin")
parts = {"uboot.boot": flash[spl[0]:sum(spl)], "cfg_tool.bin": bytes(area[E["cfg_tool.bin"][0]:cfg_at]),
         "cfg/eq_cfg_hw.bin": bytes(area[cfg_at + eq[0]:cfg_at + sum(eq)])}
fm.sdk_file = lambda rel: parts[rel]
if a.sdk:                                            # die drei SDK-Dateien für den Bau eines neuen Pakets
    for k, v in parts.items(): f = a.sdk / "cpu/wl82/tools" / k; f.parent.mkdir(parents=True, exist_ok=True); f.write_bytes(v)
make = lambda image: fm.ufw(fm.flash_image(bytes(image), fm.KEY, pad=False), ota, ident)
if make(img) != a.ein.read_bytes(): raise SystemExit("Dieses Paket lässt sich nicht unverändert wieder zusammensetzen: abgebrochen")

t = TABLE - XIP; n = 0
while struct.unpack_from("<I", img, t + 16 * n)[0] == 0x544F4C53: n += 1
for p in a.docks:
    img += b"\xff" * (-(XIP + len(img)) % 0x1000); at = XIP + len(img)
    blob = hbmod.move(p.read_bytes(), at); h, _, _ = hbmod.parse(blob)
    struct.pack_into("<IIII", img, t + 16 * n, 0x544F4C53, at, len(blob), h["crc"]); img += blob; n += 1
    print(f"{h['name']}: {len(blob)} B bei {at:#010x}")
img += b"\xff" * (-len(img) % 16)
a.aus.write_bytes(make(img)); print(f"{a.aus}: {a.aus.stat().st_size} B, Kennung {ident}")
