#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Erzeugt montserrat.woff2 (Montserrat Medium, SIL OFL 1.1, Teilmenge
Latin-1, Latin Extended-A (cs, pl, tr), Kyrillisch (uk), Anführungszeichen,
°, –, …, →) für die Weboberfläche des WLAN-Moduls – dieselbe Schrift
wie auf dem Display. Quelle: LVGL-Submodul der Firmware.
Aufruf: python3 -I esp32/main/web/schrift_erzeugen.py  (braucht fontTools, brotli)
"""
from pathlib import Path

from fontTools import subset

HIER = Path(__file__).resolve().parent
QUELLE = (HIER.parents[2] / "firmware/third_party/lvgl/scripts/generators/built_in_font"
          / "Montserrat-Medium.ttf")

optionen = subset.Options()
optionen.flavor = "woff2"
optionen.layout_features = ["kern", "liga"]
optionen.name_IDs = ["*"]
schrift = subset.load_font(str(QUELLE), optionen)
teil = subset.Subsetter(optionen)
# Griechisch und CJK enthält Montserrat nicht: dafür nimmt der Browser die
# Systemschrift (font-family-Liste in index.html).
teil.populate(unicodes=list(range(0x20, 0x7F)) + list(range(0xA0, 0x180)) + list(range(0x400, 0x460))
              + [0x490, 0x491, 0x2013, 0x2018, 0x2019, 0x201A, 0x201C, 0x201D, 0x201E, 0x2026, 0x2192])
teil.subset(schrift)
subset.save_font(schrift, str(HIER / "montserrat.woff2"), optionen)
print(f"montserrat.woff2: {(HIER / 'montserrat.woff2').stat().st_size} Byte")
