#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prüft Übersetzungen und Glyphen ohne deutschen Rückfall zu übersehen."""
import ast
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
texte = (ROOT / 'ui/e1_texte.c').read_text(encoding='utf-8')
kopf = (ROOT / 'ui/e1_texte.h').read_text(encoding='utf-8')
sprachen = list(dict.fromkeys(re.findall(r'E1_SPRACHE_([A-Z]{2})\b', kopf)))
ids = re.findall(r'\b(T_[A-Z_]+)\b', kopf)
ids = set(ids) - {'T_TEXTE'}
zeichen = set()
for sprache in sprachen:
    match = re.search(r'\[E1_SPRACHE_' + sprache + r'\] = \{(.*?)\n    \},', texte, re.S)
    assert match, f'{sprache}: Sprachblock fehlt'
    werte = re.findall(r'\[(T_[A-Z_]+)\] = ("(?:[^"\\]|\\.)*")', match.group(1))
    assert len(werte) == len(ids) and {k for k, _ in werte} == ids, f'{sprache}: Texte fehlen oder doppelt'
    for key, literal in werte:
        wert = ast.literal_eval(literal)
        assert wert, f'{sprache}: {key} ist leer'
        assert wert.count('%s') == (1 if key in ('T_PRESET_FRAGE', 'T_UPDATE_TEXT') else 0), (sprache, key)
        zeichen.update(ord(c) for c in wert)
zeichen.update(ord(c) for c in 'DeutschEnglishFrançaisEspañolItalianoPortuguêsTürkçeČeštinaPolskiУкраїнськаΕλληνικά')
zeichen.update(ord(c) for c in '简体中文日本語한국어')


def ist_cjk(cp):
    return 0x2E80 <= cp < 0xE000 or 0xFF00 <= cp <= 0xFFEF


def glyphen_von(name):
    font = (ROOT / f'ui/schriften/{name}.c').read_text(encoding='utf-8')
    return {int(x, 16) for x in re.findall(r'/\* U\+([0-9A-F]+) \*/', font)}


for groesse in (14, 20):
    haupt = glyphen_von(f'e1_schrift_{groesse}')
    cjk = glyphen_von(f'e1_schrift_cjk_{groesse}')
    fehlend = {c for c in zeichen if not ist_cjk(c)} - haupt
    assert not fehlend, f'Schrift {groesse}: fehlende Glyphen: {sorted(fehlend)}'
    fehlend = {c for c in zeichen if ist_cjk(c)} - cjk
    assert not fehlend, f'CJK-Schrift {groesse}: fehlende Glyphen: {sorted(fehlend)}'
    assert not haupt & cjk, f'Schrift {groesse}: Zeichen doppelt in der CJK-Schrift'
print(f'test_sprachen: {len(sprachen)} Sprachen vollständig, Glyphen vorhanden')
