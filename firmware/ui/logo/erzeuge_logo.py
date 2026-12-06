#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Wandelt das Logo (weiß auf transparent) in ein LVGL-Bild (A4, nur Alpha) um.

Maske = Helligkeit × Alpha; Schwellwert und Medianfilter entfernen die grauen
Störflecken der Vorlage. Das Bild wird beim Zeichnen eingefärbt.
Aufruf: python3 -I firmware/ui/logo/erzeuge_logo.py [HOEHE]
Ausgabe: e1_logo.c und e1_logo_vorschau.png (Kontrolle) in diesem Ordner.
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageFilter

HIER = Path(__file__).resolve().parent
QUELLE = HIER / "e1_logo_quelle.png"
SCHWELLE = 150  # darunter gilt ein Pixel der Vorlage als Hintergrund/Störung
STREIFEN_HOEHE = 20  # begrenzt den von LVGL benötigten A8-Zwischenpuffer


def maske(hoehe):
    bild = Image.open(QUELLE).convert("RGBA")
    hell = bild.convert("L")
    alpha = bild.getchannel("A")
    m = ImageChops.multiply(hell, alpha)
    m = m.point(lambda v: 255 if v >= SCHWELLE else 0)
    m = m.filter(ImageFilter.MedianFilter(7))
    m = m.crop(m.getbbox())
    breite = round(m.width * hoehe / m.height)
    m = m.resize((breite, hoehe), Image.LANCZOS)
    return m.point(lambda v: 0 if v < 16 else v)


def main():
    hoehe = int(sys.argv[1]) if len(sys.argv) > 1 else 160
    m = maske(hoehe)
    # LVGL erwartet zwei Alpha-Pixel pro Byte, links im hohen Halbbyte.
    # Jede Zeile wird bei ungerader Breite einzeln aufgefüllt.
    stride = (m.width + 1) // 2
    roh = m.tobytes()
    daten = bytearray()
    for y in range(m.height):
        zeile = roh[y * m.width:(y + 1) * m.width]
        for x in range(0, m.width, 2):
            links = (zeile[x] * 15 + 127) // 255
            rechts = (zeile[x + 1] * 15 + 127) // 255 if x + 1 < m.width else 0
            daten.append((links << 4) | rechts)
    z = ["/* SPDX-License-Identifier: GPL-3.0-or-later */",
         "/* E1-Logo (A4), erzeugt mit firmware/ui/logo/erzeuge_logo.py */",
         '#include "lvgl.h"', "",
         "static LV_ATTRIBUTE_LARGE_CONST const uint8_t logo_daten[] = {"]
    for i in range(0, len(daten), 20):
        z.append("    " + " ".join(f"0x{b:02x}," for b in daten[i:i + 20]))
    z += ["};", "", "const lv_image_dsc_t e1_logo[] = {"]
    for y in range(0, m.height, STREIFEN_HOEHE):
        h = min(STREIFEN_HOEHE, m.height - y)
        z += ["    {",
              "        .header.magic = LV_IMAGE_HEADER_MAGIC,",
              "        .header.cf = LV_COLOR_FORMAT_A4,",
              f"        .header.w = {m.width},",
              f"        .header.h = {h},",
              f"        .header.stride = {stride},",
              f"        .data_size = {stride * h},",
              f"        .data = logo_daten + {stride * y},",
              "    },"]
    z += ["};", f"const unsigned e1_logo_anzahl = {len(range(0, m.height, STREIFEN_HOEHE))}u;"]
    (HIER / "e1_logo.c").write_text("\n".join(z) + "\n")
    vorschau = Image.new("RGB", (m.width + 20, m.height + 20), (26, 26, 26))
    vorschau.paste(Image.new("RGB", m.size, (232, 232, 232)), (10, 10), m)
    vorschau.save(HIER / "e1_logo_vorschau.png")
    print(f"e1_logo: {m.width}×{m.height} px, {len(daten)} Byte")


if __name__ == "__main__":
    main()
