#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Erstellt und prüft ein endianunabhängig beschriebenes E1-Sprachpaket.

Kein Gerätezugriff: Dieses Werkzeug schreibt ausschließlich die Ausgabedatei.
Das Format enthält absolute Offsets relativ zum Paketanfang und CRC-32.
"""
import argparse
import ast
import re
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAGIC = b'E1LP'
VERSION = 1
HEADER = struct.Struct('<4sHHIIII')
ENTRY = struct.Struct('<II')
MAX_GROESSE = 20 * 1024


def quelltexte():
    header = (ROOT / 'ui/e1_texte.h').read_text(encoding='utf-8')
    quelle = (ROOT / 'ui/e1_texte.c').read_text(encoding='utf-8')
    sprachen = re.findall(r'E1_SPRACHE_([A-Z]{2})\b', header)
    # Nur die Sprachen bis E1_SPRACHEN_PAKET (CJK gibt es nur intern).
    letzte = re.search(r'#define E1_SPRACHEN_PAKET \(E1_SPRACHE_([A-Z]{2}) \+ 1\)', header)
    if not letzte:
        raise ValueError('E1_SPRACHEN_PAKET fehlt')
    sprachen = sprachen[:sprachen.index(letzte.group(1)) + 1]
    namen = re.findall(r'\b(T_[A-Z_]+)\b', header)
    namen = [n for n in namen if n != 'T_TEXTE']
    if len(set(sprachen)) != len(sprachen) or len(set(namen)) != len(namen):
        raise ValueError('Doppelte Sprache oder Textkennung')
    alle = []
    for sprache in sprachen:
        block = re.search(r'\[E1_SPRACHE_' + sprache + r'\] = \{(.*?)\n    \},', quelle, re.S)
        if not block:
            raise ValueError(f'{sprache}: Sprachblock fehlt')
        paare = re.findall(r'\[(T_[A-Z_]+)\] = ("(?:[^"\\]|\\.)*")', block.group(1))
        if len(paare) != len(namen) or {k for k, _ in paare} != set(namen):
            raise ValueError(f'{sprache}: fehlende oder doppelte Texte')
        werte = {k: ast.literal_eval(v) for k, v in paare}
        if any('\0' in v or not v for v in werte.values()):
            raise ValueError(f'{sprache}: leerer Text oder Nullbyte')
        alle.append([werte[n].encode('utf-8') + b'\0' for n in namen])
    return sprachen, namen, alle


def packen(alle):
    if not alle or not alle[0] or any(len(s) != len(alle[0]) for s in alle):
        raise ValueError('Uneinheitliche Sprachdaten')
    anzahl, texte = len(alle), len(alle[0])
    position = HEADER.size + anzahl * ENTRY.size
    verzeichnis = bytearray()
    daten = bytearray()
    for sprache in alle:
        inhalt = bytearray(texte * 2)
        for i, wert in enumerate(sprache):
            if not wert.endswith(b'\0') or b'\0' in wert[:-1]:
                raise ValueError('Ungültiger Text')
            if len(inhalt) > 0xffff:
                raise ValueError('Sprachblock zu groß')
            struct.pack_into('<H', inhalt, i * 2, len(inhalt))
            inhalt.extend(wert)
        verzeichnis.extend(ENTRY.pack(position, len(inhalt)))
        daten.extend(inhalt)
        position += len(inhalt)
    payload = bytes(verzeichnis + daten)
    if position > MAX_GROESSE:
        raise ValueError(f'Sprachpaket zu groß: {position} > {MAX_GROESSE}')
    return HEADER.pack(MAGIC, VERSION, anzahl, texte, position, zlib.crc32(payload), 0) + payload


def pruefen(paket):
    if len(paket) < HEADER.size:
        raise ValueError('Kopf zu kurz')
    magie, version, anzahl, texte, laenge, crc, reserviert = HEADER.unpack_from(paket)
    if magie != MAGIC or version != VERSION or not anzahl or not texte or reserviert:
        raise ValueError('Ungültiger Kopf')
    if laenge != len(paket) or laenge > MAX_GROESSE or HEADER.size + anzahl * ENTRY.size > laenge:
        raise ValueError('Ungültige Paketlänge')
    if zlib.crc32(paket[HEADER.size:]) != crc:
        raise ValueError('CRC stimmt nicht')
    ergebnis = []
    erwartet = HEADER.size + anzahl * ENTRY.size
    for nr in range(anzahl):
        start, size = ENTRY.unpack_from(paket, HEADER.size + nr * ENTRY.size)
        if start != erwartet or size < texte * 2 or start + size > laenge:
            raise ValueError('Ungültiger Sprachblock')
        block = paket[start:start + size]
        vorher = texte * 2
        satz = []
        for i in range(texte):
            offset = struct.unpack_from('<H', block, 2 * i)[0]
            if offset != vorher or offset >= size:
                raise ValueError('Ungültiger Textoffset')
            ende = block.find(b'\0', offset)
            if ende < 0 or ende == offset:
                raise ValueError('Text nicht terminiert oder leer')
            block[offset:ende].decode('utf-8')
            satz.append(block[offset:ende + 1])
            vorher = ende + 1
        if vorher != size:
            raise ValueError('Ungültiges Blockende')
        erwartet = start + size
        ergebnis.append(satz)
    if erwartet != laenge:
        raise ValueError('Ungültiges Paketende')
    return ergebnis


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ausgabe', type=Path)
    args = parser.parse_args()
    sprachen, namen, daten = quelltexte()
    paket = packen(daten)
    if pruefen(paket) != daten:
        raise ValueError('Prüfung der erzeugten Daten fehlgeschlagen')
    args.ausgabe.parent.mkdir(parents=True, exist_ok=True)
    args.ausgabe.write_bytes(paket)
    print(f'{args.ausgabe}: {len(paket)} Byte, {len(sprachen)} Sprachen, {len(namen)} Texte')


if __name__ == '__main__':
    main()
