#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Dekodiert einen per SWD gelesenen Abzug von e1_debug_puffer (debug.h)."""
import struct
import sys

MAGIC = 0x474C3145
GROESSE = 2048


def dekodiere(roh: bytes) -> str:
    if len(roh) < 8 + GROESSE:
        raise ValueError(f"Abzug zu kurz: {len(roh)} Bytes")
    magic, geschrieben = struct.unpack_from("<II", roh, 0)
    if magic != MAGIC:
        raise ValueError(f"Magic 0x{magic:08x} statt 0x{MAGIC:08x} – Firmware läuft nicht oder falsche ELF-Datei")
    daten = roh[8:8 + GROESSE]
    if geschrieben <= GROESSE:
        text = daten[:geschrieben]
    else:
        start = geschrieben % GROESSE
        text = daten[start:] + daten[:start]
    return text.decode("utf-8", errors="replace").replace("\r\n", "\n")


def main() -> int:
    if len(sys.argv) != 2:
        print("Aufruf: log_dekodieren.py ABZUG.bin", file=sys.stderr)
        return 2
    with open(sys.argv[1], "rb") as f:
        roh = f.read()
    try:
        sys.stdout.write(dekodiere(roh))
    except ValueError as e:
        print(f"Fehler: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
