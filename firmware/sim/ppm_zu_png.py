#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Wandelt PPM (P6) in PNG um, ohne Zusatzpakete. Aufruf: ppm_zu_png.py DATEI.ppm..."""
import struct
import sys
import zlib
from pathlib import Path


def lies_ppm(pfad):
    daten = Path(pfad).read_bytes()
    teile, pos = [], 0
    while len(teile) < 4:
        while daten[pos:pos + 1].isspace():
            pos += 1
        anfang = pos
        while not daten[pos:pos + 1].isspace():
            pos += 1
        teile.append(daten[anfang:pos])
    if teile[0] != b"P6":
        raise ValueError(f"{pfad}: kein P6")
    breite, hoehe = int(teile[1]), int(teile[2])
    return breite, hoehe, daten[pos + 1:pos + 1 + breite * hoehe * 3]


def schreibe_png(pfad, breite, hoehe, rgb):
    def block(art, inhalt):
        return struct.pack(">I", len(inhalt)) + art + inhalt + struct.pack(">I", zlib.crc32(art + inhalt))
    zeilen = b"".join(b"\0" + rgb[y * breite * 3:(y + 1) * breite * 3] for y in range(hoehe))
    png = b"\x89PNG\r\n\x1a\n" + block(b"IHDR", struct.pack(">IIBBBBB", breite, hoehe, 8, 2, 0, 0, 0))
    png += block(b"IDAT", zlib.compress(zeilen, 9)) + block(b"IEND", b"")
    Path(pfad).write_bytes(png)


for p in sys.argv[1:]:
    b, h, rgb = lies_ppm(p)
    ziel = str(Path(p).with_suffix(".png"))
    schreibe_png(ziel, b, h, rgb)
    print(ziel)
