#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline-Tests für das Backup-Werkzeug (kein ST-Link, kein Gerät nötig).

Aufruf: python3 -I hardware/backup_tools/test_analyze_dump.py
Enthält:
* analyze_dump.py auf synthetischen Abzügen (und, falls lokal vorhanden, auf
  einem aus Referenzbootloader + Payload zusammengesetzten Abbild),
* e1_idinfo.py (IDCODE/RDP-Auswertung),
* Sicherheits-Selbstprüfung: keine Schreib-/Lösch-/Entsperrbefehle in den
  Skripten, keine Flash-Bank in der OpenOCD-Konfiguration,
* Shell-Syntax (sh -n) und Laden der OpenOCD-Konfiguration ohne Adapter,
* Ablauf von identify.sh/dump_flash.sh gegen ein simuliertes "openocd".
"""
import importlib.util
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]


def load(name):
    spec = importlib.util.spec_from_file_location(name, HERE / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


ad = load("analyze_dump")
idinfo = load("e1_idinfo")


def vectors(sp, reset, size):
    data = bytearray(b"\x00" * size)
    struct.pack_into("<IIII", data, 0, sp, reset, reset | 1, reset | 1)
    for i in range(16, size):
        data[i] = (i * 7 + 3) & 0xFF
    return data


def synthetic(flash_kib=64, payload_len=4096):
    boot = vectors(0x20002000, 0x08000101, 0x8000)
    payload = vectors(0x2000FF80, 0x08008201, payload_len)
    dump = bytearray(b"\xff" * (flash_kib * 1024))
    dump[:0x8000] = boot
    dump[0x8000:0x8000 + payload_len] = payload
    return dump, bytes(payload), bytes(boot)


class AnalyzeTests(unittest.TestCase):
    def test_identical(self):
        dump, payload, boot = synthetic()
        r, text = ad.analyze(bytes(dump), payload, boot)
        self.assertTrue(r["app_match"])
        self.assertTrue(r["boot_match"])
        self.assertTrue(r["boot_vectors_ok"] and r["app_vectors_ok"])
        self.assertEqual(r["bootloader"], boot)
        self.assertEqual(r["after_payload_non_ff"], 0)
        self.assertIn("IDENTISCH", "\n".join(text))

    def test_app_differences_are_ranges(self):
        dump, payload, boot = synthetic()
        dump[0x8000 + 100] ^= 0x01
        for i in range(0x8000 + 200, 0x8000 + 203):
            dump[i] ^= 0xFF
        r, text = ad.analyze(bytes(dump), payload, boot)
        self.assertFalse(r["app_match"])
        self.assertEqual(r["app_diff_ranges"], [(100, 101), (200, 203)])
        joined = "\n".join(text)
        self.assertIn("0x08008064–0x08008064", joined)
        self.assertIn("0x080080c8–0x080080ca (3 Bytes)", joined)

    def test_bootloader_differs(self):
        dump, payload, boot = synthetic()
        dump[0x1000] ^= 0x55
        r, text = ad.analyze(bytes(dump), payload, boot)
        self.assertFalse(r["boot_match"])
        self.assertEqual(r["boot_same_bytes"], 0x8000 - 1)
        self.assertTrue(r["app_match"])
        self.assertIn("VERSCHIEDEN", "\n".join(text))

    def test_bootref_length_differs(self):
        dump, payload, boot = synthetic()
        r, _ = ad.analyze(bytes(dump), payload, boot[:-16])
        self.assertFalse(r["boot_match"])

    def test_implausible_vectors(self):
        dump, payload, boot = synthetic()
        struct.pack_into("<II", dump, 0, 0xFFFFFFFF, 0xFFFFFFFF)
        struct.pack_into("<II", dump, 0x8000, 0x2000FF80, 0x08000100)  # gerade, im Bootloader
        r, _ = ad.analyze(bytes(dump), None, None)
        self.assertFalse(r["boot_vectors_ok"])
        self.assertFalse(r["app_vectors_ok"])
        self.assertIsNone(r["app_match"])
        self.assertIsNone(r["boot_match"])

    def test_free_ranges_and_sectors(self):
        dump, payload, boot = synthetic()
        r, _ = ad.analyze(bytes(dump), payload, boot)
        self.assertEqual(r["free_ranges"], [(0x9000, 0x10000)])
        self.assertEqual(r["empty_sectors"], [3])
        self.assertEqual(ad.ff_ranges(b"\xff" * 10 + b"\x00" + b"\xff" * 3, 3), [(0, 10), (11, 14)])
        self.assertEqual(ad.ff_ranges(b"\xff" * 2, 3), [])

    def test_sector_layout(self):
        sectors = ad.f4_sectors(1024 * 1024)
        self.assertEqual(len(sectors), 12)
        self.assertEqual(sectors[4], (4, 0x10000, 0x10000))
        self.assertEqual(sectors[11][1] + sectors[11][2], 1024 * 1024)
        two = ad.f4_sectors(2048 * 1024)
        self.assertEqual(two[12], (12, 0x100000, 0x4000))
        self.assertEqual(len(ad.f4_sectors(256 * 1024)), 6)

    def test_short_and_uniform_dumps(self):
        _, payload, boot = synthetic()
        r, _ = ad.analyze(b"\xff" * 0x9000, payload, boot)
        self.assertFalse(r["app_match"])
        self.assertTrue(r["uniform"])
        r, _ = ad.analyze(b"", payload, boot)
        self.assertEqual(r["error"], "leer")

    def test_diff_ranges_edges(self):
        self.assertEqual(ad.diff_ranges(b"abc", b"abc"), [])
        self.assertEqual(ad.diff_ranges(b"xbz", b"abc"), [(0, 1), (2, 3)])
        with self.assertRaises(ValueError):
            ad.diff_ranges(b"a", b"ab")

    def test_cli_extracts_bootloader(self):
        dump, payload, boot = synthetic()
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            (tmp / "flash.bin").write_bytes(dump)
            (tmp / "p.bin").write_bytes(payload)
            (tmp / "b.bin").write_bytes(boot)
            out = tmp / "out"
            proc = subprocess.run(
                [sys.executable, "-I", str(HERE / "analyze_dump.py"), str(tmp / "flash.bin"),
                 "--payload", str(tmp / "p.bin"), "--bootref", str(tmp / "b.bin"),
                 "--out-dir", str(out)], capture_output=True, text=True)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            self.assertEqual((out / "bootloader.bin").read_bytes(), boot)
            self.assertIn("IDENTISCH", proc.stdout)
            self.assertEqual((tmp / "flash.bin").read_bytes(), dump)

    @unittest.skipUnless((REPO / "analysis/e1_v1.2.0_decrypted.bin").is_file()
                         and (REPO / "analysis/community_boot_reference.bin").is_file(),
                         "lokale Referenzdateien fehlen")
    def test_reference_composite_image(self):
        payload = (REPO / "analysis/e1_v1.2.0_decrypted.bin").read_bytes()
        boot = (REPO / "analysis/community_boot_reference.bin").read_bytes()
        self.assertEqual(len(payload), ad.EXPECTED_PAYLOAD_LEN)
        dump = bytearray(b"\xff" * (1024 * 1024))
        dump[:len(boot)] = boot
        dump[0x8000:0x8000 + len(payload)] = payload
        r, _ = ad.analyze(bytes(dump), payload, boot)
        self.assertTrue(r["app_match"] and r["boot_match"])
        self.assertTrue(r["boot_vectors_ok"] and r["app_vectors_ok"])
        self.assertEqual(r["empty_sectors"], [6, 7, 8, 9, 10, 11])


def log_lines(**values):
    return "\n".join("E1 %s=%s" % kv for kv in values.items())


GOOD = dict(RESET_HALT="OK", ZUSTAND="halted", IDCODE="0x10076413", CPUID="0x410fc241",
            FLASHSIZE_WORD="0x0400ffff", UID0="0x00380021", UID1="0x31345114",
            UID2="0x37383433", OPTCR="0x0fffaaed")


class IdInfoTests(unittest.TestCase):
    def interpret(self, **changes):
        values = dict(GOOD)
        values.update(changes)
        return idinfo.interpret(idinfo.parse_log("Info : x\n" + log_lines(**values)))

    def test_rdp0_f4(self):
        code, lines, derived = self.interpret()
        self.assertEqual(code, idinfo.EXIT_OK)
        self.assertEqual(derived["flash_bytes"], str(1024 * 1024))
        self.assertEqual(derived["rdp_level"], "0")
        self.assertEqual(derived["uid"], "00380021-31345114-37383433")
        self.assertIn("STM32F405/407", "\n".join(lines))

    def test_rdp_levels(self):
        self.assertEqual(self.interpret(OPTCR="0x0fff55ed")[0], idinfo.EXIT_RDP1)
        self.assertEqual(self.interpret(OPTCR="0x0fffcced")[0], idinfo.EXIT_RDP2)
        self.assertIn("NICHT entsperren", "\n".join(self.interpret(OPTCR="0x0fff00ed")[1]))

    def test_not_f4(self):
        self.assertEqual(self.interpret(IDCODE="0x20036410")[0], idinfo.EXIT_NOT_F4)  # F1
        self.assertEqual(self.interpret(CPUID="0x411fc231")[0], idinfo.EXIT_NOT_F4)  # M3
        self.assertEqual(self.interpret(FLASHSIZE_WORD="0xffffffff")[0], idinfo.EXIT_NOT_F4)
        self.assertEqual(self.interpret(OPTCR="FEHLER")[0], idinfo.EXIT_NOT_F4)

    def test_no_data(self):
        code, _, _ = idinfo.interpret(idinfo.parse_log("Error: open failed\n"))
        self.assertEqual(code, idinfo.EXIT_NO_DATA)
        code, _, _ = self.interpret(IDCODE="FEHLER", CPUID="FEHLER")
        self.assertEqual(code, idinfo.EXIT_NO_DATA)

    def test_watchdog_and_wrp_text(self):
        _, lines, _ = self.interpret(OPTCR="0x0ffeaacd")
        joined = "\n".join(lines)
        self.assertIn("HARDWARE", joined)
        self.assertIn("(nWRP=0): 0", joined)


# --- Sicherheits-Selbstprüfung -------------------------------------------------
# Muster für Befehle, die Flash/Option Bytes verändern könnten. Diese Datei und
# README.md sind ausgenommen (sie nennen die Befehle nur als Verbot).
FORBIDDEN = [
    r"\bunlock\b",
    r"\bmass_erase\b",
    r"\boptions_write\b",
    r"\boptcr2_write\b",
    r"\bprogram\b",
    r"\bflash\s+(erase\w*|write\w*|fill\w*|protect|padded_value|sync)\b",
    r"\bstm32f\d+x\s+\w+",
    r"\bst-flash\b",
    r"\bstm32flash\b",
    r"\b(mww|mwh|mwb|mwd|load_image|fast_load\w*)\b",
]
MEMORY_RMW = re.compile(r"\b(?:mmw|e1_rmw32)\s+(?![{(])(\S+)")
# write_memory nur genau einmal: in e1_rmw32 (e1_procs.tcl), mit fester Adressliste.
WRITE_MEMORY = re.compile(r"\bwrite_memory\b")
RMW_GUARD = re.compile(r"if \{\$addr ni \{([^}]*)\}\}")
ALLOWED_RMW = {
    "0xE0042008",  # DBGMCU_APB1_FZ (Watchdog im Halt einfrieren)
    "0xE000EDFC",  # DEMCR (Vector Catch auf Reset, Reset von Hand)
}


def tool_files():
    skip = {Path(__file__).name, "README.md"}
    return sorted(p for p in HERE.iterdir()
                  if p.is_file() and p.name not in skip and p.suffix in (".sh", ".cfg", ".tcl", ".py"))


class SafetyTests(unittest.TestCase):
    def test_files_present(self):
        names = {p.name for p in tool_files()}
        for required in ("check_setup.sh", "identify.sh", "dump_flash.sh", "common.sh",
                         "e1_readonly.cfg", "e1_procs.tcl", "analyze_dump.py", "e1_idinfo.py"):
            self.assertIn(required, names)

    def test_no_write_erase_unlock_commands(self):
        for path in tool_files():
            text = path.read_text(encoding="utf-8")
            for pattern in FORBIDDEN:
                match = re.search(pattern, text)
                self.assertIsNone(match, "%s enthält verbotenes Muster %r: %r" % (
                    path.name, pattern, match.group(0) if match else ""))
            for match in MEMORY_RMW.finditer(text):
                self.assertIn(match.group(1), ALLOWED_RMW, "%s: mmw auf %s" % (path.name, match.group(1)))
            writes = len(WRITE_MEMORY.findall(text))
            if path.name == "e1_procs.tcl":
                self.assertEqual(writes, 1, "write_memory nur in e1_rmw32")
                guard = RMW_GUARD.search(text)
                self.assertIsNotNone(guard, "e1_rmw32 ohne Adressprüfung")
                self.assertEqual(set(guard.group(1).split()), ALLOWED_RMW)
            else:
                self.assertEqual(writes, 0, "%s: write_memory" % path.name)

    def test_no_flash_bank_or_stock_target(self):
        for path in tool_files():
            if path.suffix not in (".cfg", ".tcl"):
                continue
            text = path.read_text(encoding="utf-8")
            self.assertNotRegex(text, r"(?m)^\s*flash\s+bank\b", path.name)
            self.assertNotRegex(text, r"target/stm32\w*\.cfg", path.name)

    def test_selfcheck_detects_forbidden(self):
        sample = "openocd -c 'stm32f4x unlock 0' -c 'flash write_image x.bin'\nmww 0x40023C08 1"
        hits = [p for p in FORBIDDEN if re.search(p, sample)]
        self.assertGreaterEqual(len(hits), 3)

    def test_shell_syntax(self):
        for path in tool_files():
            if path.suffix == ".sh":
                proc = subprocess.run(["sh", "-n", str(path)], capture_output=True, text=True)
                self.assertEqual(proc.returncode, 0, "%s: %s" % (path.name, proc.stderr))

    @unittest.skipUnless(shutil.which("openocd"), "openocd nicht installiert")
    def test_openocd_config_loads_without_adapter(self):
        proc = subprocess.run(
            ["openocd", "-s", str(HERE), "-f", "interface/stlink.cfg", "-c", "transport select hla_swd",
             "-c", "set E1_SPEED 480", "-f", "e1_readonly.cfg", "-f", "e1_procs.tcl",
             "-c", 'if {[llength [flash list]] != 0} {error "Flash-Bank definiert"}',
             "-c", 'foreach p {e1_identify e1_dump e1_reset_halt} {if {[llength [info procs $p]] != 1} {error "$p fehlt"}}',
             "-c", "shutdown"], capture_output=True, text=True, timeout=30)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)


# --- Ablauf gegen ein simuliertes openocd ---------------------------------------
FAKE_OPENOCD = r'''#!/bin/sh
# Simuliertes openocd für Tests: schreibt Abzüge aus $FAKE_FLASH, kein Gerät.
if [ "${1:-}" = "--version" ]; then echo "Open On-Chip Debugger 0.12.0 (simuliert)"; exit 0; fi
printf '%s\n' "$*" >>"$FAKE_CALLS"
for arg do
  case "$arg" in
  e1_identify)
    printf 'Info : simuliert\nE1 RESET_HALT=OK\nE1 ZUSTAND=halted\nE1 IDCODE=0x10076413\n'
    printf 'E1 CPUID=0x410fc241\nE1 FLASHSIZE_WORD=%s\nE1 UID0=0x00000001\n' "$FAKE_SIZEWORD"
    printf 'E1 UID1=0x00000002\nE1 UID2=0x00000003\nE1 OPTCR=%s\nE1 IDENTIFY=ENDE\n' "$FAKE_OPTCR" ;;
  "e1_dump "*)
    set -- $arg
    dir=$(printf '%s' "$2" | tr -d '{}'); pass=$3
    cp "$FAKE_FLASH" "$dir/flash_pass$pass.bin"
    if [ "$pass" = "${FAKE_CORRUPT_PASS:-}" ]; then printf 'X' | dd of="$dir/flash_pass$pass.bin" bs=1 seek=100 conv=notrunc 2>/dev/null; fi
    head -c 528 /dev/zero >"$dir/otp_pass$pass.bin"
    head -c 16 /dev/zero >"$dir/optionbytes_pass$pass.bin"
    printf 'E1 RESET_HALT=OK\nE1 DUMP=OK\nE1 ZUSTAND_NACH_ABZUG=halted\n'
    exit 0 ;;
  esac
done
exit 0
'''


class FlowTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())
        bindir = self.tmp / "bin"
        bindir.mkdir()
        fake = bindir / "openocd"
        fake.write_text(FAKE_OPENOCD)
        fake.chmod(0o755)
        dump, _, _ = synthetic(flash_kib=64)
        (self.tmp / "flash_src.bin").write_bytes(dump)
        self.calls = self.tmp / "calls.txt"
        self.env = dict(os.environ, PATH="%s:%s" % (bindir, os.environ.get("PATH", "")),
                        FAKE_FLASH=str(self.tmp / "flash_src.bin"), FAKE_CALLS=str(self.calls),
                        FAKE_SIZEWORD="0x0040ffff", FAKE_OPTCR="0x0fffaaed",
                        E1_BACKUP_ROOT=str(self.tmp / "backup"), E1_SPEEDS="480 100")

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def run_script(self, name, **env):
        e = dict(self.env)
        e.update(env)
        return subprocess.run(["sh", str(HERE / name)], capture_output=True, text=True, env=e, timeout=120)

    def backups(self):
        root = self.tmp / "backup"
        return [p for p in root.iterdir() if p.is_dir() and p.name != "logs"] if root.exists() else []

    def test_identify_rdp0(self):
        proc = self.run_script("identify.sh")
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        self.assertIn("RDP Level 0", proc.stdout)
        self.assertIn("connect under reset", proc.stdout)

    def test_dump_rdp0_twice_identical(self):
        proc = self.run_script("dump_flash.sh")
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        (out,) = self.backups()
        flash = (out / "flash.bin").read_bytes()
        self.assertEqual(flash, (self.tmp / "flash_src.bin").read_bytes())
        meta = (out / "metadaten.txt").read_text()
        for key in ("idcode=0x10076413", "uid=00000001-00000002-00000003", "rdp_level=0",
                    "flash_bytes=65536", "otp_bytes=528", "optionbytes_bytes=16", "openocd_version="):
            self.assertIn(key, meta)
        self.assertTrue((out / "SHA256SUMS").is_file())
        self.assertTrue((out / "bootloader.bin").is_file())
        self.assertIn("Vektortabellen", (out / "analyse.txt").read_text())
        self.assertEqual(self.calls.read_text().count("e1_dump"), 2)

    def test_dump_refused_on_rdp1(self):
        proc = self.run_script("dump_flash.sh", FAKE_OPTCR="0x0fff55ed")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("Kein Abzug", proc.stderr)
        self.assertNotIn("e1_dump", self.calls.read_text())
        for out in self.backups():
            self.assertFalse(list(out.glob("flash*.bin")))

    def test_dump_refused_on_unknown_chip(self):
        proc = self.run_script("dump_flash.sh", FAKE_SIZEWORD="0xffffffff")
        self.assertNotEqual(proc.returncode, 0)
        self.assertNotIn("e1_dump", self.calls.read_text())

    def test_dump_mismatch_detected(self):
        proc = self.run_script("dump_flash.sh", FAKE_CORRUPT_PASS="2")
        self.assertNotEqual(proc.returncode, 0)
        self.assertIn("UNTERSCHIEDLICH", proc.stdout)
        (out,) = self.backups()
        self.assertFalse((out / "flash.bin").exists())


if __name__ == "__main__":
    unittest.main(verbosity=1)
