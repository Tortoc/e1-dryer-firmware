#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Test mit synthetischem Abzug: Community-Referenz-Bootloader + v1.2.0."""
import os
import struct
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bootloader_pruefen import APP, auswerten, versionen  # noqa: E402

repo = Path(__file__).resolve().parents[2]
boot = (repo / "analysis" / "community_boot_reference.bin").read_bytes()
vers = dict(versionen(repo))
if not boot or "1.2.0" not in vers:
    print("test_bootloader_pruefen: übersprungen (Referenzdateien fehlen)")
    sys.exit(0)
assert len(boot) == APP
app = vers["1.2.0"]
dump = bytearray(boot + app + b"\xff" * (0x40000 - APP - len(app)))
dump[APP - 4:APP] = struct.pack("<I", 0)
e, zeilen = auswerten(bytes(dump), repo)
assert e["version"] == "1.2.0", zeilen
assert e["merkmale"], zeilen
assert e["kennzeichen"] == 0
# fremder Bootloader: Merkmale fehlen
dump2 = bytearray(dump)
dump2[:APP] = b"\x00" * APP
e2, _ = auswerten(bytes(dump2), repo)
assert not e2["merkmale"]
# unbekannte App
dump3 = bytearray(dump)
dump3[APP + 100] ^= 0xFF
e3, _ = auswerten(bytes(dump3), repo)
assert e3["version"] is None
print("test_bootloader_pruefen: ok")
