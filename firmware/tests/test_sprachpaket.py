#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Roundtrip und Beschädigungen des externen Sprachpakets prüfen."""
import importlib.util
import struct
import zlib
from pathlib import Path

pfad = Path(__file__).resolve().parents[1] / 'ressourcen/sprachpaket.py'
spec = importlib.util.spec_from_file_location('sprachpaket', pfad)
modul = importlib.util.module_from_spec(spec)
spec.loader.exec_module(modul)
sprachen, namen, original = modul.quelltexte()
paket = modul.packen(original)
assert modul.pruefen(paket) == original
assert len(sprachen) == 11 and len(namen) == 65


def ablehnen(p):
    try:
        modul.pruefen(p)
    except (ValueError, UnicodeDecodeError):
        return
    raise AssertionError('Defektes Paket akzeptiert')


def crc_erneuern(p):
    struct.pack_into('<I', p, 16, zlib.crc32(p[modul.HEADER.size:]))


ablehnen(paket[:-1])
p = bytearray(paket)
p[-1] ^= 1
ablehnen(p)
p = bytearray(paket)
struct.pack_into('<I', p, modul.HEADER.size, 0)
crc_erneuern(p)
ablehnen(p)
p = bytearray(paket)
start, _ = modul.ENTRY.unpack_from(p, modul.HEADER.size)
struct.pack_into('<H', p, start, 0)
crc_erneuern(p)
ablehnen(p)
p = bytearray(paket)
start, _ = modul.ENTRY.unpack_from(p, modul.HEADER.size)
first = struct.unpack_from('<H', p, start)[0]
p[start + first] = 0xff
crc_erneuern(p)
ablehnen(p)
print(f'test_sprachpaket.py: Roundtrip und Beschädigungen geprüft ({len(paket)} Byte)')
