#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Verpackt eine eigene Firmware in das Chitu-Updateformat (update.GZH).

Format (aus der Analyse der Originalupdates 1.1.5/1.1.8/1.2.0, siehe
analysis/decrypt_gzh.py und analysis/verify_gzh_integrity.py):
  Header: Magic 0xa9b0c0d0, Schlüssel, XOR-Prüfwort (je 32 Bit, little endian)
  Nutzdaten: Firmware ab 0x08008000, auf 2-KiB-Blöcke mit 0xFF aufgefüllt,
  byteweise mit einem Schlüsselstrom verknüpft (symmetrisch).
  Prüfwort = 0xef3d4323 XOR alle 32-Bit-Wörter der verschlüsselten Nutzdaten.

Die Firmware muss für 0x08008000 gebaut sein (-DE1_FLASH_START=0x08008000).
Ob der Bootloader des eigenen Geräts genau so arbeitet, ist erst nach der
Analyse des Flash-Dumps bestätigt – vorher nicht auf das Gerät bringen.

Aufruf: gzh_packen.py FIRMWARE.bin update.GZH [--max-kib 224] [--schluessel 0x...]
"""
import argparse
import struct
import sys
import zlib
from pathlib import Path

MAGIC = 0xA9B0C0D0
SEED = 0xEF3D4323
BLOCK = 0x800
BASIS = 0x08008000
BOOT_MAX_DATEI = 0x38000  # Referenz-Bootloader: Dateigröße (inkl. Header) muss kleiner sein
STANDARD_SCHLUESSEL = 0x45315F31  # "1_1E", beliebig; Originale nutzen je Version einen anderen


def schluessel_aus(firmware: bytes) -> int:
    """Standard: je Firmware ein eigener Schlüssel (CRC32 des Images). Der
    Bootloader vergleicht den Schlüssel vermutlich mit dem der installierten
    Anwendung und überspringt sonst ein Update („gleiche Firmware“)."""
    k = zlib.crc32(firmware)
    return k if k not in (0, 0xFFFFFFFF) else STANDARD_SCHLUESSEL


def transform(daten: bytes, schluessel: int) -> bytes:
    """Symmetrischer Schlüsselstrom wie im Original (Ver- und Entschlüsseln)."""
    aus = bytearray(len(daten))
    for n, b in enumerate(daten):
        i, block = n % BLOCK, n // BLOCK
        x = (i * i + block * 0x4BAD) & 0xFFFFFFFF
        if x & 0x80000000:
            x -= 0x100000000
        aus[n] = b ^ (((x >> (i % 24)) ^ schluessel) & 0xFF)
    return bytes(aus)


def pruefwort(verschluesselt: bytes) -> int:
    p = SEED
    for (w,) in struct.iter_unpack("<I", verschluesselt):
        p ^= w
    return p


def packen(firmware: bytes, schluessel: int) -> bytes:
    rest = len(firmware) % BLOCK
    daten = firmware + b"\xff" * ((BLOCK - rest) % BLOCK)
    verschluesselt = transform(daten, schluessel)
    return struct.pack("<III", MAGIC, schluessel, pruefwort(verschluesselt)) + verschluesselt


def entpacken(gzh: bytes):
    magic, schluessel, pruef = struct.unpack_from("<III", gzh)
    if magic != MAGIC:
        raise ValueError(f"falsche Magic 0x{magic:08x}")
    verschluesselt = gzh[12:]
    if len(verschluesselt) % BLOCK:
        raise ValueError("Nutzdaten keine ganzen 2-KiB-Blöcke")
    if pruefwort(verschluesselt) != pruef:
        raise ValueError("XOR-Prüfwort stimmt nicht")
    return schluessel, transform(verschluesselt, schluessel)


def firmware_pruefen(fw: bytes, max_kib: int) -> None:
    if len(fw) < 8:
        raise ValueError("Firmware zu kurz")
    sp, reset = struct.unpack_from("<II", fw)
    if not 0x20000000 < sp <= 0x20020000:
        raise ValueError(f"Stackpointer 0x{sp:08x} liegt nicht im RAM")
    if not reset & 1:
        raise ValueError("Reset-Vektor ist keine Thumb-Adresse")
    ziel = reset & ~1
    if not BASIS <= ziel < BASIS + len(fw):
        raise ValueError(f"Reset-Vektor 0x{reset:08x} nicht im Image ab 0x{BASIS:08x} – "
                         "Firmware mit -DE1_FLASH_START=0x08008000 bauen")
    if len(fw) > max_kib * 1024:
        raise ValueError(f"Firmware {len(fw)} Byte größer als {max_kib} KiB")


def main(argv=None) -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("firmware", type=Path)
    p.add_argument("ausgabe", type=Path)
    p.add_argument("--max-kib", type=int, default=224,
                   help="Platz hinter dem Bootloader (F401xC: 224, F401xE: 480)")
    p.add_argument("--schluessel", type=lambda s: int(s, 0), default=None,
                   help="Standard: CRC32 der Firmware (je Build verschieden)")
    a = p.parse_args(argv)
    fw = a.firmware.read_bytes()
    try:
        firmware_pruefen(fw, a.max_kib)
    except ValueError as e:
        print(f"Fehler: {e}", file=sys.stderr)
        return 1
    if a.schluessel is None:
        a.schluessel = schluessel_aus(fw)
    gzh = packen(fw, a.schluessel)
    if len(gzh) >= BOOT_MAX_DATEI:
        print(f"Fehler: update.GZH mit {len(gzh)} Byte ist nicht kleiner als 0x38000 "
              "(Grenze des Bootloaders)", file=sys.stderr)
        return 1
    schluessel, zurueck = entpacken(gzh)
    assert schluessel == a.schluessel and zurueck[:len(fw)] == fw
    a.ausgabe.write_bytes(gzh)
    print(f"{a.ausgabe}: {len(gzh)} Byte, {len(gzh[12:]) // BLOCK} Blöcke, "
          f"Schlüssel 0x{a.schluessel:08x}, Prüfwort 0x{struct.unpack_from('<I', gzh, 8)[0]:08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
