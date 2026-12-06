#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Ergänzende Auswertung eines Flash-Abzugs (nur lesend, offline):

* Welche Originalversion (1.1.5 / 1.1.8 / 1.2.0) ist ab 0x08008000 installiert?
* Hat der Gerätebootloader die Merkmale, auf die sich der GZH-Weg der eigenen
  Firmware stützt (Dateiname update.GZH, Magic, XOR-Startwert, App-Adresse)?
* Erfolgskennzeichen bei 0x08007FFC (Referenz-Bootloader schreibt dort 0).

Aufruf: bootloader_pruefen.py flash.bin [--repo PFAD]
"""
import argparse
import struct
import sys
from pathlib import Path

APP = 0x8000
MAGIC = 0xA9B0C0D0
SEED = 0xEF3D4323
BLOCK = 0x800


def entschluesseln(gzh: bytes) -> bytes:
    magic, schluessel = struct.unpack_from("<II", gzh)
    if magic != MAGIC:
        raise ValueError("keine GZH-Datei")
    daten = gzh[12:]
    aus = bytearray(len(daten))
    for n, b in enumerate(daten):
        i, block = n % BLOCK, n // BLOCK
        x = (i * i + block * 0x4BAD) & 0xFFFFFFFF
        if x & 0x80000000:
            x -= 0x100000000
        aus[n] = b ^ (((x >> (i % 24)) ^ schluessel) & 0xFF)
    return bytes(aus)


def versionen(repo: Path):
    for v in ("1.1.5", "1.1.8", "1.2.0"):
        f = repo / f"v{v}" / "update.GZH"
        if f.exists():
            yield v, entschluesseln(f.read_bytes())


def auswerten(dump: bytes, repo: Path):
    z = []
    ergebnis = {}
    if len(dump) < APP + 8:
        return {"fehler": "Abzug zu kurz"}, ["Abzug zu kurz"]
    # installierte Version
    beste = None
    for v, p in versionen(repo):
        app = dump[APP:APP + len(p)]
        gleich = sum(1 for a, b in zip(app, p) if a == b) / len(p)
        z.append(f"App-Vergleich v{v}: {gleich * 100:6.2f} % gleich ({len(p)} Byte)")
        if beste is None or gleich > beste[1]:
            beste = (v, gleich)
    if beste:
        ergebnis["version"] = beste[0] if beste[1] == 1.0 else None
        z.append(f"Installierte Anwendung: v{beste[0]}" if beste[1] == 1.0
                 else f"Installierte Anwendung: keine der bekannten (nächste v{beste[0]})")
    # Bootloader-Merkmale
    boot = dump[:APP]
    merkmale = {
        "Dateiname update.GZH": b"update.GZH" in boot,
        "Magic 0xa9b0c0d0": struct.pack("<I", MAGIC) in boot,
        "XOR-Startwert 0xef3d4323": struct.pack("<I", SEED) in boot,
        "App-Adresse 0x08008000": struct.pack("<I", 0x08008000) in boot,
        "USB-Massenspeicher (USBS)": b"USBS" in boot,
    }
    for name, da in merkmale.items():
        z.append(f"Bootloader-Merkmal {name}: {'ja' if da else 'NEIN'}")
    ergebnis["merkmale"] = all(merkmale.values())
    sp, reset = struct.unpack_from("<II", boot)
    z.append(f"Bootloader-Vektoren: SP 0x{sp:08x}, Reset 0x{reset:08x}")
    kennzeichen = struct.unpack_from("<I", dump, APP - 4)[0]
    ergebnis["kennzeichen"] = kennzeichen
    z.append(f"Wort bei 0x08007FFC: 0x{kennzeichen:08x}"
             + (" (Update erfolgreich abgeschlossen laut Referenz-Ablauf)" if kennzeichen == 0 else ""))
    app_sp, app_reset = struct.unpack_from("<II", dump, APP)
    z.append(f"App-Vektoren: SP 0x{app_sp:08x}, Reset 0x{app_reset:08x}")
    z.append("Fazit GZH-Weg: " + ("Merkmale des Referenz-Bootloaders vorhanden – Ablauf im "
                                  "Disassembly bestätigen" if ergebnis["merkmale"] else
                                  "Merkmale fehlen – USB-Stick-Weg NICHT verwenden"))
    return ergebnis, z


def main(argv=None) -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("dump", type=Path)
    p.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[2])
    a = p.parse_args(argv)
    _, zeilen = auswerten(a.dump.read_bytes(), a.repo)
    print("\n".join(zeilen))
    return 0


if __name__ == "__main__":
    sys.exit(main())
