#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Wertet einen Flash-Abzug des Chitu E1 offline aus (kein Gerätezugriff).

Aufruf:
  python3 -I hardware/backup_tools/analyze_dump.py BACKUP/flash.bin [--out-dir DIR]
          [--payload analysis/e1_v1.2.0_decrypted.bin]
          [--bootref analysis/community_boot_reference.bin]

Prüft:
* Anwendung ab Offset 0x8000 gegen die entschlüsselte Update-Payload 1.2.0
  (Übereinstimmung bzw. abweichende Bereiche),
* Bootloader 0x0–0x8000: extrahiert ihn als bootloader.bin (in --out-dir),
  SHA-256 und Byte-Vergleich mit dem Community-Referenzbootloader,
* Vektortabellen von Bootloader und Anwendung (Stackpointer/Reset plausibel),
* freie (0xFF-)Bereiche und vollständig leere STM32F4-Sektoren.

Alle Aussagen sind Befunde über Bytes, keine Aussage über Funktion oder
Flash-Tauglichkeit. Schreibt nur bootloader.bin in --out-dir.
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

FLASH_BASE = 0x08000000
APP_OFFSET = 0x8000
REPO = Path(__file__).resolve().parents[2]
DEFAULT_PAYLOAD = REPO / "analysis" / "e1_v1.2.0_decrypted.bin"
DEFAULT_BOOTREF = REPO / "analysis" / "community_boot_reference.bin"
EXPECTED_PAYLOAD_LEN = 194560

# SRAM-Bereiche, in denen ein initialer Stackpointer plausibel ist
# (STM32F4: SRAM ab 0x20000000 bis max. 384 KiB, CCM 64 KiB ab 0x10000000).
SP_RANGES = ((0x20000000, 0x20000000 + 384 * 1024), (0x10000000, 0x10010000))


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def diff_ranges(a, b):
    """Liste (start, ende_exklusiv) zusammenhängender Abweichungen; gleiche Länge."""
    if len(a) != len(b):
        raise ValueError("diff_ranges braucht gleich lange Daten")
    ranges = []
    start = None
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            if start is None:
                start = i
        elif start is not None:
            ranges.append((start, i))
            start = None
    if start is not None:
        ranges.append((start, len(a)))
    return ranges


def ff_ranges(data, min_len=1024):
    """Zusammenhängende 0xFF-Bereiche mit mindestens min_len Bytes."""
    ranges = []
    i = 0
    n = len(data)
    while i < n:
        if data[i] != 0xFF:
            i += 1
            continue
        j = i
        while j < n and data[j] == 0xFF:
            j += 1
        if j - i >= min_len:
            ranges.append((i, j))
        i = j
    return ranges


def f4_sectors(flash_size):
    """Sektoren (Nummer, Offset, Größe) im STM32F4-Layout (16/64/128 KiB).

    Bei 2 MiB (F42x/43x) zweite Bank ab 1 MiB mit gleichem Layout. Klone
    (z. B. GD32F4 > 1 MiB) können abweichen.
    """
    bank = [16 * 1024] * 4 + [64 * 1024] + [128 * 1024] * 7
    sectors = []
    offset = 0
    number = 0
    banks = 2 if flash_size > 1024 * 1024 else 1
    for b in range(banks):
        if b == 1:
            number = 12
        for size in bank:
            if offset >= flash_size:
                return sectors
            sectors.append((number, offset, min(size, flash_size - offset)))
            offset += size
            number += 1
    return sectors


def check_vectors(data, offset, flash_size, label, expect_reset_from, expect_reset_to):
    """Prüft SP und Reset-Vektor; liefert (ok, Zeilen)."""
    lines = []
    if len(data) < offset + 8:
        return False, ["%s: zu kurz für eine Vektortabelle" % label]
    sp, reset = struct.unpack_from("<II", data, offset)
    nmi, hardfault = struct.unpack_from("<II", data, offset + 8) if len(data) >= offset + 16 else (0, 0)
    ok = True
    sp_ok = any(lo < sp <= hi for lo, hi in SP_RANGES) and sp % 4 == 0
    lines.append("%s @0x%08x: SP=0x%08x (%s)" % (
        label, FLASH_BASE + offset, sp, "plausibel" if sp_ok else "UNPLAUSIBEL"))
    ok &= sp_ok
    target = reset & ~1
    reset_ok = bool(reset & 1) and FLASH_BASE + expect_reset_from <= target < FLASH_BASE + min(expect_reset_to, flash_size)
    lines.append("  Reset=0x%08x (%s; erwartet Thumb-Adresse in 0x%08x–0x%08x)" % (
        reset, "plausibel" if reset_ok else "UNPLAUSIBEL",
        FLASH_BASE + expect_reset_from, FLASH_BASE + min(expect_reset_to, flash_size) - 1))
    ok &= reset_ok
    for name, value in (("NMI", nmi), ("HardFault", hardfault)):
        handler_ok = value == 0 or (value & 1 and FLASH_BASE <= (value & ~1) < FLASH_BASE + flash_size)
        lines.append("  %s=0x%08x (%s)" % (name, value, "plausibel" if handler_ok else "UNPLAUSIBEL"))
        ok &= bool(handler_ok)
    return bool(ok), lines


def fmt_ranges(ranges, base, limit=20):
    out = []
    for start, end in ranges[:limit]:
        out.append("    0x%08x–0x%08x (%d Bytes)" % (base + start, base + end - 1, end - start))
    if len(ranges) > limit:
        out.append("    … %d weitere Bereiche" % (len(ranges) - limit))
    return out


def analyze(dump, payload, bootref, min_free=1024):
    """Liefert (Ergebnis-Dict, Textzeilen). Rein funktional, für Tests."""
    result = {}
    lines = []
    size = len(dump)
    result["dump_size"] = size
    result["dump_sha256"] = sha256(dump)
    lines.append("Abzug: %d Bytes (%d KiB), SHA-256 %s" % (size, size // 1024, result["dump_sha256"]))
    if size == 0:
        lines.append("FEHLER: Abzug ist leer.")
        result["error"] = "leer"
        return result, lines
    if dump.count(0xFF) == size or dump.count(0x00) == size:
        lines.append("WARNUNG: Abzug besteht nur aus 0x%02x – Lesefehler oder Ausleseschutz?" % dump[0])
        result["uniform"] = True

    # Anwendung gegen Payload
    lines.append("")
    lines.append("== Anwendung ab 0x%08x gegen Update-Payload ==" % (FLASH_BASE + APP_OFFSET))
    if payload is None:
        lines.append("Payload nicht vorhanden – Vergleich übersprungen.")
        result["app_match"] = None
    else:
        lines.append("Payload: %d Bytes, SHA-256 %s" % (len(payload), sha256(payload)))
        app = dump[APP_OFFSET:APP_OFFSET + len(payload)]
        if len(app) < len(payload):
            lines.append("Abzug zu kurz: nur %d von %d Bytes ab 0x8000 vorhanden." % (len(app), len(payload)))
            result["app_match"] = False
            result["app_diff_ranges"] = None
        else:
            ranges = diff_ranges(app, payload)
            result["app_diff_ranges"] = ranges
            result["app_match"] = not ranges
            if not ranges:
                lines.append("IDENTISCH: Flash 0x%08x–0x%08x entspricht der Payload byte für byte." % (
                    FLASH_BASE + APP_OFFSET, FLASH_BASE + APP_OFFSET + len(payload) - 1))
            else:
                ndiff = sum(e - s for s, e in ranges)
                lines.append("ABWEICHUNG: %d Bytes in %d Bereichen (andere Version, Einstellungen "
                             "oder Lesefehler):" % (ndiff, len(ranges)))
                lines.extend(fmt_ranges(ranges, FLASH_BASE + APP_OFFSET))
        tail = dump[APP_OFFSET + len(payload):]
        if tail:
            used = len(tail) - tail.count(0xFF)
            result["after_payload_non_ff"] = used
            lines.append("Nach dem Payload-Ende (ab 0x%08x): %d von %d Bytes ≠ 0xFF." % (
                FLASH_BASE + APP_OFFSET + len(payload), used, len(tail)))

    # Bootloader
    lines.append("")
    lines.append("== Bootloader 0x%08x–0x%08x ==" % (FLASH_BASE, FLASH_BASE + APP_OFFSET - 1))
    boot = dump[:APP_OFFSET]
    result["bootloader"] = boot
    result["bootloader_sha256"] = sha256(boot)
    lines.append("Länge %d Bytes, SHA-256 %s" % (len(boot), result["bootloader_sha256"]))
    if bootref is None:
        lines.append("Community-Referenz nicht vorhanden – Vergleich übersprungen.")
        result["boot_match"] = None
    else:
        lines.append("Community-Referenz: %d Bytes, SHA-256 %s" % (len(bootref), sha256(bootref)))
        n = min(len(boot), len(bootref))
        same = sum(1 for i in range(n) if boot[i] == bootref[i])
        result["boot_same_bytes"] = same
        result["boot_match"] = len(boot) == len(bootref) and same == n
        if result["boot_match"]:
            lines.append("IDENTISCH mit der Community-Referenz (SHA-256 gleich).")
        else:
            lines.append("VERSCHIEDEN: %d von %d Bytes gleich (%.1f %%)%s." % (
                same, n, 100.0 * same / n if n else 0.0,
                "" if len(boot) == len(bootref) else ", Längen unterschiedlich"))
            if len(boot) == len(bootref):
                lines.extend(fmt_ranges(diff_ranges(boot, bootref), FLASH_BASE, limit=10))
    if size > APP_OFFSET:
        boot_free = boot.count(0xFF)
        lines.append("0xFF-Bytes im Bootloaderbereich: %d" % boot_free)

    # Vektortabellen
    lines.append("")
    lines.append("== Vektortabellen ==")
    ok_boot, vl = check_vectors(dump, 0, size, "Bootloader", 0, APP_OFFSET)
    lines.extend(vl)
    ok_app, vl = check_vectors(dump, APP_OFFSET, size, "Anwendung", APP_OFFSET, size)
    lines.extend(vl)
    result["boot_vectors_ok"] = ok_boot
    result["app_vectors_ok"] = ok_app

    # Freie Bereiche
    lines.append("")
    lines.append("== Freie Bereiche (0xFF, ≥ %d Bytes) ==" % min_free)
    free = ff_ranges(dump, min_free)
    result["free_ranges"] = free
    if free:
        lines.extend(fmt_ranges(free, FLASH_BASE))
    else:
        lines.append("    keine")
    empty = [s for s in f4_sectors(size) if dump[s[1]:s[1] + s[2]].count(0xFF) == s[2]]
    result["empty_sectors"] = [s[0] for s in empty]
    lines.append("Vollständig leere Sektoren (F4-Layout): %s" % (
        ", ".join("%d (0x%08x, %d KiB)" % (n, FLASH_BASE + o, sz // 1024) for n, o, sz in empty) or "keine"))
    lines.append("")
    lines.append("Hinweis: reine Bytebefunde; keine Aussage über Funktion oder Flash-Tauglichkeit.")
    return result, lines


def load_optional(path):
    p = Path(path)
    if not p.is_file():
        return None
    return p.read_bytes()


def main(argv=None):
    parser = argparse.ArgumentParser(description="Flash-Abzug des Chitu E1 offline auswerten.")
    parser.add_argument("dump", help="flash.bin (Abzug ab 0x08000000)")
    parser.add_argument("--out-dir", help="Ordner für bootloader.bin (Standard: Ordner des Abzugs)")
    parser.add_argument("--payload", default=str(DEFAULT_PAYLOAD))
    parser.add_argument("--bootref", default=str(DEFAULT_BOOTREF))
    parser.add_argument("--min-free", type=int, default=1024)
    args = parser.parse_args(argv)
    dump_path = Path(args.dump)
    if not dump_path.is_file():
        print("FEHLER: %s nicht gefunden" % dump_path, file=sys.stderr)
        return 2
    dump = dump_path.read_bytes()
    payload = load_optional(args.payload)
    if payload is not None and Path(args.payload).resolve() == DEFAULT_PAYLOAD.resolve() \
            and len(payload) != EXPECTED_PAYLOAD_LEN:
        print("WARNUNG: Payload hat %d statt %d Bytes" % (len(payload), EXPECTED_PAYLOAD_LEN))
    bootref = load_optional(args.bootref)
    result, lines = analyze(dump, payload, bootref, args.min_free)
    print("\n".join(lines))
    out_dir = Path(args.out_dir) if args.out_dir else dump_path.parent
    if result.get("bootloader") and len(dump) >= APP_OFFSET:
        target = out_dir / "bootloader.bin"
        if target.resolve() == dump_path.resolve():
            print("FEHLER: bootloader.bin würde den Abzug überschreiben", file=sys.stderr)
            return 2
        out_dir.mkdir(parents=True, exist_ok=True)
        target.write_bytes(result["bootloader"])
        print("Bootloader extrahiert: %s" % target)
    return 0


if __name__ == "__main__":
    sys.exit(main())
