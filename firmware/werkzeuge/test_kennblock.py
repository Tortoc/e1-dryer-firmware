#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Test für kennblock.py: setzen und prüfen eines künstlichen Abbilds."""
import os
import struct
import subprocess
import sys
import tempfile
import zlib

hier = os.path.dirname(os.path.abspath(__file__))
werkzeug = os.path.join(hier, "kennblock.py")


def lauf(*args):
    return subprocess.run([sys.executable, "-I", werkzeug, *args], capture_output=True, text=True)


with tempfile.TemporaryDirectory() as d:
    bild = bytearray(os.urandom(0x200)) + struct.pack("<IHHIII", 0x424B3145, 1, 1, 0, 0, 0x08008000)
    bild += b"1.2.3".ljust(16, b"\0") + os.urandom(1001)  # Länge nicht durch 4 teilbar
    pfad, kb = os.path.join(d, "a.bin"), os.path.join(d, "a.kb")
    open(pfad, "wb").write(bild)
    assert lauf("setzen", pfad, kb).returncode == 0
    neu = open(pfad, "rb").read()
    assert len(neu) % 4 == 0 and neu[len(bild):] == b"\xff" * (len(neu) - len(bild))
    laenge, crc = struct.unpack_from("<II", neu, 0x208)
    assert laenge == len(neu)
    genullt = bytearray(neu)
    genullt[0x20C:0x210] = b"\0\0\0\0"
    assert crc == zlib.crc32(bytes(genullt))
    assert open(kb, "rb").read() == neu[0x200:0x224]
    r = lauf("pruefen", pfad)
    assert r.returncode == 0 and "ok" in r.stdout, r.stdout
    kaputt = bytearray(neu)
    kaputt[0x300] ^= 1
    open(pfad, "wb").write(kaputt)
    assert lauf("pruefen", pfad).returncode == 1
    open(pfad, "wb").write(os.urandom(0x300))
    assert lauf("setzen", pfad, kb).returncode == 1  # kein Kennblock
print("test_kennblock.py: ok")
