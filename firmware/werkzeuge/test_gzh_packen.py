#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prüft den GZH-Packer: Neuverpacken der Originalupdates (falls lokal
vorhanden) muss byte-gleich sein; eigene Images werden geprüft."""
import os
import struct
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gzh_packen import BASIS, entpacken, firmware_pruefen, packen  # noqa: E402

repo = Path(__file__).resolve().parents[2]
originale = 0
for v in ("1.1.5", "1.1.8", "1.2.0"):
    datei = repo / f"v{v}" / "update.GZH"
    if not datei.exists():
        continue
    roh = datei.read_bytes()
    schluessel, nutz = entpacken(roh)
    assert packen(nutz, schluessel) == roh, f"{v}: Neuverpacken nicht byte-gleich"
    firmware_pruefen(nutz, 512)
    originale += 1

# Eigenes Image (synthetisch): Vektortabelle ab 0x08008000
fw = struct.pack("<II", 0x20010000, BASIS + 0x101) + bytes(range(256)) * 20
gzh = packen(fw, 0x12345678)
assert len(gzh[12:]) % 0x800 == 0
k, zurueck = entpacken(gzh)
assert k == 0x12345678 and zurueck[:len(fw)] == fw and set(zurueck[len(fw):]) == {0xFF}
firmware_pruefen(fw, 224)
for falsch, grund in ((struct.pack("<II", 0x20010000, 0x08000101) + fw[8:], "Basis 0x08000000"),
                      (struct.pack("<II", 0x08000000, BASIS + 0x101) + fw[8:], "SP nicht im RAM"),
                      (struct.pack("<II", 0x20010000, BASIS + 0x100) + fw[8:], "kein Thumb")):
    try:
        firmware_pruefen(falsch, 224)
        raise AssertionError(f"nicht erkannt: {grund}")
    except ValueError:
        pass
try:
    firmware_pruefen(fw + bytes(300 * 1024), 224)
    raise AssertionError("zu groß nicht erkannt")
except ValueError:
    pass
kaputt = bytearray(gzh)
kaputt[100] ^= 1
try:
    entpacken(bytes(kaputt))
    raise AssertionError("Bitfehler nicht erkannt")
except ValueError:
    pass
print(f"test_gzh_packen: ok ({originale} Originalupdates byte-gleich neu verpackt)")
