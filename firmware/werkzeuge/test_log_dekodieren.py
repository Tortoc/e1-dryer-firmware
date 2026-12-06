#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from log_dekodieren import GROESSE, MAGIC, dekodiere  # noqa: E402


def abzug(text: bytes) -> bytes:
    daten = bytearray(GROESSE)
    for i, b in enumerate(text):
        daten[i % GROESSE] = b
    return struct.pack("<II", MAGIC, len(text)) + bytes(daten)


assert dekodiere(abzug(b"")) == ""
assert dekodiere(abzug(b"lebt 1 s\r\n")) == "lebt 1 s\n"
lang = b"".join(b"%05d\n" % i for i in range(1000))  # 6000 Bytes, Ringpuffer läuft über
assert dekodiere(abzug(lang)) == lang[-GROESSE:].decode()
try:
    dekodiere(b"\0" * (8 + GROESSE))
    raise AssertionError("falsche Magic nicht erkannt")
except ValueError:
    pass
try:
    dekodiere(b"")
    raise AssertionError("kurzer Abzug nicht erkannt")
except ValueError:
    pass
print("test_log_dekodieren: ok")
