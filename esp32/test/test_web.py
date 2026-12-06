#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prüft die Weboberfläche (main/web/index.html) gegen die Firmware:

- Sprachkürzel in derselben Reihenfolge wie e1_sprache_t (firmware/ui/e1_texte.c),
- jeder Text in allen Sprachen vorhanden, mit denselben Platzhaltern wie Deutsch,
- jeder in der Seite benutzte Textschlüssel definiert und jeder definierte benutzt,
- Filament-Presets identisch mit voreinstellungen[] (firmware/ui/e1_ui.c).
"""
import json
import pathlib
import re
import sys

wurzel = pathlib.Path(__file__).resolve().parents[2]
seite = (wurzel / "esp32/main/web/index.html").read_text(encoding="utf-8")
texte_c = (wurzel / "firmware/ui/e1_texte.c").read_text(encoding="utf-8")
ui_c = (wurzel / "firmware/ui/e1_ui.c").read_text(encoding="utf-8")
fehler = []

block = re.search(r'<script type="application/json" id="texte">(.*?)</script>', seite, re.S)
daten = json.loads(block.group(1))
sprachen, namen, texte = daten["sprachen"], daten["namen"], daten["texte"]

m = re.search(r"kuerzel\[E1_SPRACHEN\]\[3\]\s*=\s*\{([^}]*)\}", texte_c)
firmware_sprachen = re.findall(r'"(\w\w)"', m.group(1))
if sprachen != firmware_sprachen:
    fehler.append(f"Sprachen {sprachen} != Firmware {firmware_sprachen}")
if len(namen) != len(sprachen):
    fehler.append("namen und sprachen verschieden lang")

platzhalter = lambda s: sorted(set(re.findall(r"\{\d\}", s)))
for schluessel, liste in texte.items():
    if len(liste) != len(sprachen):
        fehler.append(f"{schluessel}: {len(liste)} statt {len(sprachen)} Sprachen")
        continue
    for k, s in zip(sprachen, liste):
        if not s.strip():
            fehler.append(f"{schluessel}/{k}: leer")
        elif platzhalter(s) != platzhalter(liste[0]):
            fehler.append(f"{schluessel}/{k}: Platzhalter {platzhalter(s)} statt {platzhalter(liste[0])}")

skript = seite[block.end():]
benutzt = set(re.findall(r'data-t(?:-title|-ph|-arg)?="(\w+)"', seite))
benutzt |= set(re.findall(r'\bt\("(\w+)"', skript))
# Schlüssel in Tabellen und als Argumente (ZUSTAND, FEHLER, SCHRITTE, hochladen, auftrag …)
benutzt |= {s for s in re.findall(r'"(\w+)"', skript) if s in texte}
for s in sorted(benutzt - set(texte)):
    fehler.append(f"Schlüssel {s} fehlt in texte")
for s in sorted(set(texte) - benutzt):
    fehler.append(f"Schlüssel {s} wird nicht benutzt")

web = re.findall(r'\{ name: "([^"]+)", soll: (\d+), dauer: (\d+) \}', skript)
tabelle = ui_c[ui_c.index("voreinstellungen[]"):]
fw = re.findall(r'\{"([^"]+)", (\d+)00, (\d+)\}', tabelle[: tabelle.index("};")])
if not web or web != fw:
    fehler.append(f"Presets Web {web} != Firmware {fw}")

for f in fehler:
    print("FEHLER:", f)
if fehler:
    sys.exit(1)
print(f"Weboberfläche ok ({len(texte)} Texte × {len(sprachen)} Sprachen, {len(web)} Presets)")
