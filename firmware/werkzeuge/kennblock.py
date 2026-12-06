#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Kennblock eines E1-Abbilds setzen bzw. prüfen (core/include/e1/kennblock.h).

  kennblock.py setzen ABBILD.bin KENNBLOCK.out
      Abbild auf ein Vielfaches von 4 auffüllen (0xFF wie gelöschter Flash),
      Länge und CRC-32 eintragen; die 36 Byte des Kennblocks zusätzlich nach
      KENNBLOCK.out schreiben (für objcopy --update-section ins ELF).
  kennblock.py pruefen ABBILD.bin
      Kennblock ausgeben und CRC prüfen (Rückgabe 1 bei Fehler).
"""
import struct
import sys
import zlib

OFFSET = 0x200
MAGIE = 0x424B3145
FORMAT = 1
GROESSE = 36
CRC_POS = OFFSET + 12
ARTEN = {1: "Anwendung", 2: "Bootloader"}


def crc(daten):
    d = bytearray(daten)
    d[CRC_POS:CRC_POS + 4] = b"\0\0\0\0"
    return zlib.crc32(bytes(d)) & 0xFFFFFFFF


def kopf(daten):
    if len(daten) < OFFSET + GROESSE:
        raise ValueError("Abbild zu klein")
    magie, fmt, art, laenge, c, adr = struct.unpack_from("<IHHIII", daten, OFFSET)
    version = daten[OFFSET + 20:OFFSET + 36].split(b"\0", 1)[0].decode("ascii", "replace")
    if magie != MAGIE or fmt != FORMAT:
        raise ValueError("kein Kennblock bei 0x200")
    return art, laenge, c, adr, version


def setzen(pfad, aus):
    daten = bytearray(open(pfad, "rb").read())
    kopf(daten)
    while len(daten) % 4:
        daten.append(0xFF)
    struct.pack_into("<I", daten, OFFSET + 8, len(daten))
    struct.pack_into("<I", daten, CRC_POS, crc(daten))
    open(pfad, "wb").write(daten)
    open(aus, "wb").write(daten[OFFSET:OFFSET + GROESSE])


def pruefen(pfad):
    daten = open(pfad, "rb").read()
    art, laenge, c, adr, version = kopf(daten)
    ok = laenge == len(daten) and c == crc(daten[:laenge])
    print(f"{ARTEN.get(art, art)} {version} für 0x{adr:08x}, {laenge} Byte, "
          f"CRC 0x{c:08x}: {'ok' if ok else 'FEHLER'}")
    return ok


def main(argv):
    try:
        if len(argv) == 4 and argv[1] == "setzen":
            setzen(argv[2], argv[3])
            return 0
        if len(argv) == 3 and argv[1] == "pruefen":
            return 0 if pruefen(argv[2]) else 1
    except (OSError, ValueError) as e:
        print(f"kennblock.py: {e}", file=sys.stderr)
        return 1
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
